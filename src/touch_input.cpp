#include "shared.h"
#include <Preferences.h>
#include <math.h>
#include <algorithm>

// ================= TOUCH INPUT =================
// Resistive XPT2046 touch (ILI9488 module), read over the shared SPI bus.
//
// Design: touch never drives the UI directly. taskTouch turns raw samples into
// gestures and pushes them to inputEventQueue; taskInput then maps each tap or
// swipe onto the encoder events the current screen already understands
// (translateTouch). So every screen keeps a single state machine and works with
// the encoder, the touch panel, or both.
//
// Gestures:
//   tap               -> INPUT_TOUCH_TAP (x, y)   (taskInput translates it)
//   hold >600 ms      -> INPUT_ENC_LONG           (universal "back", like the encoder)
//   hold MENU 3 s     -> INPUT_TOUCH_CALIBRATE    (viewfinder only; no menu navigation
//                        needed, so a badly calibrated panel can still be fixed)
//   swipe >50 px      -> INPUT_TOUCH_SWIPE (dir)
//   finger on the camera screen's shutter button (IDLE / recording), or anywhere
//   during the self-timer -> virtual shutter button (touchShutterDown), so the
//   existing shutter logic applies unchanged: tap = photo / stop, hold 1 s = record.
//   Touching the preview itself does nothing, so photos are never taken by accident.
//
// Coordinates: raw ADC values are mapped to 480x320 panel coordinates with an
// affine calibration stored in NVS ("touch"/"calp"). Older firmware stored it
// for the centred 320x240 window ("cal"); that one is converted on load.

std::atomic<bool> touchShutterDown{false};

static std::atomic<bool> touchPaused{false};  // set while calibrating

// ux = c[0]*rx + c[1]*ry + c[2];  uy = c[3]*rx + c[4]*ry + c[5]
static float touchCal[6];

static const int TOUCH_POLL_MS      = 20;
static const int TOUCH_LONG_MS      = 600;
static const int TOUCH_CAL_HOLD_MS  = 3000;  // hold MENU this long to calibrate
static const int TOUCH_MOVE_TOL     = 20;   // px of jitter allowed for a tap / hold
static const int TOUCH_SWIPE_MIN    = 50;   // px
static const int TOUCH_RELEASE_POLLS = 3;   // resistive panels drop out briefly; debounce release

// Uncalibrated fallback, measured on the Hosyond/MSP3520 module in landscape
// (rotation 1): raw X runs along the landscape Y axis and raw Y along X, both
// inverted, over roughly 200..3900. Close enough to reach Settings > Touch Calib.
static void setDefaultCalibration() {
  const float lo = 200.0f, hi = 3900.0f, span = hi - lo;
  touchCal[0] = 0.0f;
  touchCal[1] = -SCREEN_W / span;
  touchCal[2] = hi * SCREEN_W / span;
  touchCal[3] = -SCREEN_H / span;
  touchCal[4] = 0.0f;
  touchCal[5] = hi * SCREEN_H / span;
}

static bool readCalKey(Preferences &p, const char *key, float *out) {
  if (!p.isKey(key)) return false;
  if (p.getBytes(key, out, 6 * sizeof(float)) != 6 * sizeof(float)) return false;
  for (int i = 0; i < 6; i++) if (!isfinite(out[i])) return false;
  return true;
}

static void loadCalibration() {
  float buf[6];
  Preferences p;
  p.begin("touch", false);  // read-write so a first boot creates the namespace
  bool panel = readCalKey(p, "calp", buf);
  bool legacy = !panel && readCalKey(p, "cal", buf);
  p.end();
  if (panel) {
    memcpy(touchCal, buf, sizeof(buf));
    Serial.println("[TOUCH] Calibration loaded from NVS.");
  } else if (legacy) {
    // Window coordinates -> panel coordinates: shift by the old window offset
    memcpy(touchCal, buf, sizeof(buf));
    touchCal[2] += UI_OFF_X;
    touchCal[5] += UI_OFF_Y;
    Serial.println("[TOUCH] Converted calibration from the 320x240 window layout.");
  } else {
    setDefaultCalibration();
    Serial.println("[TOUCH] No calibration stored, using defaults (Settings > Touch Calib).");
  }
}

static void saveCalibration() {
  Preferences p;
  p.begin("touch", false);
  p.putBytes("calp", touchCal, sizeof(touchCal));
  p.remove("cal");  // the old window-coordinate calibration is superseded
  p.end();
}

// XPT2046 read over the Arduino SPI driver (shared with the SD card, so both
// leave the bus in the same state). The command sequence and the filtering are
// the same as LovyanGFX's Touch_XPT2046::getTouchRaw, so raw values - and the
// stored calibration - are unchanged: 7 rounds of Y, Z1, X, Z2, median of the
// valid samples, pressure from Z1/Z2.
static const SPISettings XPT2046_SPI(1000000, MSBFIRST, SPI_MODE0);  // max ~2.5 MHz

static bool xpt2046Read(int &rx, int &ry) {
  uint8_t data[57];
  memset(data, 0, 8);
  data[0] = 0x91;  // Y
  data[2] = 0xB1;  // Z1
  data[4] = 0xD1;  // X
  data[6] = 0xC1;  // Z2
  data[56] = 0x80; // last: power down
  memcpy(&data[8], data, 8);
  memcpy(&data[16], data, 16);
  memcpy(&data[32], data, 24);

  SPI.beginTransaction(XPT2046_SPI);
  digitalWrite(TOUCH_CS, LOW);
  SPI.transfer(data, sizeof(data));  // full duplex, in place
  digitalWrite(TOUCH_CS, HIGH);
  SPI.endTransaction();

  int xt[7], yt[7], zt[7];
  int ix = 0, iy = 0, iz = 0;
  for (int j = 0; j < 7; j++) {
    const uint8_t *d = &data[j * 8];
    int x = (d[5] << 8 | d[6]) >> 3;
    int y = (d[1] << 8 | d[2]) >> 3;
    int z = 0x3200 + y - x + (((d[3] << 8 | d[4]) - (d[7] << 8 | d[8])) >> 1);
    if (x > 128 && x <= 3968) xt[ix++] = x;
    if (y > 128 && y <= 3968) yt[iy++] = y;
    if (z > 0) zt[iz++] = z;
  }
  if (ix < 3 || iy < 3 || iz < 3) return false;
  std::sort(xt, xt + ix);
  std::sort(yt, yt + iy);
  std::sort(zt, zt + iz);
  if ((zt[iz >> 1] >> 8) == 0) return false;  // too light
  rx = xt[ix >> 1];
  ry = yt[iy >> 1];
  return true;
}

// Reads one raw sample. Returns false if the bus was busy (state unknown);
// otherwise sets `pressed` and, when pressed, rx/ry.
static bool readTouchRaw(bool &pressed, int &rx, int &ry) {
  // While recording, the display and the SD writer keep the bus busy almost all
  // the time; a short timeout would starve the touch (no STOP). The read itself
  // takes ~0.5 ms, so waiting up to 40 ms costs the recorder nothing.
  if (!xSemaphoreTake(spiMutex, pdMS_TO_TICKS(40))) return false;
  pressed = xpt2046Read(rx, ry);
  xSemaphoreGive(spiMutex);
  return true;
}

// The calibration maps to the upright orientation (rotation 1); with Screen Flip
// the drawing is turned 180 degrees, so the touch point is turned with it.
static void rawToUi(int rx, int ry, int &x, int &y) {
  x = (int)lroundf(touchCal[0] * rx + touchCal[1] * ry + touchCal[2]);
  y = (int)lroundf(touchCal[3] * rx + touchCal[4] * ry + touchCal[5]);
  if (screenFlipped) {
    x = SCREEN_W - 1 - x;
    y = SCREEN_H - 1 - y;
  }
}

static inline bool insideUi(int x, int y) {
  return x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H;
}

// The "MENU" target of the camera screen in the current layout
static bool onMenuButton(int x, int y) {
  if (appState != STATE_IDLE || !insideUi(x, y)) return false;
  return vfMenuHit(x, y);
}

static void sendTouchEvent(InputEventType t, int16_t x = 0, int16_t y = 0) {
  InputEvent e = { t, x, y };
  xQueueSend(inputEventQueue, &e, 0);
}

// Should a finger landing at (x, y) act as the shutter button?
static bool isShutterTouch(int x, int y) {
  AppState st = appState;
  if (st == STATE_SELFTIMER_COUNTDOWN) return true;  // anywhere cancels
  return (st == STATE_IDLE || st == STATE_RECORDING) && vfShutterHit(x, y);
}

// ================= TASK: TOUCH (Core 0, Priority 5) =================
static void taskTouch(void *) {
  bool down = false, shutterMode = false, longFired = false, calFired = false, onMenuBtn = false;
  int sx = 0, sy = 0, lx = 0, ly = 0, upPolls = 0;
  uint32_t t0 = 0;

  while (true) {
    vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_MS));

    if (touchPaused) {
      down = false;
      touchShutterDown = false;
      continue;
    }

    bool pressed; int rx, ry;
    bool got = readTouchRaw(pressed, rx, ry);
    if (DEBUG_TOUCH) {
      // Every 2 s: polls, bus-busy timeouts and pressed samples (diagnostics)
      static uint32_t lastStat = 0, polls = 0, busy = 0, hits = 0;
      polls++; if (!got) busy++; else if (pressed) hits++;
      if (millis() - lastStat >= 2000) {
        Serial.printf("[TOUCH] stats: polls=%lu busy=%lu pressed=%lu (state %d)\n",
                      (unsigned long)polls, (unsigned long)busy, (unsigned long)hits, (int)appState);
        lastStat = millis(); polls = busy = hits = 0;
      }
    }
    if (!got) continue;  // bus busy: try next poll

    if (pressed) {
      int x, y;
      rawToUi(rx, ry, x, y);
      upPolls = 0;
      if (!down) {
        down = true;
        sx = lx = x; sy = ly = y;
        t0 = millis();
        longFired = false;
        calFired = false;
        onMenuBtn = onMenuButton(x, y);
        shutterMode = isShutterTouch(x, y);
        if (shutterMode) touchShutterDown = true;
        if (DEBUG_TOUCH) Serial.printf("[TOUCH] down raw=(%d,%d) ui=(%d,%d)%s\n",
                                       rx, ry, x, y, shutterMode ? " shutter" : "");
      } else {
        lx = x; ly = y;
      }
      // Not in WiFi mode: there a long press means exit (encoder), and a resting
      // finger or palm would drop every portal client.
      if (!shutterMode && !longFired && appState != STATE_WIFI_MODE && millis() - t0 > TOUCH_LONG_MS &&
          abs(lx - sx) < TOUCH_MOVE_TOL && abs(ly - sy) < TOUCH_MOVE_TOL) {
        sendTouchEvent(INPUT_ENC_LONG);  // same meaning as an encoder long press
        longFired = true;
        if (DEBUG_TOUCH) Serial.println("[TOUCH] long press");
      }
      if (onMenuBtn && !calFired && millis() - t0 > TOUCH_CAL_HOLD_MS &&
          abs(lx - sx) < TOUCH_MOVE_TOL && abs(ly - sy) < TOUCH_MOVE_TOL) {
        sendTouchEvent(INPUT_TOUCH_CALIBRATE);
        calFired = true;
        Serial.println("[TOUCH] MENU held: starting calibration");
      }
      continue;
    }

    if (!down) continue;
    if (++upPolls < TOUCH_RELEASE_POLLS) continue;
    down = false;

    if (shutterMode) { touchShutterDown = false; continue; }
    if (longFired) continue;

    int dx = lx - sx, dy = ly - sy;
    if (abs(dx) >= TOUCH_SWIPE_MIN || abs(dy) >= TOUCH_SWIPE_MIN) {
      int dir = (abs(dx) >= abs(dy)) ? (dx < 0 ? SWIPE_LEFT : SWIPE_RIGHT)
                                     : (dy < 0 ? SWIPE_UP : SWIPE_DOWN);
      sendTouchEvent(INPUT_TOUCH_SWIPE, dir, 0);
      if (DEBUG_TOUCH) Serial.printf("[TOUCH] swipe %d (dx=%d dy=%d)\n", dir, dx, dy);
    } else if (insideUi(sx, sy)) {
      sendTouchEvent(INPUT_TOUCH_TAP, sx, sy);
      if (DEBUG_TOUCH) Serial.printf("[TOUCH] tap (%d,%d)\n", sx, sy);
    } else if (DEBUG_TOUCH) {
      Serial.printf("[TOUCH] tap outside UI (%d,%d) ignored\n", sx, sy);
    }
  }
}

void initTouch() {
  pinMode(TOUCH_CS, OUTPUT);
  digitalWrite(TOUCH_CS, HIGH);   // deselected until read
  loadCalibration();
  // Priority 5, above the recorder (4) on core 0: while recording, the recorder
  // barely yields and a lower-priority touch task never ran (STOP did nothing).
  // The task sleeps 20 ms between polls and a read takes ~0.5 ms.
  xTaskCreatePinnedToCore(taskTouch, "Touch", 4096, NULL, 5, NULL, 0);
  Serial.printf("[TOUCH] XPT2046 polling started (T_CS=GPIO %d).\n", TOUCH_CS);
}

// ================= GESTURE -> ENCODER EVENTS =================
// Called from taskInput only (it owns the menu state), so it may update the
// selection variables directly before emitting the equivalent encoder event.
// Hit areas use the same rectangles as the layouts (UiRect / *Rect() in shared.h).

static void notifyRedraw() {
  galleryNeedsRedraw = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

static void gridGoToPage(int page) {
  int totalPages = (galleryFileCount + GRID_ITEMS_PER_PAGE - 1) / GRID_ITEMS_PER_PAGE;
  if (page < 0 || page >= totalPages || page == gridPage) return;
  gridPage = page;
  galleryIndex = page * GRID_ITEMS_PER_PAGE;
  notifyRedraw();
}

int translateTouch(const InputEvent &ev, InputEvent *out, int maxOut) {
  int n = 0;
  auto emit = [&](InputEventType t) {
    if (n < maxOut) { out[n].type = t; out[n].x = 0; out[n].y = 0; n++; }
  };
  const bool tap = (ev.type == INPUT_TOUCH_TAP);
  const int x = ev.x, y = ev.y;
  const int swipe = tap ? -1 : ev.x;
  auto inRect = [&](int rx, int ry, int rw, int rh) {
    return tap && x >= rx && x < rx + rw && y >= ry && y < ry + rh;
  };
  const bool back = tap && UI_BACK_HIT.contains(x, y);  // header back button

  switch (appState) {
    case STATE_IDLE:
      // The shutter is handled in taskTouch; here MENU (side column) and the
      // bottom bar: GRID toggles the overlay, TIMER cycles the self-timer, DATE
      // toggles the date stamp, FX = encoder turn (next effect).
      if (tap && vfMenuHit(x, y)) emit(INPUT_ENC_CLICK);
      else if (tap && VF_GRID_HIT.contains(x, y)) vfToggleGrid();
      else if (tap && VF_TIMER_HIT.contains(x, y)) vfCycleTimer();
      else if (tap && VF_DATE_HIT.contains(x, y)) vfToggleDateStamp();
      else if (tap && VF_FX_HIT.contains(x, y)) emit(INPUT_ENC_CW);
      break;

    case STATE_MENU_MAIN: {
      if (back) { emit(INPUT_ENC_LONG); break; }
      for (int i = 0; i < MENU_MAIN_ITEMS; i++) {
        if (tap && menuTileRect(i).contains(x, y)) {
          menuMainSelection = i;
          emit(INPUT_ENC_CLICK);
          break;
        }
      }
      break;
    }

    case STATE_WIFI_MODE:
      // Only the header back button, so a stray touch doesn't drop the connection
      if (back) emit(INPUT_ENC_CLICK);
      break;

    case STATE_GALLERY_TYPE:
      if (back) { emit(INPUT_ENC_LONG); break; }
      if (tap && GAL_TYPE_PHOTOS.contains(x, y)) { galleryTypeSelection = 0; emit(INPUT_ENC_CLICK); }
      if (tap && GAL_TYPE_VIDEOS.contains(x, y)) { galleryTypeSelection = 1; emit(INPUT_ENC_CLICK); }
      break;

    case STATE_GALLERY_PHOTOS:
    case STATE_GALLERY_VIDEOS:
      if (back) { emit(INPUT_ENC_LONG); break; }
      if (swipe == SWIPE_LEFT)  { gridGoToPage(gridPage + 1); break; }
      if (swipe == SWIPE_RIGHT) { gridGoToPage(gridPage - 1); break; }
      if (!tap) break;
      if (GRID_PREV_BTN.contains(x, y)) { gridGoToPage(gridPage - 1); break; }
      if (GRID_NEXT_BTN.contains(x, y)) { gridGoToPage(gridPage + 1); break; }
      // Thumbnails (gridCellRect); the gaps between cells count for the nearest one
      for (int i = 0; i < GRID_ITEMS_PER_PAGE; i++) {
        UiRect c = gridCellRect(i);
        UiRect hit = { (int16_t)(c.x - GRID_GAP / 2), (int16_t)(c.y - GRID_GAP / 2),
                       (int16_t)(c.w + GRID_GAP), (int16_t)(c.h + GRID_GAP) };
        if (hit.contains(x, y)) {
          int idx = gridPage * GRID_ITEMS_PER_PAGE + i;
          if (idx < galleryFileCount) {
            galleryIndex = idx;
            emit(INPUT_ENC_CLICK);
          }
          break;
        }
      }
      break;

    case STATE_GALLERY_PHOTO_VIEW:
    case STATE_GALLERY_VIDEO_VIEW: {
      // Side zones = previous / next; header button = delete; video: centre = play.
      if (back) { emit(INPUT_ENC_LONG); break; }
      if (swipe == SWIPE_LEFT)  { emit(INPUT_ENC_CW);  break; }
      if (swipe == SWIPE_RIGHT) { emit(INPUT_ENC_CCW); break; }
      if (!tap) break;
      const bool video = (appState == STATE_GALLERY_VIDEO_VIEW);
      if (UI_ACTION_HIT.contains(x, y)) {
        if (!video) {
          emit(INPUT_ENC_CLICK);        // photo: the encoder click opens the delete dialog
        } else {
          deleteSelection = 0;          // video: the encoder click plays, so open it directly
          appState = STATE_DELETE_CONFIRM;
          notifyRedraw();
        }
        break;
      }
      if (MEDIA_PREV_HIT.contains(x, y))      emit(INPUT_ENC_CCW);
      else if (MEDIA_NEXT_HIT.contains(x, y)) emit(INPUT_ENC_CW);
      else if (video && y >= UI_HEADER_H)     emit(INPUT_ENC_CLICK);  // play
      break;
    }

    case STATE_DELETE_CONFIRM:
      if (back) { emit(INPUT_ENC_LONG); break; }
      if (tap && DEL_CANCEL_BTN.contains(x, y)) { deleteSelection = 0; emit(INPUT_ENC_CLICK); }
      if (tap && DEL_DELETE_BTN.contains(x, y)) { deleteSelection = 1; emit(INPUT_ENC_CLICK); }
      break;

    case STATE_SETTINGS: {
      // Geometry: settingsRowRect & co. in shared.h (same as drawSettingsMenu)
      const int top = settingsScrollTop();
      if (back) { emit(INPUT_ENC_LONG); break; }  // browse: save & exit; edit: cancel

      if (!settingsEditing) {
        // Scroll a page: up/down buttons or a vertical swipe
        bool pageDown = (swipe == SWIPE_UP)   || (tap && SET_DOWN_BTN.contains(x, y));
        bool pageUp   = (swipe == SWIPE_DOWN) || (tap && SET_UP_BTN.contains(x, y));
        if (pageDown || pageUp) {
          // Set the page directly: emitting SET_VISIBLE encoder steps overflowed
          // the caller's event buffer and wrapped around at the ends of the list.
          // Disabled arrows (first / last page) do nothing.
          const int maxTop = SETTINGS_COUNT > SET_VISIBLE ? SETTINGS_COUNT - SET_VISIBLE : 0;
          int newTop = top + (pageDown ? SET_VISIBLE : -SET_VISIBLE);
          if (newTop > maxTop) newTop = maxTop;
          if (newTop < 0) newTop = 0;
          if (newTop != top) {
            // settingsScrollTop() keeps the cursor on the last visible row
            settingsIndex = (newTop == 0) ? 0 : newTop + SET_VISIBLE - 1;
            notifyRedraw();
          }
          break;
        }
        for (int v = 0; v < SET_VISIBLE && top + v < SETTINGS_COUNT; v++) {
          if (tap && settingsRowRect(v).contains(x, y)) {
            settingsIndex = top + v;
            emit(INPUT_ENC_CLICK);  // enter edit (or run an action row)
            break;
          }
        }
      } else {
        const int v = settingsIndex - top;
        if (tap && UI_ACTION_HIT.contains(x, y))       emit(INPUT_ENC_CLICK);  // OK
        else if (tap && settingsMinusRect(v).contains(x, y)) emit(INPUT_ENC_CCW);
        else if (tap && settingsPlusRect(v).contains(x, y))  emit(INPUT_ENC_CW);
        else if (tap && settingsRowRect(v).contains(x, y))   emit(INPUT_ENC_CLICK);  // tap the name = OK
        else if (swipe == SWIPE_RIGHT) emit(INPUT_ENC_CW);
        else if (swipe == SWIPE_LEFT)  emit(INPUT_ENC_CCW);
      }
      break;
    }

    default:
      break;
  }
  return n;
}

// ================= CALIBRATION =================
// Four-point calibration with a least-squares affine fit, which also absorbs
// axis swap / mirroring. Blocking; runs from taskInput (Settings > Touch Calib).
// Encoder long press, or 20 s without a touch, cancels and keeps the old values.

static bool calAborted() {
  InputEvent ev;
  bool abort = false;
  while (xQueueReceive(inputEventQueue, &ev, 0) == pdTRUE) {
    if (ev.type == INPUT_ENC_LONG || ev.type == INPUT_BTN_SHORT) abort = true;
  }
  return abort;
}

static void calDrawTarget(int tx, int ty, int step) {
  if (!xSemaphoreTake(spiMutex, portMAX_DELAY)) return;
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(middle_center);
  uiFont(&fonts::FreeSansBold18pt7b);
  tft.setTextColor(TFT_ORANGE);
  tft.drawString("TOUCH CALIBRATION", SCREEN_W / 2, 120);
  char buf[32];
  snprintf(buf, sizeof(buf), "Tap the centre of the cross (%d/4)", step + 1);
  uiFont(&fonts::FreeSans12pt7b);
  tft.setTextColor(TFT_WHITE);
  tft.drawString(buf, SCREEN_W / 2, 164);
  uiResetFont();
  uiDrawInfoLine("Long-press the encoder to cancel", 196);
  tft.drawLine(tx - 14, ty, tx + 14, ty, TFT_RED);
  tft.drawLine(tx, ty - 14, tx, ty + 14, TFT_RED);
  tft.drawCircle(tx, ty, 5, TFT_RED);
  xSemaphoreGive(spiMutex);
}

static void calMessage(const char *msg, uint16_t color) {
  if (!xSemaphoreTake(spiMutex, portMAX_DELAY)) return;
  tft.fillScreen(TFT_BLACK);
  uiFont(&fonts::FreeSansBold24pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(color);
  tft.drawString(msg, SCREEN_W / 2, SCREEN_H / 2);
  uiResetFont();
  xSemaphoreGive(spiMutex);
}

// Waits for a press and returns the averaged raw position. false = cancelled/timeout.
static bool calSample(float &rxAvg, float &ryAvg) {
  bool pressed; int rx, ry;
  uint32_t start = millis();

  // Wait until the finger from the previous point is lifted
  int freePolls = 0;
  while (freePolls < 5) {
    if (calAborted() || millis() - start > 20000) return false;
    if (readTouchRaw(pressed, rx, ry)) freePolls = pressed ? 0 : freePolls + 1;
    vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_MS));
  }

  // Average while pressed (max ~0.5 s), skipping the first noisy samples
  long sumX = 0, sumY = 0;
  int count = 0, seen = 0, gaps = 0;
  while (true) {
    if (calAborted() || millis() - start > 20000) return false;
    if (readTouchRaw(pressed, rx, ry)) {
      if (pressed) {
        gaps = 0;
        if (++seen > 3) { sumX += rx; sumY += ry; count++; }
        if (count >= 16) break;
      } else if (count > 0 && ++gaps >= TOUCH_RELEASE_POLLS) {
        break;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_MS));
  }
  if (count < 4) return false;
  rxAvg = (float)sumX / count;
  ryAvg = (float)sumY / count;
  return true;
}

// Least squares for v = a*rx + b*ry + c over n points (normal equations, Cramer).
static bool fitAxis(const float *rx, const float *ry, const float *v, int n, float *abc) {
  double sxx = 0, sxy = 0, sx = 0, syy = 0, sy = 0, s1 = n;
  double bx = 0, by = 0, b1 = 0;
  for (int i = 0; i < n; i++) {
    sxx += rx[i] * rx[i]; sxy += rx[i] * ry[i]; sx += rx[i];
    syy += ry[i] * ry[i]; sy += ry[i];
    bx += rx[i] * v[i];   by += ry[i] * v[i];   b1 += v[i];
  }
  double m[3][3] = { {sxx, sxy, sx}, {sxy, syy, sy}, {sx, sy, s1} };
  double b[3] = { bx, by, b1 };
  auto det3 = [](double a[3][3]) {
    return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
         - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
         + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
  };
  double d = det3(m);
  if (fabs(d) < 1e-6) return false;
  for (int k = 0; k < 3; k++) {
    double t[3][3];
    memcpy(t, m, sizeof(t));
    for (int r = 0; r < 3; r++) t[r][k] = b[r];
    abc[k] = (float)(det3(t) / d);
  }
  return true;
}

void runTouchCalibration() {
  touchPaused = true;
  vTaskDelay(pdMS_TO_TICKS(2 * TOUCH_POLL_MS));  // let taskTouch see the flag
  calAborted();                                   // drop stale events

  // Targets near the panel corners (panel coordinates)
  static const float tx[4] = { 30, SCREEN_W - 30, SCREEN_W - 30, 30 };
  static const float ty[4] = { 30, 30, SCREEN_H - 30, SCREEN_H - 30 };
  // The fit is stored for the upright orientation: with Screen Flip, the target
  // drawn at (tx, ty) is at (W-1-tx, H-1-ty) of the upright panel.
  const bool flip = screenFlipped;
  float ux[4], uy[4];
  for (int i = 0; i < 4; i++) {
    ux[i] = flip ? SCREEN_W - 1 - tx[i] : tx[i];
    uy[i] = flip ? SCREEN_H - 1 - ty[i] : ty[i];
  }
  float rx[4], ry[4];
  bool ok = true;

  for (int i = 0; i < 4 && ok; i++) {
    calDrawTarget((int)tx[i], (int)ty[i], i);
    ok = calSample(rx[i], ry[i]);
    if (ok) Serial.printf("[TOUCH] Cal point %d: raw (%.0f, %.0f)\n", i + 1, rx[i], ry[i]);
  }

  float cal[6];
  if (ok) ok = fitAxis(rx, ry, ux, 4, &cal[0]) && fitAxis(rx, ry, uy, 4, &cal[3]);
  if (ok) {
    // Reject a bad fit (e.g. a missed target): every point must map back close
    for (int i = 0; i < 4 && ok; i++) {
      float ex = cal[0] * rx[i] + cal[1] * ry[i] + cal[2] - ux[i];
      float ey = cal[3] * rx[i] + cal[4] * ry[i] + cal[5] - uy[i];
      if (fabsf(ex) > 15 || fabsf(ey) > 15) ok = false;
    }
  }

  if (ok) {
    memcpy(touchCal, cal, sizeof(cal));
    saveCalibration();
    Serial.println("[TOUCH] Calibration saved.");
    calMessage("Calibrated!", TFT_GREEN);
  } else {
    Serial.println("[TOUCH] Calibration cancelled or inconsistent; keeping previous values.");
    calMessage("Cancelled", TFT_RED);
  }
  vTaskDelay(pdMS_TO_TICKS(1200));
  calAborted();
  touchPaused = false;
}
