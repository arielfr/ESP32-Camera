#include "shared.h"
#include <qrcode.h>

// ================= QR CODE WIFI PAIRING SCREEN =================
// Renders a split-screen layout on the TFT when entering WiFi mode:
//   Left half  — text credentials (SSID, password, IP) for PC/laptop users
//   Right half — QR code encoding a WIFI: URI for instant phone pairing
//
// The QR encodes WIFI:S:<ssid>;T:WPA;P:<password>;; (or T:nopass for an open
// network). The credentials are read from NVS every time the screen is drawn.
// iOS and Android recognise this format and offer a "Connect to WiFi" prompt.
//
// The QR version grows with the payload (long SSID/password) and the module
// size shrinks, so the code always fits the right-hand column.
// A 1-module quiet zone (white border) is added for reliable scanning.

static const int QR_MAX_VERSION = 9;
// Byte-mode capacity at ECC_LOW for versions 3..9 (conservative: the library may
// pick a denser mode, never a sparser one).
static const uint16_t QR_BYTE_CAP[] = {53, 78, 106, 134, 154, 192, 230};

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

// Draw a string at size 1 wrapped over up to maxLines lines (10 px apart).
static void drawWrapped(const String &str, int x, int y, int charsPerLine, int maxLines) {
  for (int line = 0; line < maxLines; line++) {
    int start = line * charsPerLine;
    if ((size_t)start >= str.length()) break;
    String part = str.substring(start, start + charsPerLine);
    if (line == maxLines - 1 && (size_t)(start + charsPerLine) < str.length()) {
      // Truncated on screen only; the QR still carries the full value.
      part = part.substring(0, charsPerLine - 2) + "..";
    }
    tft.drawString(part.c_str(), x, y + line * 10);
  }
}

void drawWiFiQRScreen(IPAddress ip) {
  String ssid, pass;
  loadWiFiCredentials(ssid, pass);
  const bool isOpen = (pass.length() == 0);

  // Build the WiFi URI at runtime (static: keeps it off the task stack)
  static char wifiUri[300];
  size_t n = appendRaw(wifiUri, 0, sizeof(wifiUri), "WIFI:S:");
  n = appendEscaped(wifiUri, n, sizeof(wifiUri), ssid.c_str());
  if (isOpen) {
    n = appendRaw(wifiUri, n, sizeof(wifiUri), ";T:nopass;;");
  } else {
    n = appendRaw(wifiUri, n, sizeof(wifiUri), ";T:WPA;P:");
    n = appendEscaped(wifiUri, n, sizeof(wifiUri), pass.c_str());
    n = appendRaw(wifiUri, n, sizeof(wifiUri), ";;");
  }

  // Smallest QR version that fits the payload
  int version = QR_MAX_VERSION;
  for (int v = 3; v <= QR_MAX_VERSION; v++) {
    if (n <= QR_BYTE_CAP[v - 3]) { version = v; break; }
  }

  // Generate QR code — stack-allocated, zero PSRAM impact
  QRCode qrcode;
  uint8_t qrcodeBytes[qrcode_getBufferSize(QR_MAX_VERSION)];
  bool qrOk = (qrcode_initText(&qrcode, qrcodeBytes, version, ECC_LOW, wifiUri) == 0);
  if (!qrOk) Serial.println("[ERR] QR payload too long, QR skipped");

  // Layout constants (320×240 landscape)
  const int quietZone  = 1;                              // modules of white border
  const int qrModulePx = qrOk ? max(2, 144 / ((int)qrcode.size + 2 * quietZone)) : 0;
  const int qrFullSize = qrOk ? ((int)qrcode.size + 2 * quietZone) * qrModulePx : 0;
  const int qrX = 320 - qrFullSize - 8;                  // right-aligned with 8px margin
  const int qrY = (240 - qrFullSize) / 2;                // vertically centred
  const int textW = (qrOk ? qrX : 320) - 16;             // width available for text
  const int charsPerLine = textW / 6;                    // size-1 glyph is 6 px wide

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);

    // ── Left side: text credentials ──
    tft.setTextDatum(top_left);

    // Title
    tft.setTextSize(2);
    tft.setTextColor(TFT_CYAN);
    tft.drawString("WiFi Active", 8, 10);

    // SSID: big if it fits, otherwise small and wrapped
    tft.setTextSize(1);
    tft.setTextColor(0x7BEF);  // dim grey
    tft.drawString("SSID:", 8, 42);
    tft.setTextColor(TFT_GREEN);
    if ((int)ssid.length() * 12 <= textW) {
      tft.setTextSize(2);
      tft.drawString(ssid.c_str(), 8, 55);
    } else {
      tft.setTextSize(1);
      drawWrapped(ssid, 8, 55, charsPerLine, 2);
    }

    // Password
    tft.setTextSize(1);
    tft.setTextColor(0x7BEF);
    tft.drawString("Password:", 8, 82);
    tft.setTextColor(TFT_WHITE);
    if (isOpen) {
      tft.drawString("(none / open)", 8, 96);
    } else {
      drawWrapped(pass, 8, 96, charsPerLine, 2);
    }

    // IP Address
    tft.setTextSize(1);
    tft.setTextColor(0x7BEF);
    tft.drawString("IP:", 8, 118);
    tft.setTextSize(2);
    tft.setTextColor(TFT_YELLOW);
    tft.drawString(ip.toString().c_str(), 8, 132);

    // Scan hint
    tft.setTextSize(1);
    tft.setTextColor(0x7BEF);
    tft.drawString("Scan QR to", 8, 168);
    tft.drawString("connect ->", 8, 180);

    // Footer
    tft.setTextDatum(middle_center);
    tft.setTextSize(1);
    tft.setTextColor(0x4208);  // very dim grey
    tft.drawString("Press to exit", tft.width() / 2, 225);

    // ── Right side: QR code ──
    if (qrOk) {
      // Draw white background (quiet zone included)
      tft.fillRect(qrX, qrY, qrFullSize, qrFullSize, TFT_WHITE);

      // Draw QR modules
      for (int y = 0; y < (int)qrcode.size; y++) {
        for (int x = 0; x < (int)qrcode.size; x++) {
          if (qrcode_getModule(&qrcode, x, y)) {
            int px = qrX + (x + quietZone) * qrModulePx;
            int py = qrY + (y + quietZone) * qrModulePx;
            tft.fillRect(px, py, qrModulePx, qrModulePx, TFT_BLACK);
          }
        }
      }
    }

    tft.setTextDatum(top_left);
    xSemaphoreGive(spiMutex);
  }
}
