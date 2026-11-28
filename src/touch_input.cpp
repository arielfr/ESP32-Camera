#include "shared.h"
#include <Preferences.h>
#include <math.h>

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
//   finger on the viewfinder (IDLE), or anywhere while recording / during the
//   self-timer -> virtual shutter button (touchShutterDown), so the existing
//   shutter logic applies unchanged: tap = photo / stop, hold 1 s = record.
//
// Coordinates: raw ADC values are mapped to UI-window coordinates (the centred
// 320x240 window) with an affine calibration stored in NVS ("touch"/"cal").
// On the full-screen camera layout (uiFullScreen) the window offset is added
// back, so events carry whole-panel coordinates there, matching the drawing.
//
// Full-screen camera layout: only the shutter button (right column) acts as the
// shutter and MENU opens the menu; touching the preview does nothing, so photos
// are never taken by accident.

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
  touchCal[2] = hi * SCREEN_W / span - UI_OFF_X;
  touchCal[3] = -SCREEN_H / span;
  touchCal[4] = 0.0f;
  touchCal[5] = hi * SCREEN_H / span - UI_OFF_Y;
}

static void loadCalibration() {
  float buf[6];
  Preferences p;
  p.begin("touch", false);  // read-write so a first boot creates the namespace
  size_t len = p.getBytes("cal", buf, sizeof(buf));
  p.end();
  bool ok = (len == sizeof(buf));
  for (int i = 0; ok && i < 6; i++) ok = isfinite(buf[i]);
  if (ok) {
    memcpy(touchCal, buf, sizeof(buf));
    Serial.println("[TOUCH] Calibration loaded from NVS.");
  } else {
    setDefaultCalibration();
    Serial.println("[TOUCH] No calibration stored, using defaults (Settings > Touch Calib).");
  }
}

static void saveCalibration() {
  Preferences p;
  p.begin("touch", false);
  p.putBytes("cal", touchCal, sizeof(touchCal));
  p.end();
}

// Reads one raw sample. Returns false if the bus was busy (state unknown);
// otherwise sets `pressed` and, when pressed, rx/ry.
static bool readTouchRaw(bool &pressed, int &rx, int &ry) {
  if (!xSemaphoreTake(spiMutex, pdMS_TO_TICKS(5))) return false;
  lgfx::touch_point_t tp;
  uint_fast8_t n = tft.getTouchRaw(&tp, 1);
  xSemaphoreGive(spiMutex);
  pressed = (n > 0);
  if (pressed) { rx = tp.x; ry = tp.y; }
  return true;
}

static void rawToUi(int rx, int ry, int &x, int &y) {
  x = (int)lroundf(touchCal[0] * rx + touchCal[1] * ry + touchCal[2]);
  y = (int)lroundf(touchCal[3] * rx + touchCal[4] * ry + touchCal[5]);
  if (uiFullScreen.load()) { x += UI_OFF_X; y += UI_OFF_Y; }
}

// Inside the active drawing area (whole panel or 320x240 window)
static inline bool insideUi(int x, int y) {
  bool full = uiFullScreen.load();
  return x >= 0 && x < (full ? SCREEN_W : UI_W) && y >= 0 && y < (full ? SCREEN_H : UI_H);
}

// Full-screen camera layout hit zones (shared constants in shared.h)
static inline bool inVfShutter(int x, int y) {
  return x >= VF_PANEL_X && x < SCREEN_W && y >= VF_SHUTTER_HIT_Y0 && y < VF_SHUTTER_HIT_Y1;
}
static inline bool inVfMenu(int x, int y) {
  return x >= VF_PANEL_X && x < SCREEN_W && y >= VF_MENU_HIT_Y0 && y < SCREEN_H;
}

// The "MENU" target of the camera screen in the current layout
static bool onMenuButton(int x, int y) {
  if (appState != STATE_IDLE || !insideUi(x, y)) return false;
  return inVfMenu(x, y);
}

static void sendTouchEvent(InputEventType t, int16_t x = 0, int16_t y = 0) {
  InputEvent e = { t, x, y };
  xQueueSend(inputEventQueue, &e, 0);
}

// Should a finger landing at (x, y) act as the shutter button?
static bool isShutterTouch(int x, int y) {
  AppState st = appState;
  if (st == STATE_SELFTIMER_COUNTDOWN) return true;  // anywhere cancels
  return (st == STATE_IDLE || st == STATE_RECORDING) && inVfShutter(x, y);
}

// ================= TASK: TOUCH (Core 0, Priority 2) =================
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
    if (!readTouchRaw(pressed, rx, ry)) continue;  // bus busy: try next poll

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
      if (!shutterMode && !longFired && millis() - t0 > TOUCH_LONG_MS &&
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
  loadCalibration();
  xTaskCreatePinnedToCore(taskTouch, "Touch", 4096, NULL, 2, NULL, 0);
  Serial.printf("[TOUCH] XPT2046 polling started (T_CS=GPIO %d).\n", TOUCH_CS);
}

// ================= BACK BUTTON =================
// Top-left "<" button on menu screens. Its tap zone (x < 48, y < 30) is handled
// in translateTouch; drawing it is only a visual hint. Caller holds spiMutex.
void drawTouchBackButton() {
  textdatum_t oldDatum = tft.getTextDatum();
  float oldSize = tft.getTextSizeX();
  tft.drawRoundRect(4, 4, 40, 22, 4, 0x7BEF);
  tft.setTextDatum(middle_center);
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE);
  tft.drawString("<", 24, 15);
  tft.setTextDatum(oldDatum);
  tft.setTextSize(oldSize);
}

// ================= GESTURE -> ENCODER EVENTS =================
// Called from taskInput only (it owns the menu state), so it may update the
// selection variables directly before emitting the equivalent encoder event.
// Hit areas mirror the layouts in settings.cpp / gallery.cpp (320x240 UI).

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
  // Back button: big header button on redesigned screens, small one in the legacy window
  const bool back = uiFullScreen.load() ? (tap && UI_BACK_HIT.contains(x, y)) : inRect(0, 0, 48, 30);

  switch (appState) {
    case STATE_IDLE:
      // The shutter is handled in taskTouch; here only MENU (side column on the
      // full-screen layout, bottom status bar otherwise).
      if (tap && inVfMenu(x, y)) emit(INPUT_ENC_CLICK);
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
      // Only the "Press to exit" band, so a stray touch doesn't drop the connection
      if (tap && y >= 205) emit(INPUT_ENC_CLICK);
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
      if (back) { emit(INPUT_ENC_LONG); break; }  // browse: save & exit; edit: cancel
      // Same list geometry as drawSettingsMenu(): 7 rows of 25 px from y=34
      const int visible = 7, itemH = 25, yStart = 34;
      int scrollTop = (settingsIndex >= visible) ? settingsIndex - visible + 1 : 0;

      if (!settingsEditing) {
        if (swipe == SWIPE_UP)   { emit(INPUT_ENC_CW);  emit(INPUT_ENC_CW);  emit(INPUT_ENC_CW);  break; }
        if (swipe == SWIPE_DOWN) { emit(INPUT_ENC_CCW); emit(INPUT_ENC_CCW); emit(INPUT_ENC_CCW); break; }
        if (!tap) break;
        if (y >= yStart && y < yStart + visible * itemH) {
          int i = scrollTop + (y - yStart) / itemH;
          if (i < SETTINGS_COUNT) {
            settingsIndex = i;
            emit(INPUT_ENC_CLICK);  // enter edit (or run an action row)
          }
        } else if (y >= yStart + visible * itemH) {
          emit(INPUT_ENC_CW);       // below the list: scroll down
        } else if (x >= 48) {
          emit(INPUT_ENC_CCW);      // above the list: scroll up
        }
      } else {
        // Editing row: left third = -, right third = +, middle = OK
        int rowY = yStart + (settingsIndex - scrollTop) * itemH;
        if (inRect(0, rowY, UI_W, itemH)) {
          if (x < UI_W / 3)           emit(INPUT_ENC_CCW);
          else if (x >= 2 * UI_W / 3) emit(INPUT_ENC_CW);
          else                        emit(INPUT_ENC_CLICK);
        }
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
  tft.setTextSize(2);
  tft.setTextColor(TFT_ORANGE);
  tft.drawString("TOUCH CALIBRATION", UI_W / 2, 90);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE);
  char buf[32];
  snprintf(buf, sizeof(buf), "Tap the cross (%d/4)", step + 1);
  tft.drawString(buf, UI_W / 2, 120);
  tft.setTextColor(0x7BEF);
  tft.drawString("Long-press encoder to cancel", UI_W / 2, 140);
  tft.drawLine(tx - 10, ty, tx + 10, ty, TFT_RED);
  tft.drawLine(tx, ty - 10, tx, ty + 10, TFT_RED);
  tft.drawCircle(tx, ty, 4, TFT_RED);
  tft.setTextDatum(top_left);
  xSemaphoreGive(spiMutex);
}

static void calMessage(const char *msg, uint16_t color) {
  if (!xSemaphoreTake(spiMutex, portMAX_DELAY)) return;
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(middle_center);
  tft.setTextSize(2);
  tft.setTextColor(color);
  tft.drawString(msg, UI_W / 2, UI_H / 2);
  tft.setTextDatum(top_left);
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
  if (uiFullScreen.load()) applyUiLayout(false);  // targets are in window coordinates
  touchPaused = true;
  vTaskDelay(pdMS_TO_TICKS(2 * TOUCH_POLL_MS));  // let taskTouch see the flag
  calAborted();                                   // drop stale events

  static const float tx[4] = { 30, 290, 290, 30 };
  static const float ty[4] = { 30, 30, 210, 210 };
  float rx[4], ry[4];
  bool ok = true;

  for (int i = 0; i < 4 && ok; i++) {
    calDrawTarget((int)tx[i], (int)ty[i], i);
    ok = calSample(rx[i], ry[i]);
    if (ok) Serial.printf("[TOUCH] Cal point %d: raw (%.0f, %.0f)\n", i + 1, rx[i], ry[i]);
  }

  float cal[6];
  if (ok) ok = fitAxis(rx, ry, tx, 4, &cal[0]) && fitAxis(rx, ry, ty, 4, &cal[3]);
  if (ok) {
    // Reject a bad fit (e.g. a missed target): every point must map back close
    for (int i = 0; i < 4 && ok; i++) {
      float ex = cal[0] * rx[i] + cal[1] * ry[i] + cal[2] - tx[i];
      float ey = cal[3] * rx[i] + cal[4] * ry[i] + cal[5] - ty[i];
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
