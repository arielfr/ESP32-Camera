#include "shared.h"

// ================= UI WIDGETS (480x320 layouts) =================
// Shared building blocks for the redesigned full-screen screens, so they look
// alike and every touch target is finger-sized. Geometry lives in shared.h
// (UiRect, UI_HEADER_H, UI_BACK_BTN), so drawing and touch hit-testing agree.
//
// Fonts: these widgets use LovyanGFX's FreeSans fonts and always restore the
// default bitmap font (Font0) afterwards, because the legacy screens draw with
// setTextSize() on Font0. All functions here expect the caller to hold spiMutex.

void uiResetFont() {
  tft.setFont(&fonts::Font0);
  tft.setTextSize(1);
  tft.setTextDatum(top_left);
}

void uiDrawHeader(const char *title, uint16_t color, bool backButton, bool backSelected) {
  tft.fillRect(0, 0, SCREEN_W, UI_HEADER_H, TFT_BLACK);
  tft.drawFastHLine(0, UI_HEADER_H - 1, SCREEN_W, 0x2104);

  uiFont(&fonts::FreeSansBold18pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(color);
  tft.drawString(title, SCREEN_W / 2, UI_HEADER_H / 2);

  if (backButton) uiDrawBackButton(backSelected);
  uiResetFont();
}

// The header's back button alone (also drawn over full-screen photos, e.g. the
// slideshow). selected = it has the encoder focus.
void uiDrawBackButton(bool selected) {
  const UiRect &b = UI_BACK_BTN;
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 10, selected ? TFT_CYAN : 0x2104);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 10, selected ? TFT_WHITE : 0x7BEF);
  // Left-pointing chevron
  int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
  tft.fillTriangle(cx - 12, cy, cx + 8, cy - 14, cx + 8, cy + 14, selected ? TFT_BLACK : TFT_WHITE);
}

// Encoder focus marker: a 3 px ring just outside r (color = the background to erase it).
void uiDrawFocusRing(const UiRect &r, uint16_t color) {
  for (int k = 1; k <= 3; k++)
    tft.drawRoundRect(r.x - k, r.y - k, r.w + 2 * k, r.h + 2 * k, 8 + k, color);
}

// A labelled tile. selected = filled with the accent colour (the encoder cursor),
// otherwise outlined. label2 (may be nullptr or "") adds a second line.
void uiDrawTile(const UiRect &r, const char *label, const char *label2,
                uint16_t accent, bool selected) {
  if (selected) {
    tft.fillRoundRect(r.x, r.y, r.w, r.h, 12, accent);
  } else {
    tft.fillRoundRect(r.x, r.y, r.w, r.h, 12, TFT_BLACK);
    tft.drawRoundRect(r.x, r.y, r.w, r.h, 12, 0x4208);
    tft.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 11, 0x4208);
  }
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(selected ? TFT_BLACK : accent);
  int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
  if (label2 && label2[0]) {
    tft.drawString(label,  cx, cy - 14);
    tft.drawString(label2, cx, cy + 14);
  } else {
    tft.drawString(label, cx, cy);
  }
  uiResetFont();
}

void uiDrawHeaderAction(const char *label, uint16_t color, bool focused) {
  const UiRect &b = UI_ACTION_BTN;
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 10, color);
  if (focused) for (int k = 0; k < 3; k++) tft.drawRoundRect(b.x + k, b.y + k, b.w - 2 * k, b.h - 2 * k, 10 - k, TFT_CYAN);
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_WHITE);
  tft.drawString(label, b.x + b.w / 2, b.y + b.h / 2);
  uiResetFont();
}

void uiDrawPageButton(const UiRect &r, bool next, bool enabled) {
  uint16_t fg = enabled ? TFT_WHITE : 0x4208;
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? 0x2104 : TFT_BLACK);
  tft.drawRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? 0x7BEF : 0x2104);
  int cy = r.y + r.h / 2;
  int ax = next ? r.x + r.w - 26 : r.x + 26;   // arrow on the outer side
  if (next) tft.fillTriangle(ax + 10, cy, ax - 6, cy - 12, ax - 6, cy + 12, fg);
  else      tft.fillTriangle(ax - 10, cy, ax + 6, cy - 12, ax + 6, cy + 12, fg);
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(fg);
  tft.drawString(next ? "Next" : "Prev", r.x + r.w / 2 + (next ? -10 : 10), cy);
  uiResetFont();
}

void uiDrawSideArrow(int cx, int cy, bool right) {
  tft.fillCircle(cx, cy, 22, TFT_BLACK);
  tft.drawCircle(cx, cy, 22, 0x7BEF);
  if (right) tft.fillTriangle(cx + 10, cy, cx - 6, cy - 12, cx - 6, cy + 12, TFT_WHITE);
  else       tft.fillTriangle(cx - 10, cy, cx + 6, cy - 12, cx + 6, cy + 12, TFT_WHITE);
}

void uiDrawInfoLine(const char *text, int cy) {
  uiFont(&fonts::FreeSans9pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(0x9CF3);
  tft.drawString(text, SCREEN_W / 2, cy);
  uiResetFont();
}

void uiDrawArrowButton(const UiRect &r, bool up, bool enabled) {
  uint16_t fg = enabled ? TFT_WHITE : 0x4208;
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? 0x2104 : TFT_BLACK);
  tft.drawRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? 0x7BEF : 0x2104);
  int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
  if (up) tft.fillTriangle(cx, cy - 14, cx - 16, cy + 10, cx + 16, cy + 10, fg);
  else    tft.fillTriangle(cx, cy + 14, cx - 16, cy - 10, cx + 16, cy - 10, fg);
}

void uiDrawSmallButton(const UiRect &r, const char *label, uint16_t bg, uint16_t fg) {
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 8, bg);
  uiFont(&fonts::FreeSansBold18pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(fg);
  tft.drawString(label, r.x + r.w / 2, r.y + r.h / 2);
  uiResetFont();
}
