#include "shared.h"

void loadCameraSettings() {
  Preferences p;
  p.begin("cam", true);
  camSettings.brightness    = p.getInt("bright", 1);
  camSettings.contrast      = p.getInt("contr",  0);
  camSettings.saturation    = p.getInt("sat",    2);
  camSettings.ae_level      = p.getInt("ae",     0);
  camSettings.wb_mode       = p.getInt("wb",     0);
  camSettings.special_effect = p.getInt("fx",    0);
  camSettings.hmirror       = p.getInt("hmirr",  1);
  camSettings.vflip         = p.getInt("vflip",  1);
  // Snap to one of the Photo Quality levels (older firmware stored any 4..63)
  camSettings.jpeg_quality  = PHOTO_QUALITY_LEVELS[photoQualityLevel(
                                p.getInt("jpgq", PHOTO_JPEG_QUALITY_DEFAULT))];
  camSettings.timelapse_interval = p.getInt("tlint", 10);
  camSettings.rec_max_seconds    = p.getInt("reclim", 0);
  camSettings.selftimer_seconds  = p.getInt("stimer", 0);
  camSettings.slideshow_interval = p.getInt("slidiv", 5);
  camSettings.date_format        = constrain(p.getInt("datefmt", 0), 0, 1);
  camSettings.screen_flip        = constrain(p.getInt("scrflip", 1), 0, 1);
  const bool vflipMigrated = p.getBool("vflipmig", false);
  const bool fxMigrated = p.getBool("fxmig", false);
  p.end();

  // One-time migration of "fx": it used to hold the sensor effect id (0..6, Sepia
  // = 6); it now holds the position in FX_NAMES. Sepia stays Sepia, the removed
  // tints become None.
  if (!fxMigrated) {
    const int old = camSettings.special_effect;
    camSettings.special_effect = (old == 6) ? FX_SEPIA : (old <= FX_GRAY ? old : FX_NONE);
    Preferences w;
    w.begin("cam", false);
    w.putInt("fx", camSettings.special_effect);
    w.putBool("fxmig", true);
    w.end();
    Serial.printf("[NVS] Effect %d -> %s (one-time migration).\n", old, FX_NAMES[camSettings.special_effect]);
  }
  camSettings.special_effect = constrain(camSettings.special_effect, 0, FX_COUNT - 1);

  // One-time migration: the camera is now mounted upside down and V Flip defaults
  // to on, but boards that already saved settings kept vflip = 0. Turn it on once;
  // the marker makes a later Settings > V Flip change stick.
  if (!vflipMigrated) {
    camSettings.vflip = 1;
    Preferences w;
    w.begin("cam", false);
    w.putInt("vflip", 1);
    w.putBool("vflipmig", true);
    w.end();
    Serial.println("[NVS] V Flip set to on (one-time migration).");
  }
  Serial.println("[NVS] Camera settings loaded.");
  if (DEBUG_PERF) {
    Serial.printf("[NVS] bright %d contr %d sat %d ae %d wb %d fx %d hmirr %d vflip %d jpgq %d\n",
                  camSettings.brightness, camSettings.contrast, camSettings.saturation,
                  camSettings.ae_level, camSettings.wb_mode, camSettings.special_effect,
                  camSettings.hmirror, camSettings.vflip, camSettings.jpeg_quality);
  }
}

void saveCameraSettings() {
  Preferences p;
  p.begin("cam", false);
  p.putInt("bright", camSettings.brightness);
  p.putInt("contr",  camSettings.contrast);
  p.putInt("sat",    camSettings.saturation);
  p.putInt("ae",     camSettings.ae_level);
  p.putInt("wb",     camSettings.wb_mode);
  p.putInt("fx",     camSettings.special_effect);
  p.putInt("hmirr",  camSettings.hmirror);
  p.putInt("vflip",  camSettings.vflip);
  p.putInt("jpgq",   camSettings.jpeg_quality);
  p.putInt("tlint",  camSettings.timelapse_interval);
  p.putInt("reclim", camSettings.rec_max_seconds);
  p.putInt("stimer", camSettings.selftimer_seconds);
  p.putInt("slidiv", camSettings.slideshow_interval);
  p.putInt("datefmt", camSettings.date_format);
  p.putInt("scrflip", camSettings.screen_flip);
  p.end();
  Serial.println("[NVS] Camera settings saved.");
}

std::atomic<bool> screenFlipped{false};

void applyScreenFlip() {
  const bool want = camSettings.screen_flip != 0;
  if (want == screenFlipped) return;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.setFlipped(want);
    tft.fillScreen(TFT_BLACK);
    xSemaphoreGive(spiMutex);
  }
  screenFlipped = want;
  Serial.printf("[TFT] Screen %s\n", want ? "turned 180 degrees" : "upright");
}

void applySettings(sensor_t *s, bool withEffect) {
  if (!s) return;
  s->set_brightness(s, camSettings.brightness);
  s->set_contrast(s, camSettings.contrast);
  s->set_saturation(s, camSettings.saturation);
  s->set_ae_level(s, camSettings.ae_level);
  s->set_wb_mode(s, camSettings.wb_mode);
  s->set_hmirror(s, camSettings.hmirror);
  s->set_vflip(s, camSettings.vflip);

  // Image effect, written last: it shares the SDE enable byte with brightness,
  // contrast and saturation (each driver call overwrites it).
  const int fx = withEffect ? camSettings.special_effect : FX_NONE;
  s->set_special_effect(s, FX_SENSOR_ID[constrain(fx, 0, FX_COUNT - 1)]);

  // OV2640 special effects (Sepia, tints, Gray, Negative) work by writing fixed
  // U/V values into the same SDE registers the boost below touches. Writing the
  // boost after set_special_effect() overwrites those targets and silently
  // neutralises the effect. Only boost saturation when FX is "None".
  if (FX_SENSOR_ID[constrain(fx, 0, FX_COUNT - 1)] == 0) {   // no sensor effect
    // Direct SDE writes via BPADDR(0x7C) / BPDATA(0x7D) on the DSP bank push
    // saturation past the esp-idf API ceiling (~0x68 at level +2).
    //   enable byte 0x00: bit0=sat+hue, bit1=sat boost, bit2=bright+contrast
    //   U_SAT/V_SAT 0x88 = 136 (~30% above API max)
    s->set_reg(s, 0xff, 0xff, 0x00);
    s->set_reg(s, 0x7c, 0xff, 0x00);
    s->set_reg(s, 0x7d, 0xff, 0x07);
    s->set_reg(s, 0x7c, 0xff, 0x03);
    s->set_reg(s, 0x7d, 0xff, 0x88);
    s->set_reg(s, 0x7c, 0xff, 0x04);
    s->set_reg(s, 0x7d, 0xff, 0x88);
  }
}

void drawMenuMain() {
  // 5 tiles (3 + 2) on the full 480x320 panel (geometry: menuTileRect() in shared.h,
  // also used by translateTouch). Tap a tile, or turn the encoder and click.
  static const char* const line1[MENU_MAIN_ITEMS] = {
    "Gallery", "WiFi", "Settings", "Timelapse", "Slideshow"
  };
  static const char* const line2[MENU_MAIN_ITEMS] = {
    "", "Transfer", "", "", ""
  };
  static const uint16_t accents[MENU_MAIN_ITEMS] = {
    TFT_CYAN, TFT_YELLOW, TFT_ORANGE, TFT_GREEN, TFT_MAGENTA
  };

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    // The back button is one more encoder stop (MENU_MAIN_BACK): it replaced the Exit tile
    uiDrawHeader("MENU", TFT_WHITE, true, menuMainSelection == MENU_MAIN_BACK);
    for (int i = 0; i < MENU_MAIN_ITEMS; i++) {
      uiDrawTile(menuTileRect(i), line1[i], line2[i], accents[i], i == menuMainSelection);
    }
    xSemaphoreGive(spiMutex);
  }
}


// Text for a setting's value (row index i). `editing` matters for the action rows.
static void formatSettingValue(int i, bool editing, char *valBuf, size_t n) {
  static const char* const wbLabels[] = { "Auto", "Sunny", "Cloud", "Office", "Home" };
  const int vals[SETTINGS_ID_COUNT] = {
    camSettings.brightness, camSettings.contrast, camSettings.saturation,
    camSettings.ae_level, camSettings.wb_mode, camSettings.special_effect,
    camSettings.hmirror, camSettings.vflip, camSettings.jpeg_quality,
    camSettings.timelapse_interval, camSettings.rec_max_seconds,
    0 /* 11: retired Flashlight */, resetCounterConfirm,
    camSettings.selftimer_seconds, camSettings.slideshow_interval,
    resetCounterConfirm, 0, 0, camSettings.date_format, camSettings.screen_flip
  };
  const int v = vals[i];
  if (i == 12) {                    // Reset counters — action row
    if (editing) snprintf(valBuf, n, "%s", v ? "YES" : "No");
    else         snprintf(valBuf, n, "P:%d V:%d", pictureNumber, videoNumber);
  } else if (i == 15) {             // Reset WiFi — action row (shares the confirm flag)
    snprintf(valBuf, n, "%s", editing ? (v ? "YES" : "No") : "Defaults");
  } else if (i == 16) {             // Touch calibration — runs on click
    snprintf(valBuf, n, "Run");
  } else if (i == SET_ID_DATE_FMT) {   // short labels: they fit between the - / + buttons
    snprintf(valBuf, n, "%s", v ? "DD MM" : "MM DD");
  } else if (i == SET_ID_CLOCK) {   // Date & Time — opens the editor on click
    if (clockIsValid()) {
      time_t now = time(nullptr);
      struct tm t;
      gmtime_r(&now, &t);
      snprintf(valBuf, n, "%02d/%02d/%04d %02d:%02d", t.tm_mday, t.tm_mon + 1,
               t.tm_year + 1900, t.tm_hour, t.tm_min);
    } else {
      snprintf(valBuf, n, "Not set");
    }
  } else if (i == 4) {
    snprintf(valBuf, n, "%s", wbLabels[constrain(v, 0, 4)]);
  } else if (i == 5) {
    snprintf(valBuf, n, "%s", FX_NAMES[constrain(v, 0, FX_COUNT - 1)]);
  } else if (i == 6 || i == 7 || i == SET_ID_SCREEN_FLIP) {    // Mirror, Flip, Screen Flip
    snprintf(valBuf, n, "%s", v ? "On" : "Off");
  } else if (i == 9 || i == 10) {
    if (i == 10 && v == 0) snprintf(valBuf, n, "Off");
    else if (v < 60)       snprintf(valBuf, n, "%ds", v);
    else                   snprintf(valBuf, n, "%dm", v / 60);
  } else if (i == 13) {             // Self-timer: 0 = Off
    if (v == 0) snprintf(valBuf, n, "Off");
    else        snprintf(valBuf, n, "%ds", v);
  } else if (i == 14) {             // Slideshow interval
    snprintf(valBuf, n, "%ds", v);
  } else if (i == SET_ID_PHOTO_Q) {
    snprintf(valBuf, n, "%s", PHOTO_QUALITY_NAMES[photoQualityLevel(v)]);
  } else {
    snprintf(valBuf, n, "%d", v);
  }
}

// Settings list on the 480x320 panel (geometry in shared.h, shared with translateTouch).
// Browse: tap a row (or turn + click). Edit: - / + buttons (or turn), OK in the header
// or a tap on the name (or click) confirms, back cancels.
void drawSettingsMenu() {
  static const char* const names[SETTINGS_ID_COUNT] = {
    "Brightness", "Contrast", "Saturation", "AE Level",
    "White Balance", "Effect", "H Mirror", "V Flip", "Photo Quality",
    "TL Interval", "Rec Limit", "(retired)", "Reset Counter",
    "Self Timer", "Slide Interval", "Reset WiFi", "Touch Calib", "Date & Time", "Date Format",
    "Screen Flip"
  };

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    const bool back = navBackFocused();
    uiDrawHeader("SETTINGS", TFT_ORANGE, true, back);
    if (settingsEditing) uiDrawHeaderAction("OK", 0x0400);  // dark green

    const int top = settingsScrollTop();
    for (int v = 0; v < SET_VISIBLE && top + v < SETTINGS_COUNT; v++) {
      const int row = top + v;
      const int i = settingId(row);           // names / values are indexed by id
      const UiRect r = settingsRowRect(v);
      const bool selected = !back && (row == settingsIndex);
      const bool editing = selected && settingsEditing;
      const int cy = r.y + r.h / 2;

      if (editing)       tft.fillRoundRect(r.x, r.y, r.w, r.h, 10, TFT_YELLOW);
      else if (selected) tft.fillRoundRect(r.x, r.y, r.w, r.h, 10, TFT_CYAN);
      else               tft.drawRoundRect(r.x, r.y, r.w, r.h, 10, 0x2104);

      uiFont(&fonts::FreeSansBold12pt7b);
      tft.setTextDatum(middle_left);
      tft.setTextColor(selected ? TFT_BLACK : TFT_WHITE);
      tft.drawString(names[i], r.x + 12, cy);

      char valBuf[24];
      formatSettingValue(i, editing, valBuf, sizeof(valBuf));
      if (editing && i != 16) {
        // - [value] + controls
        UiRect mn = settingsMinusRect(v), pl = settingsPlusRect(v);
        uiDrawSmallButton(mn, "-", TFT_BLACK, TFT_YELLOW);
        uiDrawSmallButton(pl, "+", TFT_BLACK, TFT_YELLOW);
        uiFont(&fonts::FreeSansBold12pt7b);
        tft.setTextDatum(middle_center);
        tft.setTextColor(TFT_BLACK);
        tft.drawString(valBuf, (mn.x + mn.w + pl.x) / 2, cy);
      } else {
        tft.setTextDatum(middle_right);
        tft.setTextColor(selected ? TFT_BLACK : TFT_GREEN);
        tft.drawString(valBuf, r.x + r.w - 12, cy);
      }
      uiResetFont();
    }

    uiDrawArrowButton(SET_UP_BTN, true, top > 0);
    uiDrawArrowButton(SET_DOWN_BTN, false, top + SET_VISIBLE < SETTINGS_COUNT);
    xSemaphoreGive(spiMutex);
  }
}

// ================= DATE & TIME EDITOR =================
// Settings > Date & Time. Blocking, runs in taskInput like the touch calibration,
// so it reads the input queue itself and polls the shutter pin (taskInput is not
// polling it meanwhile). Encoder: turn = change the field, click = next field,
// click on the minute = save, long press = cancel. Touch: tap a field, then - / +;
// OK in the header saves, back cancels. Seconds are set to 0 on save.

static const char* const CLOCK_LABELS[CLOCK_FIELDS] = { "Day", "Month", "Year", "Hour", "Minute" };
static constexpr int CLOCK_YEAR_MIN = 2024, CLOCK_YEAR_MAX = 2099;   // DS3231 holds 2000..2099

static int clockDaysInMonth(int y, int m) {
  static const uint8_t d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  return (m == 2 && leap) ? 29 : d[m - 1];
}

// Initial values: the current time if it is set, else the build date at 12:00
static void clockInitFields(int v[CLOCK_FIELDS]) {
  if (clockIsValid()) {
    time_t now = time(nullptr);
    struct tm t;
    gmtime_r(&now, &t);
    v[0] = t.tm_mday; v[1] = t.tm_mon + 1; v[2] = t.tm_year + 1900;
    v[3] = t.tm_hour; v[4] = t.tm_min;
    return;
  }
  static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *b = __DATE__;                   // "Mmm dd yyyy"
  const char mon[4] = { b[0], b[1], b[2], 0 };
  const char *m = strstr(months, mon);
  v[0] = atoi(b + 4);
  v[1] = m ? (int)(m - months) / 3 + 1 : 1;
  v[2] = constrain(atoi(b + 7), CLOCK_YEAR_MIN, CLOCK_YEAR_MAX);
  v[3] = 12; v[4] = 0;
}

static void clockStep(int v[CLOCK_FIELDS], int f, int dir) {
  // Ranges wrap around, except the year
  switch (f) {
    case 0: { const int n = clockDaysInMonth(v[2], v[1]); v[0] = (v[0] - 1 + dir + n) % n + 1; break; }
    case 1: v[1] = (v[1] - 1 + dir + 12) % 12 + 1; break;
    case 2: v[2] = constrain(v[2] + dir, CLOCK_YEAR_MIN, CLOCK_YEAR_MAX); break;
    case 3: v[3] = (v[3] + dir + 24) % 24; break;
    case 4: v[4] = (v[4] + dir + 60) % 60; break;
  }
  // 31 Jan -> February: keep the day valid
  v[0] = min(v[0], clockDaysInMonth(v[2], v[1]));
}

// Encoder stops after the fields: OK (save) and the back button (cancel).
static constexpr int CLOCK_STOP_OK = CLOCK_FIELDS, CLOCK_STOP_BACK = CLOCK_FIELDS + 1;
static constexpr int CLOCK_STOPS = CLOCK_FIELDS + 2;

// sel = field / stop with the focus; editing = the encoder changes that field
// (yellow), otherwise the focus is cyan.
static void clockDrawFields(const int v[CLOCK_FIELDS], int sel, bool editing) {
  for (int f = 0; f < CLOCK_FIELDS; f++) {
    const UiRect r = clockFieldRect(f);
    const bool s = (f == sel);
    tft.fillRoundRect(r.x, r.y, r.w, r.h, 10, s ? (editing ? TFT_YELLOW : TFT_CYAN) : 0x2104);
    if (!s) tft.drawRoundRect(r.x, r.y, r.w, r.h, 10, 0x7BEF);
    tft.setTextDatum(top_center);
    tft.setTextColor(s ? TFT_BLACK : 0x9CF3);
    uiFont(&fonts::FreeSans9pt7b);
    tft.drawString(CLOCK_LABELS[f], r.x + r.w / 2, r.y + 6);
    char buf[6];
    snprintf(buf, sizeof(buf), f == 2 ? "%04d" : "%02d", v[f]);
    tft.setTextDatum(middle_center);
    tft.setTextColor(s ? TFT_BLACK : TFT_WHITE);
    uiFont(&fonts::FreeSansBold18pt7b);
    tft.drawString(buf, r.x + r.w / 2, r.y + r.h / 2 + 10);
  }
  // ":" between hour and minute
  const UiRect h = clockFieldRect(3), m = clockFieldRect(4);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_WHITE);
  uiFont(&fonts::FreeSansBold18pt7b);
  tft.drawString(":", (h.x + h.w + m.x) / 2, h.y + h.h / 2 + 10);
  uiResetFont();
  // Header buttons as encoder stops
  uiDrawBackButton(sel == CLOCK_STOP_BACK);
  uiDrawHeaderAction("OK", 0x0400, sel == CLOCK_STOP_OK);   // dark green, like the settings editor
}

static void clockDrawScreen(const int v[CLOCK_FIELDS], int sel, bool editing) {
  tft.fillScreen(TFT_BLACK);
  uiDrawHeader("DATE & TIME", TFT_ORANGE, true);
  clockDrawFields(v, sel, editing);
  uiDrawInfoLine(rtcPresent() ? "Turn: move   Click: change a field / OK / back"
                              : "No RTC module found: the time is lost at power-off",
                 CLOCK_INFO_Y);
  uiDrawSmallButton(CLOCK_MINUS_BTN, "-", 0x2104, TFT_WHITE);
  uiDrawSmallButton(CLOCK_PLUS_BTN, "+", 0x2104, TFT_WHITE);
}

bool runClockEditor() {
  int v[CLOCK_FIELDS];
  clockInitFields(v);
  int sel = 0;
  bool editing = false;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    clockDrawScreen(v, sel, editing);
    xSemaphoreGive(spiMutex);
  }
  { InputEvent e; while (xQueueReceive(inputEventQueue, &e, 0) == pdTRUE) {} }

  bool save = false;
  while (true) {
    // Shutter: always back to the viewfinder (rule 7). Wait for the release so
    // taskInput does not see it again as a new press.
    if (digitalRead(SHUTTER_BTN_PIN_2) == LOW) {
      while (digitalRead(SHUTTER_BTN_PIN_2) == LOW) vTaskDelay(pdMS_TO_TICKS(20));
      { InputEvent e; while (xQueueReceive(inputEventQueue, &e, 0) == pdTRUE) {} }
      emergencyExitToIdle();
      return true;
    }

    InputEvent ev;
    if (xQueueReceive(inputEventQueue, &ev, pdMS_TO_TICKS(20)) != pdTRUE) continue;

    // Encoder: turn moves the focus over the fields, OK and <; click on a field
    // edits it (turn = value, click = done), on OK saves, on < cancels.
    // Touch: tap a field, then - / +; OK saves, < cancels.
    int step = 0;
    bool done = false;
    switch (ev.type) {
      case INPUT_ENC_CW:
      case INPUT_ENC_CCW: {
        const int dir = (ev.type == INPUT_ENC_CW) ? 1 : -1;
        if (editing) step = dir;
        else sel = (sel + dir + CLOCK_STOPS) % CLOCK_STOPS;
        break;
      }
      case INPUT_ENC_CLICK:
        if (sel == CLOCK_STOP_OK)        { save = true; done = true; }
        else if (sel == CLOCK_STOP_BACK) done = true;
        else editing = !editing;
        break;
      case INPUT_ENC_LONG: done = true; break;   // also a long touch: cancel
      case INPUT_TOUCH_TAP:
        editing = false;
        if (UI_BACK_HIT.contains(ev.x, ev.y))        done = true;
        else if (UI_ACTION_HIT.contains(ev.x, ev.y)) { save = true; done = true; }
        else if (CLOCK_MINUS_BTN.contains(ev.x, ev.y)) step = -1;
        else if (CLOCK_PLUS_BTN.contains(ev.x, ev.y))  step = 1;
        else {
          for (int f = 0; f < CLOCK_FIELDS; f++)
            if (clockFieldRect(f).contains(ev.x, ev.y)) sel = f;
        }
        break;
      default: break;
    }
    if (done) break;
    if (step && sel < CLOCK_FIELDS) clockStep(v, sel, step);
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      clockDrawFields(v, sel, editing);
      xSemaphoreGive(spiMutex);
    }
  }

  if (save) {
    const time_t t = clockMakeTime(v[2], v[1], v[0], v[3], v[4]);
    Serial.printf("[RTC] Clock set from Settings: %04d-%02d-%02d %02d:%02d\n", v[2], v[1], v[0], v[3], v[4]);
    if (!clockSet(t)) showTFTMessage("RTC WRITE FAILED", TFT_RED, 2000);
  }
  { InputEvent e; while (xQueueReceive(inputEventQueue, &e, 0) == pdTRUE) {} }
  return false;
}
