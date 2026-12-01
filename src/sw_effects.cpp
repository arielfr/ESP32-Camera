// Hot per-pixel loops: the core builds with -Os (size), which made them slow.
#pragma GCC optimize("O2")
#include "shared.h"

// ================= SOFTWARE IMAGE EFFECTS =================
// Per-pixel effects the OV2640 cannot do (its own effects are fixed tints).
// Pixels are big-endian RGB565, as the camera delivers them and tft.pushImage
// takes them. The API works on a horizontal strip (y0..y0+rows of a w x fullH
// image) so a large photo could be processed in pieces later.
// No SPI access, no allocation: safe to call from taskDisplay on the frame buffer.
//
// Speed (boot benchmark, swEffectBenchmark): the cost is the per-pixel math, not
// PSRAM. Rows are processed in an internal RAM buffer (needed for strips anyway),
// but the same effect on internal RAM only took as long; a trivial loop already
// costs ~10 ms per 320x240 frame on core 1. -O2 + IRAM gained ~10-15 %.

static inline uint16_t px565(int r8, int g8, int b8) {
  const uint16_t v = ((r8 >> 3) << 11) | ((g8 >> 2) << 5) | (b8 >> 3);
  return __builtin_bswap16(v);
}
static inline int clamp8(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

static constexpr int MAX_W = 1280;           // up to the HD photo width
static uint16_t rowBuf[MAX_W];               // internal RAM (static, not PSRAM)

// Vignette gain, 0..256, along one axis: 256 in the middle, VIGNETTE_EDGE at the
// edges, quadratic in between. Multiplying the x and y gains darkens the corners
// to about EDGE^2 (~45 %).
static constexpr int VIGNETTE_EDGE = 172;   // ~0.67
static inline int vignetteGain(int i, int n) {
  const int c = n / 2;
  const int d = (i - c) * 256 / c;          // -256..256
  return 256 - (256 - VIGNETTE_EDGE) * d * d / (256 * 256);
}

// Film grain: the same random offset on the three channels (luminance noise),
// -16..15 in 8-bit units. xorshift32, masked (a modulo per pixel was slow).
static uint32_t grainSeed = 0x12345678;
static inline int grainNoise() {
  grainSeed ^= grainSeed << 13;
  grainSeed ^= grainSeed >> 17;
  grainSeed ^= grainSeed << 5;
  return (int)(grainSeed & 31) - 16;
}

// Light leak: a warm orange glow coming in from the right edge, a bit above the
// middle, like film fogged by light through the camera back. Screen-blended
// (lightens, never clips to flat white). Intensity 0..256 falls off with the
// squared distance to a point just outside the frame.
static constexpr int LEAK_R = 255, LEAK_G = 110, LEAK_B = 30;   // leak colour
static inline int leakIntensity(int x, int y, int w, int h) {
  const int cx = w + w / 10, cy = h * 2 / 5, r = w * 6 / 10;
  const int dx = x - cx, dy = (y - cy) * 3 / 2;                  // taller than wide
  const int d2 = dx * dx + dy * dy, r2 = r * r;
  if (d2 >= r2) return 0;
  const int t = 256 - d2 * 256 / r2;                               // 0..256, linear in d^2
  return t * t >> 8;                                               // softer edge
}

// 1-bit dither: luminance against a 4x4 ordered (Bayer) threshold matrix, pure
// black / white. Ordered dither keeps a stable pattern frame to frame (error
// diffusion would shimmer on a live preview).
static const uint8_t BAYER4[4][4] = {
  {   8, 136,  40, 168 },
  { 200,  72, 232, 104 },
  {  56, 184,  24, 152 },
  { 248, 120, 216,  88 },
};

// Pixel art: PIXEL_BLOCK x PIXEL_BLOCK blocks filled with the colour of their
// centre, posterized to PIXEL_LEVELS per channel. 8x8 and 4 levels were too
// coarse to make out the picture on the 320x240 preview.
static constexpr int PIXEL_BLOCK = 4;
static constexpr int PIXEL_LEVELS = 6;
static inline int posterize(int v8) {
  const int q = (v8 * PIXEL_LEVELS) >> 8;           // 0..LEVELS-1
  return q * 255 / (PIXEL_LEVELS - 1);
}

IRAM_ATTR static void pixelate(uint16_t *px, int w, int rows, int block) {
  for (int by = 0; by < rows; by += block) {
    const int bh = min(block, rows - by);
    // Build one row of blocks in internal RAM, then copy it to every row of the band
    for (int bx = 0; bx < w; bx += block) {
      const int bw = min(block, w - bx);
      const uint16_t c = __builtin_bswap16(px[(by + bh / 2) * w + bx + bw / 2]);
      const uint16_t q = px565(posterize(((c >> 11) & 31) << 3),
                               posterize(((c >> 5) & 63) << 2),
                               posterize((c & 31) << 3));
      for (int x = 0; x < bw; x++) rowBuf[bx + x] = q;
    }
    for (int y = 0; y < bh; y++) memcpy(px + (by + y) * w, rowBuf, w * 2);
  }
}

// Boot-time timing of every software effect on a synthetic 320x240 frame in
// PSRAM (DEBUG_PERF). Runs before the tasks start, so nothing preempts it: the
// live [PERF] figure includes the time taskCapture (core 1, higher priority)
// takes in the middle of the effect.
void swEffectBenchmark(uint16_t *buf) {
  if (!buf) return;
  for (int i = 0; i < UI_W * UI_H; i++) buf[i] = __builtin_bswap16((uint16_t)(i * 37));
  for (int fx = 0; fx < FX_COUNT; fx++) {
    if (!FX_SOFTWARE[fx]) continue;
    const uint32_t t0 = micros();
    for (int k = 0; k < 5; k++) swEffectApply(buf, UI_W, UI_H, 0, UI_H, FX_SOFTWARE[fx]);
    Serial.printf("[PERF] swfx %-10s %.1f ms\n", FX_NAMES[fx], (micros() - t0) / 5000.0f);
  }
}

// The working buffers (rowBuf, gx, noiseRow) are shared: the preview (taskFx,
// core 0) and a photo (taskCapture, core 1) must not run at the same time.
static SemaphoreHandle_t fxMutex = nullptr;
static void swEffectApplyLocked(uint16_t *px, int w, int rows, int y0, int fullH, uint8_t flags);

void swEffectApply(uint16_t *px, int w, int rows, int y0, int fullH, uint8_t flags) {
  if (!fxMutex) fxMutex = xSemaphoreCreateMutex();   // first call is at boot, single-threaded
  xSemaphoreTake(fxMutex, portMAX_DELAY);
  swEffectApplyLocked(px, w, rows, y0, fullH, flags);
  xSemaphoreGive(fxMutex);
}

// IRAM: no flash-cache misses in the inner loop (the camera DMA also uses the cache).
IRAM_ATTR static void swEffectApplyLocked(uint16_t *px, int w, int rows, int y0, int fullH, uint8_t flags) {
  if (!flags || !px || w > MAX_W) return;
  // Sizes are relative to the 320-px preview: the HD photo (1280) uses 4x the
  // blocks, dither cells, grain granules and scanlines, so it looks like what the
  // preview showed (at 1 px they averaged out to grey when the photo was viewed
  // scaled down). sh = log2(w / UI_W).
  int sh = 0;
  while ((UI_W << (sh + 1)) <= w) sh++;
  if (flags & SWFX_PIXEL) pixelate(px, w, rows, PIXEL_BLOCK << sh);   // strips: multiples of the block

  const bool vig = flags & SWFX_VIGNETTE, grain = flags & SWFX_GRAIN;
  const bool leak = flags & SWFX_LEAK, dither = flags & SWFX_DITHER;
  const bool scan = flags & SWFX_SCANLINES;
  if (!vig && !grain && !leak && !dither && !scan) return;

  static int16_t gx[MAX_W];                  // per-column vignette gain
  static int cachedW = 0;
  if (vig && cachedW != w) {
    for (int x = 0; x < w; x++) gx[x] = vignetteGain(x, w);
    cachedW = w;
  }
  // The leak only covers the right part of the frame: skip columns it never reaches
  const int leakX0 = max(0, w + w / 10 - w * 6 / 10);
  static int8_t noiseRow[MAX_W];             // grain: one value per granule of this row band

  for (int y = 0; y < rows; y++) {
    const int iy = y0 + y;                   // row in the full image
    uint16_t *dst = px + y * w;
    const bool dark = scan && ((iy >> sh) & 1);   // scanlines: every other (scaled) row
    if (scan && !dark && !vig && !grain && !leak && !dither) continue;   // row untouched

    memcpy(rowBuf, dst, w * 2);
    const int gy = vig ? vignetteGain(iy, fullH) : 256;
    const uint8_t *bayer = BAYER4[(iy >> sh) & 3];
    if (grain && (y == 0 || (iy & ((1 << sh) - 1)) == 0)) {   // new granule row
      for (int gxi = 0; gxi <= (w >> sh); gxi++) noiseRow[gxi] = (int8_t)grainNoise();
    }
    for (int x = 0; x < w; x++) {
      const uint16_t c = __builtin_bswap16(rowBuf[x]);
      int r = ((c >> 11) & 31) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
      if (vig) {
        const int k = gx[x] * gy >> 8;       // 0..256
        r = r * k >> 8; g = g * k >> 8; b = b * k >> 8;
      }
      if (leak && x >= leakX0) {
        const int t = leakIntensity(x, iy, w, fullH);
        if (t) {                             // screen blend: a + (255 - a) * leak
          r += (255 - r) * (LEAK_R * t >> 8) >> 8;
          g += (255 - g) * (LEAK_G * t >> 8) >> 8;
          b += (255 - b) * (LEAK_B * t >> 8) >> 8;
        }
      }
      if (grain) {
        const int n = noiseRow[x >> sh];
        r = clamp8(r + n); g = clamp8(g + n); b = clamp8(b + n);
      }
      if (dither) {
        const int lum = (r * 77 + g * 150 + b * 29) >> 8;
        r = g = b = (lum > bayer[(x >> sh) & 3]) ? 255 : 0;
      }
      if (dark) { r = r * 140 >> 8; g = g * 140 >> 8; b = b * 140 >> 8; }   // ~55 %
      rowBuf[x] = px565(r, g, b);
    }
    memcpy(dst, rowBuf, w * 2);
  }
}

// ================= PHOTO =================
// The preview gets the effect frame by frame; a photo is a JPEG straight from the
// sensor, so it is decoded to RGB565, processed and encoded again. Buffers are
// reserved once at boot (AGENTS rule 5): ~1.8 MB for the HD frame, plus room for
// the new JPEG (grain and dither compress much worse than a plain photo).
static constexpr int    PHOTO_MAX_W = 1280, PHOTO_MAX_H = 720;
static constexpr size_t PHOTO_JPG_CAP = DISP_BUF_SIZE;   // must fit the gallery's buffer
static uint16_t *photoRgb = nullptr;
static uint8_t  *photoJpg = nullptr;
static size_t    photoJpgLen = 0;
static bool      photoJpgOverflow = false;

void swEffectInit() {
  if (!fxMutex) fxMutex = xSemaphoreCreateMutex();
  photoRgb = (uint16_t *)ps_malloc((size_t)PHOTO_MAX_W * PHOTO_MAX_H * 2);
  photoJpg = (uint8_t *)ps_malloc(PHOTO_JPG_CAP);
  if (!photoRgb || !photoJpg) Serial.println("[ERR] Photo effect buffers alloc failed!");
}

static size_t photoJpgOut(void *, size_t index, const void *data, size_t len) {
  if (index + len > PHOTO_JPG_CAP) { photoJpgOverflow = true; return 0; }
  memcpy(photoJpg + index, data, len);
  if (index + len > photoJpgLen) photoJpgLen = index + len;
  return len;
}

// Photo Quality is an OV2640 value (lower = better); the software encoder takes
// 0..100 (higher = better). Normal / High / Best. 94 for Best gave a 424 KB photo.
static uint8_t encoderQuality(int sensorQ) {
  static const uint8_t Q[PHOTO_QUALITY_COUNT] = { 72, 80, 86 };
  return Q[photoQualityLevel(sensorQ)];
}
static constexpr uint8_t ENCODER_RETRY_QUALITY = 60;   // when the first try does not fit

bool swEffectPhoto(const uint8_t *jpg, size_t len, uint8_t flags, int sensorQuality,
                   const char *stamp, const uint8_t **out, size_t *outLen) {
  if ((!flags && !stamp) || !photoRgb || !photoJpg) return false;
  const uint32_t t0 = millis();
  int w = 0, h = 0;
  if (!jpegDecodeFull(jpg, len, photoRgb, (size_t)PHOTO_MAX_W * PHOTO_MAX_H, w, h)) {
    Serial.println("[FX] Photo decode failed, saving it without the effect");
    return false;
  }
  const uint32_t t1 = millis();
  if (flags) swEffectApply(photoRgb, w, h, 0, h, flags);
  if (stamp) dateStampDraw(photoRgb, w, h, stamp);   // after the effect: the date stays orange
  const uint32_t t2 = millis();
  auto encode = [&](uint8_t q) {
    photoJpgLen = 0;
    photoJpgOverflow = false;
    return fmt2jpg_cb((uint8_t *)photoRgb, (size_t)w * h * 2, w, h, PIXFORMAT_RGB565,
                      q, photoJpgOut, nullptr) && !photoJpgOverflow;
  };
  bool ok = encode(encoderQuality(sensorQuality));
  if (!ok && photoJpgOverflow) {
    Serial.printf("[FX] Photo over %u KB, encoding again at quality %d\n",
                  (unsigned)(PHOTO_JPG_CAP / 1024), ENCODER_RETRY_QUALITY);
    ok = encode(ENCODER_RETRY_QUALITY);
  }
  const uint32_t t3 = millis();
  Serial.printf("[FX] Photo %dx%d: decode %lu ms, effect %lu ms, encode %lu ms -> %u KB\n", w, h,
                (unsigned long)(t1 - t0), (unsigned long)(t2 - t1), (unsigned long)(t3 - t2),
                (unsigned)(photoJpgLen / 1024));
  if (!ok || photoJpgLen < 4) {
    Serial.println("[FX] Photo encode failed, saving it without the effect");
    return false;
  }
  *out = photoJpg;
  *outLen = photoJpgLen;
  return true;
}

