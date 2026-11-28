#include "shared.h"
#include <JPEGDEC.h>

// ================= FAST JPEG DECODE + SCALE =================
// Measured with tjpgd (LovyanGFX drawJpg): opening a 1280x720 photo took
// ~1.3 s and a 480x320 video frame ~240 ms (playback ran at 3.8 FPS, slow
// motion). JPEGDEC uses the ESP32-S3 SIMD instructions and is several times
// faster. jpegDecodeScaled():
//   1. decodes at the largest native reduction (1/1, 1/2, 1/4, 1/8) that is
//      still at least the target size, into a PSRAM buffer;
//   2. scales it bilinearly to the exact target size into the caller's buffer.
// Pixels are big-endian RGB565, the same layout as the camera's RGB565 frames,
// LGFX_Sprite 16-bit buffers and what tft.pushImage() expects here.
// No SPI bus access: callers push the result under spiMutex themselves.
// Buffers are allocated once at boot (AGENTS rule 5).

static JPEGDEC jpegDec;                      // ~20 KB of decoder state (internal RAM)
static SemaphoreHandle_t jpegMutex = nullptr;
static uint16_t *decBuf = nullptr;           // native-scale decode output
static int decW = 0, decH = 0;               // current decode size (stride = decW)
// Largest native decode: a 1280x720 photo at 1/2 (640x360)
static const size_t DEC_BUF_PIXELS = 640 * 360;
// Scaled output for the full-screen viewers (photo, video still, slideshow, playback)
static uint16_t *viewBuf = nullptr;
uint16_t *jpegViewBuffer() { return viewBuf; }

void jpegViewInit() {
  decBuf = (uint16_t*)ps_malloc(DEC_BUF_PIXELS * sizeof(uint16_t));
  viewBuf = (uint16_t*)ps_malloc((size_t)SCREEN_W * SCREEN_H * sizeof(uint16_t));
  if (!viewBuf) Serial.println("[ERR] JPEG view buffer alloc failed.");
  jpegMutex = xSemaphoreCreateMutex();
  if (!decBuf) Serial.println("[ERR] JPEG decode buffer alloc failed.");
}

// JPEGDEC hands over one MCU block at a time; copy it into decBuf (clipped).
// jpegDecodeFull() points decBuf at the caller's buffer for the duration.
static int jpegDrawCb(JPEGDRAW *d) {
  for (int row = 0; row < d->iHeight; row++) {
    int y = d->y + row;
    if (y >= decH) break;
    int w = d->iWidthUsed;
    if (d->x + w > decW) w = decW - d->x;
    if (w <= 0) continue;
    memcpy(decBuf + (size_t)y * decW + d->x, d->pPixels + (size_t)row * d->iWidth, w * sizeof(uint16_t));
  }
  return 1;
}

static inline uint16_t bswap16(uint16_t v) { return (v >> 8) | (v << 8); }

// RGB565 bilinear in one 32-bit word: spreading the pixel as 0x07E0F81F
// (G in the high half, R and B in the low half) leaves headroom above each
// channel, so one multiply blends all three (weights are 0..32).
static inline uint32_t spread565(uint16_t be) {
  uint32_t p = (uint16_t)((be >> 8) | (be << 8));      // big-endian -> native
  return (p | (p << 16)) & 0x07E0F81F;
}
static inline uint32_t lerp565(uint32_t a, uint32_t b, uint32_t w) {  // w: 0..32
  return ((a * (32 - w) + b * w) >> 5) & 0x07E0F81F;
}

// Bilinear downscale (or 1:1 copy) of decBuf into dst (dstStride pixels per row).
// Column positions and weights are computed once per call; ~10x faster than
// per-pixel channel math (measured 80-124 ms for a full view before).
static void scaleInto(uint16_t *dst, int dstW, int dstH, int dstStride) {
  if (decW == dstW && decH == dstH) {
    for (int y = 0; y < dstH; y++) memcpy(dst + (size_t)y * dstStride, decBuf + (size_t)y * decW, dstW * 2);
    return;
  }
  static uint16_t colX0[SCREEN_W];
  static uint8_t  colW[SCREEN_W];
  const uint32_t sx = ((uint32_t)decW << 16) / dstW, sy = ((uint32_t)decH << 16) / dstH;
  if (dstW > SCREEN_W) return;                          // never larger than the panel
  for (int x = 0; x < dstW; x++) {
    int32_t fx = (int32_t)(x * sx + sx / 2) - 0x8000;   // sample at pixel centres
    if (fx < 0) fx = 0;
    int x0 = fx >> 16;
    if (x0 >= decW - 1) { x0 = decW - 2 < 0 ? 0 : decW - 2; fx = (x0 + 1) << 16; }
    colX0[x] = x0;
    colW[x] = (fx >> 11) & 31;                          // 5-bit weight
  }
  for (int y = 0; y < dstH; y++) {
    int32_t fy = (int32_t)(y * sy + sy / 2) - 0x8000;
    if (fy < 0) fy = 0;
    int y0 = fy >> 16, y1 = (y0 + 1 < decH) ? y0 + 1 : y0;
    const uint32_t wy = (fy >> 11) & 31;
    const uint16_t *r0 = decBuf + (size_t)y0 * decW, *r1 = decBuf + (size_t)y1 * decW;
    uint16_t *out = dst + (size_t)y * dstStride;
    for (int x = 0; x < dstW; x++) {
      const int x0 = colX0[x];
      const uint32_t wx = colW[x];
      uint32_t top = lerp565(spread565(r0[x0]), spread565(r0[x0 + 1]), wx);
      uint32_t bot = lerp565(spread565(r1[x0]), spread565(r1[x0 + 1]), wx);
      uint32_t v = lerp565(top, bot, wy);
      uint16_t p = (uint16_t)(v | (v >> 16));
      out[x] = (uint16_t)((p >> 8) | (p << 8));         // back to big-endian
    }
  }
}

bool jpegDecodeFull(const uint8_t *jpg, size_t len, uint16_t *dst, size_t maxPixels, int &w, int &h) {
  if (!jpg || len == 0 || !dst) return false;
  xSemaphoreTake(jpegMutex, portMAX_DELAY);
  bool ok = false;
  uint16_t *const savedBuf = decBuf;
  if (jpegDec.openRAM((uint8_t*)jpg, (int)len, jpegDrawCb)) {
    jpegDec.setPixelType(RGB565_BIG_ENDIAN);
    w = jpegDec.getWidth();
    h = jpegDec.getHeight();
    if ((size_t)w * h <= maxPixels) {
      decBuf = dst; decW = w; decH = h;       // the draw callback writes straight into dst
      ok = jpegDec.decode(0, 0, 0);
    }
    jpegDec.close();
  }
  decBuf = savedBuf;
  xSemaphoreGive(jpegMutex);
  return ok;
}

bool jpegDecodeScaled(const uint8_t *jpg, size_t len, uint16_t *dst, int dstW, int dstH, int dstStride) {
  if (!decBuf || !jpg || len == 0 || !dst || dstW <= 0 || dstH <= 0) return false;
  if (dstStride <= 0) dstStride = dstW;
  xSemaphoreTake(jpegMutex, portMAX_DELAY);
  bool ok = false;
  if (jpegDec.openRAM((uint8_t*)jpg, (int)len, jpegDrawCb)) {
    jpegDec.setPixelType(RGB565_BIG_ENDIAN);
    const int w = jpegDec.getWidth(), h = jpegDec.getHeight();
    // Largest native reduction that stays >= the target size
    int div = 1, opt = 0;
    static const int divs[] = {8, 4, 2};
    static const int opts[] = {JPEG_SCALE_EIGHTH, JPEG_SCALE_QUARTER, JPEG_SCALE_HALF};
    for (int i = 0; i < 3; i++) {
      if (w / divs[i] >= dstW && h / divs[i] >= dstH) { div = divs[i]; opt = opts[i]; break; }
    }
    decW = w / div;
    decH = h / div;
    uint32_t t0 = micros(), tDec = 0;
    if ((size_t)decW * decH <= DEC_BUF_PIXELS && jpegDec.decode(0, 0, opt)) {
      tDec = micros() - t0;
      t0 = micros();
      scaleInto(dst, dstW, dstH, dstStride);
      ok = true;
      if (DEBUG_PERF) Serial.printf("[PERF] jpeg %dx%d subsample 0x%02x -> /%d %dx%d: decode %.1f ms, scale to %dx%d %.1f ms\n",
                                    w, h, jpegDec.getSubSample(), div, decW, decH, tDec / 1000.0f,
                                    dstW, dstH, (micros() - t0) / 1000.0f);
    }
    jpegDec.close();
  }
  xSemaphoreGive(jpegMutex);
  return ok;
}
