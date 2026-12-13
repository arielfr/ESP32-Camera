#include "shared.h"
#include <qrcode.h>

// ================= WIFI PAIRING SCREEN (480x320) =================
// Two QR codes side by side, used in order:
//   1. "Join network": a WIFI: URI (WIFI:S:<ssid>;T:WPA;P:<password>;; or
//      T:nopass for an open network). iOS and Android offer "Connect to WiFi".
//   2. "Open portal": http://<ip>, scanned once connected, opens the file manager.
//      The QR keeps the IP (works on every phone, mDNS or not), while the text
//      below shows the friendlier http://camera.local for typing it by hand.
// The network name, password and URL are also printed for PCs/laptops.
// Credentials are read from NVS every time the screen is drawn (it is redrawn
// after they change from the portal). Exit: the header back button, a long
// press, or the encoder click.
//
// Each QR uses the smallest version that fits its payload; the module size is
// the largest that fits QR_MAX_PX. A 1-module white quiet zone is added.

static const int QR_MAX_VERSION = 9;
// Byte-mode capacity at ECC_LOW for versions 1..9 (conservative: the library may
// pick a denser mode, never a sparser one).
static const uint16_t QR_BYTE_CAP[] = {17, 32, 53, 78, 106, 134, 154, 192, 230};
static const int QR_MAX_PX = 156;      // max side of each code incl. quiet zone
static const int QR_TOP    = 96;       // top edge of the codes
static const int COL_W     = SCREEN_W / 2;

static size_t appendRaw(char *dst, size_t pos, size_t cap, const char *src) {
  while (*src && pos + 1 < cap) dst[pos++] = *src++;
  dst[pos] = '\0';
  return pos;
}

// Append src escaping the WIFI: URI special characters: \ ; , : "
static size_t appendEscaped(char *dst, size_t pos, size_t cap, const char *src) {
  for (; *src; src++) {
    bool special = (*src == '\\' || *src == ';' || *src == ',' || *src == ':' || *src == '"');
    if (pos + (special ? 2 : 1) + 1 > cap) break;
    if (special) dst[pos++] = '\\';
    dst[pos++] = *src;
  }
  dst[pos] = '\0';
  return pos;
}

// Encode `text` and draw it centred horizontally on cx with its top at y.
// Caller holds spiMutex. Returns false if the payload does not fit.
static bool drawQr(const char *text, int cx, int y) {
  size_t n = strlen(text);
  int version = 0;
  for (int v = 1; v <= QR_MAX_VERSION; v++) {
    if (n <= QR_BYTE_CAP[v - 1]) { version = v; break; }
  }
  if (version == 0) return false;

  QRCode qr;
  uint8_t buf[qrcode_getBufferSize(QR_MAX_VERSION)];  // stack, ~250 bytes
  if (qrcode_initText(&qr, buf, version, ECC_LOW, text) != 0) return false;

  const int quiet = 1;
  const int px = max(2, QR_MAX_PX / ((int)qr.size + 2 * quiet));
  const int full = ((int)qr.size + 2 * quiet) * px;
  const int x0 = cx - full / 2;
  tft.fillRect(x0, y, full, full, TFT_WHITE);
  for (int my = 0; my < (int)qr.size; my++) {
    for (int mx = 0; mx < (int)qr.size; mx++) {
      if (qrcode_getModule(&qr, mx, my)) {
        tft.fillRect(x0 + (mx + quiet) * px, y + (my + quiet) * px, px, px, TFT_BLACK);
      }
    }
  }
  return true;
}

// Centred single line, shortened with ".." if wider than maxW. Font must be set.
static void drawFitted(const String &s, int cx, int cy, int maxW) {
  String t = s;
  if (tft.textWidth(t.c_str()) > maxW) {
    while (t.length() > 1 && tft.textWidth((t + "..").c_str()) > maxW) t.remove(t.length() - 1);
    t += "..";  // on screen only; the QR carries the full value
  }
  tft.drawString(t.c_str(), cx, cy);
}

void drawWiFiQRScreen(IPAddress ip) {
  String ssid, pass;
  loadWiFiCredentials(ssid, pass);
  const bool isOpen = (pass.length() == 0);

  // Payloads (static: keep them off the task stack)
  static char wifiUri[300];
  size_t n = appendRaw(wifiUri, 0, sizeof(wifiUri), "WIFI:S:");
  n = appendEscaped(wifiUri, n, sizeof(wifiUri), ssid.c_str());
  if (isOpen) {
    appendRaw(wifiUri, n, sizeof(wifiUri), ";T:nopass;;");
  } else {
    n = appendRaw(wifiUri, n, sizeof(wifiUri), ";T:WPA;P:");
    n = appendEscaped(wifiUri, n, sizeof(wifiUri), pass.c_str());
    appendRaw(wifiUri, n, sizeof(wifiUri), ";;");
  }
  static char url[40];
  snprintf(url, sizeof(url), "http://%s", ip.toString().c_str());
  static const char *const hostUrl = WIFI_MDNS_HOST ".local";

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    uiDrawHeader("WIFI TRANSFER", TFT_CYAN, true, true);   // the only button: it has the encoder focus
    tft.drawFastVLine(COL_W, UI_HEADER_H + 8, SCREEN_H - UI_HEADER_H - 16, 0x2104);

    const int c1 = COL_W / 2, c2 = COL_W + COL_W / 2;
    uiFont(&fonts::FreeSansBold12pt7b);
    tft.setTextDatum(middle_center);
    tft.setTextColor(TFT_YELLOW);
    tft.drawString("1. Join network", c1, 76);
    tft.drawString("2. Open portal", c2, 76);

    if (!drawQr(wifiUri, c1, QR_TOP)) Serial.println("[ERR] WiFi QR payload too long, QR skipped");
    if (!drawQr(url, c2, QR_TOP))     Serial.println("[ERR] URL QR payload too long, QR skipped");

    // Text below each code (for typing it by hand)
    const int ty = QR_TOP + QR_MAX_PX + 20;
    uiFont(&fonts::FreeSansBold12pt7b);
    tft.setTextColor(TFT_GREEN);
    drawFitted(ssid, c1, ty, COL_W - 16);
    tft.setTextColor(TFT_WHITE);
    drawFitted(hostUrl, c2, ty, COL_W - 16);

    uiFont(&fonts::FreeSans9pt7b);
    tft.setTextColor(0x9CF3);
    drawFitted(isOpen ? String("Open network, no password") : ("Password: " + pass), c1, ty + 26, COL_W - 16);
    tft.drawString("File manager", c2, ty + 26);
    uiResetFont();
    xSemaphoreGive(spiMutex);
  }
}
