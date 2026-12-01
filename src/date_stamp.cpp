// Film-camera date stamp: orange 7-segment digits with a soft glow, slanted like
// the LED imprinters of 90s point-and-shoot cameras, burned into the bottom-right
// corner. Works on big-endian RGB565 buffers (camera / JPEGDEC output), so the
// same code draws the viewfinder preview and the HD photo before re-encoding.
#include "shared.h"

std::atomic<bool> dateStampOn{false};

// Digit cell in units (scaled by the image width): 8 x 14, segments 2 thick.
static constexpr int DW = 8, DH = 14, ST = 2;
static constexpr int GAP = 3, SPACE = 7, APOS = 4;   // advance after a digit / space / '

// Segment bits: a top, b upper right, c lower right, d bottom, e lower left,
// f upper left, g middle.
static constexpr uint8_t SEG_A = 1, SEG_B = 2, SEG_C = 4, SEG_D = 8, SEG_E = 16, SEG_F = 32, SEG_G = 64;
static const uint8_t DIGIT_SEGS[10] = {
  SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,          // 0
  SEG_B | SEG_C,                                          // 1
  SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,                  // 2
  SEG_A | SEG_B | SEG_C | SEG_D | SEG_G,                  // 3
  SEG_B | SEG_C | SEG_F | SEG_G,                          // 4
  SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,                  // 5
  SEG_A | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,          // 6
  SEG_A | SEG_B | SEG_C,                                  // 7
  0x7F,                                                   // 8
  SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G,          // 9
};
// Segment rectangles in units: x, y, w, h. Vertical ones leave a small gap at
// the corners, like a real 7-segment display.
struct SegRect { int8_t x, y, w, h; };
static const SegRect SEG_RECT[7] = {
  { ST, 0,           DW - 2 * ST, ST },               // a
  { DW - ST, ST,     ST, (DH - 3 * ST) / 2 },         // b
  { DW - ST, (DH + ST) / 2, ST, (DH - 3 * ST) / 2 },  // c
  { ST, DH - ST,     DW - 2 * ST, ST },               // d
  { 0, (DH + ST) / 2, ST, (DH - 3 * ST) / 2 },        // e
  { 0, ST,           ST, (DH - 3 * ST) / 2 },         // f
  { ST, (DH - ST) / 2, DW - 2 * ST, ST },             // g
};

// Colours: hot core and a dimmer orange halo blended over the picture
static constexpr int CORE_R = 255, CORE_G = 176, CORE_B = 48;
static constexpr int HALO_R = 255, HALO_G = 96,  HALO_B = 0, HALO_A = 110;   // of 256
static constexpr int SLANT_PCT = 18;   // italic: shift right by 18 % of the height above

static inline uint16_t bswap16(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }

// Blends (r, g, b) at alpha a/256 into a big-endian RGB565 pixel
static inline void blend(uint16_t &p, int r, int g, int b, int a) {
  const uint16_t v = bswap16(p);
  int pr = (v >> 11) << 3, pg = ((v >> 5) & 0x3F) << 2, pb = (v & 0x1F) << 3;
  pr += ((r - pr) * a) >> 8;
  pg += ((g - pg) * a) >> 8;
  pb += ((b - pb) * a) >> 8;
  p = bswap16((uint16_t)(((pr >> 3) << 11) | ((pg >> 2) << 5) | (pb >> 3)));
}

// Fills a slanted rectangle (pixels, top-left x0/y0) clipped to the image. baseY
// is the bottom of the digit row, which the slant is measured from.
static void fillSlanted(uint16_t *px, int w, int h, int x0, int y0, int rw, int rh,
                        int baseY, int r, int g, int b, int a) {
  for (int y = max(y0, 0); y < min(y0 + rh, h); y++) {
    const int shift = (baseY - y) * SLANT_PCT / 100;
    uint16_t *row = px + (size_t)y * w;
    for (int x = max(x0 + shift, 0); x < min(x0 + shift + rw, w); x++) {
      if (a >= 256) row[x] = bswap16((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
      else          blend(row[x], r, g, b, a);
    }
  }
}

// Draws one segment (unit rectangle) at the digit origin, halo first
static void drawSeg(uint16_t *px, int w, int h, int ox, int oy, int s, const SegRect &sr, int baseY) {
  const int x = ox + sr.x * s, y = oy + sr.y * s, rw = sr.w * s, rh = sr.h * s;
  // Two halo layers (wide and faint, then narrow) give the soft bloom of the
  // imprinter LEDs on film
  const int g2 = s, g1 = max(1, s / 2);
  fillSlanted(px, w, h, x - g2, y - g2, rw + 2 * g2, rh + 2 * g2, baseY, HALO_R, HALO_G, HALO_B, HALO_A / 2);
  fillSlanted(px, w, h, x - g1, y - g1, rw + 2 * g1, rh + 2 * g1, baseY, HALO_R, HALO_G, HALO_B, HALO_A);
  fillSlanted(px, w, h, x, y, rw, rh, baseY, CORE_R, CORE_G, CORE_B, 256);
}

static int charAdvance(char c) {
  if (c >= '0' && c <= '9') return DW + GAP;
  if (c == '-') return DW + GAP;
  if (c == '\'') return APOS;
  return SPACE;
}

void dateStampDraw(uint16_t *px, int w, int h, const char *text) {
  if (!px || !text || w <= 0 || h <= 0) return;
  const int s = max(1, w / 320);   // 1 on the preview, 4 on the 1280 px photo
  int units = 0;
  for (const char *c = text; *c; c++) units += charAdvance(*c);
  // Bottom-right, with margins like on film (~6 % of the width, ~8 % of the height)
  const int baseY = h - h * 8 / 100;
  int ox = w - w * 6 / 100 - units * s;
  const int oy = baseY - DH * s;
  for (const char *c = text; *c; c++) {
    if (*c >= '0' && *c <= '9') {
      const uint8_t segs = DIGIT_SEGS[*c - '0'];
      for (int i = 0; i < 7; i++)
        if (segs & (1 << i)) drawSeg(px, w, h, ox, oy, s, SEG_RECT[i], baseY);
    } else if (*c == '-') {
      drawSeg(px, w, h, ox, oy, s, SEG_RECT[6], baseY);
    } else if (*c == '\'') {
      const SegRect tick = { 0, 0, ST, (DH - 3 * ST) / 2 };   // short mark at the top
      drawSeg(px, w, h, ox, oy, s, tick, baseY);
    }
    ox += charAdvance(*c) * s;
  }
}

bool dateStampText(char *out, size_t n) {
  if (!clockIsValid()) {
    snprintf(out, n, "-- -- '--");
    return false;
  }
  time_t now = time(nullptr);
  struct tm t;
  gmtime_r(&now, &t);   // wall-clock time with TZ at UTC (see rtc.cpp)
  // Settings > Date Format: month first ("8 22 '94", like 90s cameras) or day
  // first ("22 8 '94"). No leading zeros on month and day, 2-digit year.
  const int a = camSettings.date_format ? t.tm_mday : t.tm_mon + 1;
  const int b = camSettings.date_format ? t.tm_mon + 1 : t.tm_mday;
  snprintf(out, n, "%d %d '%02d", a, b, t.tm_year % 100);
  return true;
}
