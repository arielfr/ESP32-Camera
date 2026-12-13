#include "shared.h"
#include "ff.h"   // f_getfree: SD cluster size

// ================= NVS NAMESPACES =================
// "cnt" — file counters (pictureNumber, videoNumber)
// "cam" — camera sensor settings (CameraSettings struct)

// ================= ENCODER STATE TABLE =================
// Quadrature state table — DRAM_ATTR ensures ISR-safe access during flash operations.
// Index = (prevState << 2) | currState, where state = (CLK << 1) | DT.
// +1 = CW step, -1 = CCW step, 0 = invalid/bounce (ignored).
static const DRAM_ATTR int8_t ENC_TABLE[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

// ================= GLOBAL VARIABLE DEFINITIONS =================
// All globals declared as extern in shared.h are defined here (except
// AVI writer globals in avi_writer.cpp and webServer in wifi_server.cpp).

LGFX tft;
SemaphoreHandle_t spiMutex;
volatile AppState appState = STATE_IDLE;
volatile int navBackState = -1;   // see navBackFocused() in shared.h
EventGroupHandle_t appEvents;
QueueHandle_t inputEventQueue = NULL;
SDStatus globalSDState = {false, false, "NO CARD"};
CameraSettings camSettings = { 1, 0, 2, 0, 0, 0, 1, 1, 12, 10, 0, 0, 5, 0 };
camera_config_t config;
int pictureNumber = 0;
TaskHandle_t sdMonitorHandle = NULL;
std::atomic<uint32_t> sdFreeKB{0};
std::atomic<uint32_t> sdClusterBytes{32 * 1024};
static std::atomic<uint32_t> sdCardMB{0};   // raw card size in MB (10^6), for the "SD 64GB" label
int videoNumber = 0;
unsigned long recordingStartTime = 0;
// Free space when the recording started (KB, 0 = unknown) and why the recorder
// asked to stop (EVT_SD_STOP): taskSDMonitor doesn't poll while recording, so the
// recorder itself stops before the card is full, leaving room for idx1/INFO.
static uint32_t recFreeAtStartKB = 0;
enum RecStopReason : uint8_t { REC_STOP_NONE, REC_STOP_FULL, REC_STOP_WRITE_ERROR };
static std::atomic<uint8_t> recStopReason{REC_STOP_NONE};
File videoFile;
TaskHandle_t taskDisplayHandle = NULL;

// Display double buffer
uint8_t *dispBuf[2] = {nullptr, nullptr};
volatile size_t dispLen[2] = {0, 0};
std::atomic<int> dispWriteSlot{0};
std::atomic<int> dispReadSlot{-1};
std::atomic<int> dispRendering{-1};
// Software effect pipeline (idle viewfinder): taskCapture hands a frame to taskFx
// (core 0), which applies the effect while taskDisplay (core 1) pushes the
// previous frame, then publishes it. Slot taskFx is working on, -1 = idle.
static std::atomic<int> dispFxBusy{-1};
static TaskHandle_t taskFxHandle = NULL;

// Recorder pool
uint8_t *recPool[REC_POOL_SIZE] = {nullptr, nullptr, nullptr};
QueueHandle_t recFrameQueue = NULL;
SemaphoreHandle_t recPoolFree = NULL;
int recPoolWriteIdx = 0;

// Audio
int16_t *audioRecBuf = nullptr;
// Copy of recorded frame 12 (the gallery's video thumbnail frame, ~1.2 s in), so
// the thumbnail can be built when recording stops instead of on first view.
static uint8_t *recThumbJpg = nullptr;
static std::atomic<size_t> recThumbLen{0};
static char recVideoPath[GALLERY_NAME_LEN] = "";
i2s_chan_handle_t i2s_rx_handle = NULL;

// Gallery state
char **galleryFiles = nullptr;
int galleryFileCount = 0;
int galleryIndex = 0;
int galleryTypeSelection = 0;
int deleteSelection = 0;
volatile bool galleryNeedsRedraw = false;

// Menu state
int menuMainSelection = 0;
int settingsIndex = 0;
bool settingsEditing = false;
int resetCounterConfirm = 0;

// Encoder ISR state — DRAM_ATTR keeps these in internal SRAM so ISRs
// can access them safely even during flash cache misses (e.g. SD writes).
DRAM_ATTR volatile uint8_t encPrevState = 3;   // both HIGH at boot (INPUT_PULLUP default)
DRAM_ATTR volatile int8_t  encAccum     = 0;   // direction accumulator between detents
DRAM_ATTR volatile uint32_t encSwPressMs = 0;  // timestamp of SW button press edge

// Debug counters: ISR increments, taskInput reads and prints the delta.
// Safe because uint32 reads/writes are atomic on Xtensa; no mutex needed.
#if DEBUG_INPUT
volatile uint32_t dbgEncCw    = 0;
volatile uint32_t dbgEncCcw   = 0;
volatile uint32_t dbgEncClick = 0;
volatile uint32_t dbgEncLong  = 0;
#endif

// ================= TASK PROTOTYPES (file-local) =================
static void taskSDMonitor(void *pvParameters);
static std::atomic<bool> vfGridOn{false};      // rule-of-thirds overlay (NVS cam/vfgrid)
static uint32_t readSdClusterBytes(uint64_t totalBytes);
static void taskCapture(void *pvParameters);
static void taskDisplay(void *pvParameters);
static void taskRecorder(void *pvParameters);
static void taskInput(void *pvParameters);
static void taskFx(void *pvParameters);
static void savePhotoHighRes();
static void drawStatusBar(float fps);
static void encoderISR();
static void encSwISR();
static void runTimelapse();
static void runSelfTimerCountdown();

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
#if DEBUG_BOOT_DELAY
  delay(8000);  // Long delay for Serial Monitor attachment during debugging
#endif
  // No fixed delay otherwise: it only waited for a serial monitor and cost 1 s of
  // boot. (USB serial output before the host reconnects may be lost.)

  // Why did we (re)boot? Brownouts (e.g. WiFi TX peaks on a weak 3.3 V rail) and
  // panics otherwise leave no trace once USB serial reconnects.
  {
    static const char* const reasons[] = {
      "unknown", "power-on", "external pin", "software", "panic", "interrupt WDT",
      "task WDT", "other WDT", "deep sleep", "BROWNOUT", "SDIO", "USB", "JTAG",
      "efuse", "POWER GLITCH", "CPU lockup"
    };  // order of esp_reset_reason_t
    esp_reset_reason_t r = esp_reset_reason();
    Serial.printf("[BOOT] Reset reason: %s (%d)\n",
                  (r >= 0 && r < (int)(sizeof(reasons) / sizeof(reasons[0]))) ? reasons[r] : "?", (int)r);
  }

  WiFi.mode(WIFI_OFF);
  esp_bt_controller_disable();

  // Boot button (GPIO 0) no longer used — mirror and WiFi are in encoder menu.
  pinMode(SHUTTER_BTN_PIN_2, INPUT_PULLUP);

  // DS3231: set the system clock before any task runs (the shutter shares SCL
  // and is not polled yet). Leaves the shutter pin as INPUT_PULLUP.
  rtcInitAtBoot();

  // Touch controller deselected before anything uses the SPI bus: a floating
  // T_CS could make the XPT2046 drive MISO during SD init.
  pinMode(TOUCH_CS, OUTPUT);
  digitalWrite(TOUCH_CS, HIGH);

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT,  INPUT_PULLUP);
  pinMode(ENC_SW,  INPUT_PULLUP);

  spiMutex = xSemaphoreCreateMutex();
  appEvents = xEventGroupCreate();
  inputEventQueue = xQueueCreate(16, sizeof(InputEvent));
  recFrameQueue = xQueueCreate(REC_POOL_SIZE, sizeof(RecFrame));
  recPoolFree = xSemaphoreCreateCounting(REC_POOL_SIZE, REC_POOL_SIZE);

  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, SD_CS_PIN);

  tft.initDisplay();   // init + rotation + clear (see display_config.h)
  Serial.printf("[TFT] Display: %s (%dx%d panel, drawing %dx%d)\n",
                DISPLAY_NAME, SCREEN_W, SCREEN_H, tft.width(), tft.height());

  // Load file counters from NVS
  {
    Preferences p;
    p.begin("cnt", true);  // read-only
    pictureNumber = p.getInt("pic", 0);
    videoNumber   = p.getInt("vid", 0);
    p.end();
  }

  // Load camera settings from NVS
  loadCameraSettings();
  applyScreenFlip();   // before anything is drawn
  {
    Preferences p;
    p.begin("cam", true);
    vfGridOn = p.getBool("vfgrid", false);
    dateStampOn = p.getBool("dstamp", false);
    p.end();
  }

  // Build EXIF metadata block (cached in PSRAM for all photo saves)
  buildExifBlock();

  Serial.printf("Initial image no: %d, video no: %d\n", pictureNumber, videoNumber);

  // CAMERA CONFIG
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  // 24 MHz (the OV2640 maximum). Measured with DEBUG_PERF: the camera, not the SPI
  // push (47 ms), limited the viewfinder. 20 -> 24 MHz: 11.1 -> 14.8 FPS idle,
  // photo capture 1.40 -> 1.19 s.
  config.xclk_freq_hz = 24000000;

  initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);

  allocateBuffers();
  if (DEBUG_PERF) swEffectBenchmark((uint16_t *)dispBuf[0]);

  // Task: SD Card Monitor (Core 0, Priority 1)
  xTaskCreatePinnedToCore(taskSDMonitor, "SD_Mon", 4096, NULL, 1, &sdMonitorHandle, 0);

  // Task: Button/Input Handler (Core 0, Priority 2)
  xTaskCreatePinnedToCore(taskInput, "Input", 6144, NULL, 2, NULL, 0);  // 6 KB: also runs touch calibration

  // Touch panel (ILI9488 build only): polls the XPT2046 and feeds inputEventQueue
  initTouch();

  // Task: AVI Recorder / SD Writer (Core 0, Priority 4)
  xTaskCreatePinnedToCore(taskRecorder, "Recorder", 8192, NULL, 4, NULL, 0);

  // Task: software effect on the preview (Core 0, Priority 3): runs in parallel
  // with the SPI push on core 1 (the effect costs 10-70 ms per frame)
  xTaskCreatePinnedToCore(taskFx, "Fx", 4096, NULL, 3, &taskFxHandle, 0);

  // Task: TFT Display (Core 1, Priority 3)
  xTaskCreatePinnedToCore(taskDisplay, "Display", 16384, NULL, 3, &taskDisplayHandle, 1);

  // Task: Camera Capture (Core 1, Priority 6 - highest)
  xTaskCreatePinnedToCore(taskCapture, "Capture", 8192, NULL, 6, NULL, 1);

  // Attach encoder interrupts AFTER tasks are created so the queue exists.
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT),  encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_SW),  encSwISR,  CHANGE);
  Serial.println("Encoder ISRs attached (CLK+DT+SW).");

  Serial.println("Cam is ready. Tasks launched.");
}

// ================= LOOP =================
void loop() {
  vTaskDelete(NULL);
}

// ================= BUFFER ALLOCATION =================
void allocateBuffers() {
  for (int i = 0; i < 2; i++) {
    dispBuf[i] = (uint8_t*)ps_malloc(DISP_BUF_SIZE);
    if (!dispBuf[i]) Serial.printf("[ERR] dispBuf[%d] alloc failed!\n", i);
  }
  for (int i = 0; i < REC_POOL_SIZE; i++) {
    recPool[i] = (uint8_t*)ps_malloc(REC_BUF_SIZE);
    if (!recPool[i]) Serial.printf("[ERR] recPool[%d] alloc failed!\n", i);
  }
  audioRecBuf = (int16_t*)ps_malloc(AUDIO_REC_BUF_SIZE);
  if (!audioRecBuf) Serial.println("[ERR] audioRecBuf alloc failed!");
  recThumbJpg = (uint8_t*)ps_malloc(REC_BUF_SIZE);
  if (!recThumbJpg) Serial.println("[ERR] recThumbJpg alloc failed!");

  // AVI metadata arrays: allocated ONCE at boot to prevent PSRAM heap fragmentation.
  // startAVI() only clears them with memset; endAVI() never frees them.
  avi_frame_sizes = (uint32_t*)ps_malloc(MAX_AVI_FRAMES * sizeof(uint32_t));
  if (!avi_frame_sizes) Serial.println("[ERR] avi_frame_sizes alloc failed!");
  avi_audio_sizes = (uint32_t*)ps_malloc(MAX_AVI_FRAMES * sizeof(uint32_t));
  if (!avi_audio_sizes) Serial.println("[ERR] avi_audio_sizes alloc failed!");
  avi_chunk_order = (uint8_t*)ps_malloc(MAX_AVI_CHUNKS);
  if (!avi_chunk_order) Serial.println("[ERR] avi_chunk_order alloc failed!");

  thumbInit();
  jpegViewInit();
  swEffectInit();

  Serial.printf("[MEM] Free PSRAM after boot alloc: %u bytes\n",
                heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

// ================= CAMERA SCREEN LAYOUT =================
// Starts dirty so the first camera frame after boot draws the button column.
static std::atomic<bool> vfPanelDirty{true};   // button column needs a full redraw
static std::atomic<bool> vfBarDirty{true};     // bottom bar (GRID / FX) needs a redraw
static std::atomic<bool> vfApplyPending{false};// taskCapture: re-apply sensor settings
// Size of the last HD photo and its quality, for the remaining-photos estimate
static std::atomic<uint32_t> lastPhotoBytes{0};
static std::atomic<int> lastPhotoQuality{-1};
// Bytes per second of the last recording (file size / duration), for the
// remaining-video estimate. Until then: ~10 KB frames x TARGET_FPS + 16-bit audio
// + chunk headers and index (docs/PERFORMANCE.md: frames ~10 KB at quality 12).
static constexpr uint32_t VIDEO_EST_BPS = 10 * 1024 * TARGET_FPS + AUDIO_SAMPLE_RATE * 2 + 1024;
static std::atomic<uint32_t> lastVideoBps{0};
static bool vfPanelRec = false;                // recording state the column was drawn for (taskDisplay)
// Encoder focus on the viewfinder: turn moves it over the bottom-bar buttons and
// MENU (not the shutter, which has its own button), click presses the button.
// FX is a value: click enters edit (turn = effect), click again leaves it.
enum { VF_FOCUS_GRID, VF_FOCUS_TIMER, VF_FOCUS_DATE, VF_FOCUS_FX, VF_FOCUS_MENU, VF_FOCUS_COUNT };
static std::atomic<int> vfFocus{VF_FOCUS_MENU};   // MENU first: a click opens the menu, as before
static std::atomic<bool> vfFxEditing{false};

// Camera screens: preview + button column.
// DEBUG_PERF accumulators (written by taskCapture / taskDisplay, printed 1 Hz;
// approximate counters, no locking needed for a diagnostic).
static uint32_t perfGetUs = 0, perfGetN = 0, perfCopyUs = 0, perfCopyN = 0;
static uint32_t perfLockUs = 0, perfLockN = 0, perfPushUs = 0, perfPushN = 0;
static uint32_t perfFxUs = 0, perfFxN = 0;   // software effect on the preview

static bool isCameraState(AppState s) {
  return s == STATE_IDLE || s == STATE_RECORDING || s == STATE_PHOTO || s == STATE_STOPPING;
}

// Right-hand button column of the full-screen camera layout. Caller holds spiMutex.
static void drawVfSidePanel(bool recording) {
  const int x0 = VF_PANEL_X, cx = VF_PANEL_CX, cy = VF_SHUTTER_CY, r = VF_SHUTTER_R;
  tft.fillRect(x0, 0, VF_PANEL_W, SCREEN_H, TFT_BLACK);
  tft.drawFastVLine(x0, 0, SCREEN_H, 0x2104);

  // Shutter: white ring; grey disc = photo (hold for video), red square = stop
  tft.fillCircle(cx, cy, r, TFT_WHITE);
  tft.fillCircle(cx, cy, r - 5, TFT_BLACK);
  if (recording) tft.fillRoundRect(cx - 22, cy - 22, 44, 44, 6, TFT_RED);
  else           tft.fillCircle(cx, cy, r - 11, 0xC618);

  // MENU (inactive while recording); a cyan border when it has the encoder focus
  const bool menuFocus = !recording && vfFocus == VF_FOCUS_MENU;
  tft.fillRoundRect(x0 + 10, VF_MENU_Y, VF_PANEL_W - 20, VF_MENU_H, 10, recording ? TFT_BLACK : 0x2104);
  for (int k = 0; k < (menuFocus ? 3 : 1); k++)
    tft.drawRoundRect(x0 + 10 + k, VF_MENU_Y + k, VF_PANEL_W - 20 - 2 * k, VF_MENU_H - 2 * k, 10 - k,
                      menuFocus ? TFT_CYAN : (recording ? 0x2104 : 0x7BEF));
  tft.setTextDatum(middle_center);
  tft.setTextSize(3);
  tft.setTextColor(recording ? 0x4208 : TFT_WHITE);
  tft.drawString("MENU", cx, VF_MENU_Y + VF_MENU_H / 2);
  tft.setTextDatum(top_left);
}

// Bottom band of the idle viewfinder: GRID toggle and FX (image effect) buttons.
// Caller holds spiMutex.
static void drawVfBottomBar() {
  tft.fillRect(VF_IMG_X, VF_BOT_BAND_Y, UI_W, SCREEN_H - VF_BOT_BAND_Y, TFT_BLACK);
  // Encoder focus: cyan ring; FX being edited: yellow button
  const int focus = vfFocus;
  const bool fxEdit = vfFxEditing;
  auto button = [focus](const UiRect &r, const char *label, bool active, int id, bool editing = false) {
    tft.fillRoundRect(r.x, r.y, r.w, r.h, 8, editing ? TFT_YELLOW : (active ? 0x0400 : 0x2104));   // dark green when on
    tft.drawRoundRect(r.x, r.y, r.w, r.h, 8, active ? TFT_GREEN : 0x7BEF);
    if (focus == id) {
      for (int k = 1; k <= 2; k++)
        tft.drawRoundRect(r.x - k, r.y - k, r.w + 2 * k, r.h + 2 * k, 8 + k, editing ? TFT_YELLOW : TFT_CYAN);
    }
    tft.setTextDatum(middle_center);
    tft.setTextSize(2);
    tft.setTextColor(editing ? TFT_BLACK : TFT_WHITE);
    tft.drawString(label, r.x + r.w / 2, r.y + r.h / 2 + 1);
  };
  button(VF_GRID_BTN, "GRID", vfGridOn, VF_FOCUS_GRID);
  // Off: what the button is ("TMR", "FX: None"); on: just the value ("5s", "Sepia")
  char tmr[12];
  if (camSettings.selftimer_seconds > 0) snprintf(tmr, sizeof(tmr), "%ds", camSettings.selftimer_seconds);
  else                                   snprintf(tmr, sizeof(tmr), "TMR");
  button(VF_TIMER_BTN, tmr, camSettings.selftimer_seconds > 0, VF_FOCUS_TIMER);
  button(VF_DATE_BTN, "DATE", dateStampOn, VF_FOCUS_DATE);
  const int fxi = constrain(camSettings.special_effect, 0, FX_COUNT - 1);
  button(VF_FX_BTN, fxi == FX_NONE ? "FX: None" : FX_NAMES[fxi], fxi != FX_NONE, VF_FOCUS_FX, fxEdit);
  tft.setTextDatum(top_left);
}

// Photos that still fit on the card. Each file takes whole FAT clusters (often
// 32 KB), and every photo also gets a gallery thumbnail file, so both are rounded
// up. The photo size is the last real one at this quality, else the typical size.
// -1 = no card.
static int remainingPhotos() {
  if (!globalSDState.isMounted) return -1;
  const uint64_t freeB = (uint64_t)sdFreeKB.load() * 1024;
  if (freeB <= SD_RESERVE_BYTES) return 0;
  const uint32_t cl = max<uint32_t>(sdClusterBytes.load(), 512);
  const int q = camSettings.jpeg_quality;
  uint32_t photo = (lastPhotoQuality.load() == q && lastPhotoBytes.load() > 0)
                   ? lastPhotoBytes.load()
                   : PHOTO_QUALITY_EST_KB[photoQualityLevel(q)] * 1024;
  auto roundUp = [cl](uint32_t b) { return (b + cl - 1) / cl * cl; };
  const uint32_t per = roundUp(photo) + roundUp(THUMB_W * THUMB_H * 2 + 64);
  return (int)min<uint64_t>((freeB - SD_RESERVE_BYTES) / per, 999999);   // fits the band
}

// Minutes of video that still fit on the card (-1 = no card).
static int remainingVideoMinutes() {
  if (!globalSDState.isMounted) return -1;
  const uint64_t freeB = (uint64_t)sdFreeKB.load() * 1024;
  if (freeB <= SD_RESERVE_BYTES) return 0;
  const uint32_t bps = lastVideoBps.load() ? lastVideoBps.load() : VIDEO_EST_BPS;
  return (int)min<uint64_t>((freeB - SD_RESERVE_BYTES) / bps / 60, 999 * 60 + 59);
}

// Top band: photos left on the left, video time left on the right (red dot =
// recording time). Caller holds spiMutex.
static void drawVfPhotosLeft() {
  tft.fillRect(VF_IMG_X, 0, UI_W, VF_IMG_Y, TFT_BLACK);
  const int n = remainingPhotos();
  if (n < 0) return;   // no card: the column already says NO SD
  // Thousands separated with a dot (80.081): big cards give 5-6 digit counts
  char num[12];
  if (n >= 1000) snprintf(num, sizeof(num), "%d.%03d", n / 1000, n % 1000);
  else           snprintf(num, sizeof(num), "%d", n);
  char t[28];
  snprintf(t, sizeof(t), "%s photo%s", num, n == 1 ? "" : "s");   // "left" dropped: no room for both
  tft.setTextSize(2);
  tft.setTextDatum(middle_left);
  tft.setTextColor(n < 20 ? TFT_ORANGE : 0xBDF7);
  tft.drawString(t, VF_IMG_X + 8, VF_IMG_Y / 2);

  const int m = remainingVideoMinutes();
  char v[16];
  if (m >= 60) snprintf(v, sizeof(v), "%dh%02dm", m / 60, m % 60);
  else         snprintf(v, sizeof(v), "%d min", m);
  tft.setTextDatum(middle_right);
  tft.setTextColor(m < 5 ? TFT_ORANGE : 0xBDF7);
  const int right = VF_IMG_X + UI_W - 8;
  tft.drawString(v, right, VF_IMG_Y / 2);
  tft.fillCircle(right - tft.textWidth(v) - 12, VF_IMG_Y / 2, 5, TFT_RED);
  tft.setTextDatum(top_left);
}

void vfToggleGrid() {
  vfGridOn = !vfGridOn;
  Preferences p;
  p.begin("cam", false);
  p.putBool("vfgrid", vfGridOn);
  p.end();
  vfBarDirty = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

void vfToggleDateStamp() {
  dateStampOn = !dateStampOn;
  Preferences p;
  p.begin("cam", false);
  p.putBool("dstamp", dateStampOn);
  p.end();
  vfBarDirty = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

void vfCycleTimer() {
  int i = 0;
  while (i < SELFTIMER_STEP_COUNT && SELFTIMER_STEPS[i] != camSettings.selftimer_seconds) i++;
  camSettings.selftimer_seconds = SELFTIMER_STEPS[(i + 1) % SELFTIMER_STEP_COUNT];   // unknown -> Off
  saveCameraSettings();
  vfBarDirty = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

void vfCycleEffect(int dir) {
  camSettings.special_effect = (camSettings.special_effect + dir + FX_COUNT) % FX_COUNT;
  saveCameraSettings();
  vfApplyPending = true;   // applied by taskCapture between frames (it owns the sensor)
  vfBarDirty = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

// Status block at the top of the button column: FPS (or REC + time), SD.
// Caller holds spiMutex.
static void drawVfStatus(float fps, bool recording) {
  const int x0 = VF_PANEL_X + 1, cx = VF_PANEL_CX;
  tft.fillRect(x0, 0, VF_PANEL_W - 1, 90, TFT_BLACK);
  tft.setTextSize(2);

  // Each line is centred in the column; a dot + label pair is centred as a group.
  auto dotLabel = [&](int cy, uint16_t dotColor, bool drawDot, const char *label, uint16_t color) {
    const int dotR = 7, gap = 8;
    int w = 2 * dotR + gap + tft.textWidth(label);
    int left = cx - w / 2;
    if (drawDot) tft.fillCircle(left + dotR, cy, dotR, dotColor);
    tft.setTextDatum(middle_left);
    tft.setTextColor(color);
    tft.drawString(label, left + 2 * dotR + gap, cy);
  };

  // Same column in idle and while recording
  char f[16];
  snprintf(f, sizeof(f), "FPS %.1f", fps);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_GREEN);
  tft.drawString(f, cx, 21);

  bool sdOk = globalSDState.isMounted && !globalSDState.isFull;
  // Card size as printed on it: decimal GB from the raw size (a "64GB" card is
  // ~63.9e9 bytes; the FAT volume is smaller, the counters above show free space)
  char sdLabel[16] = "SD";
  const uint32_t mb = sdCardMB.load();
  if (mb >= 1000)  snprintf(sdLabel, sizeof(sdLabel), "SD %luGB", (unsigned long)((mb + 500) / 1000));
  else if (mb > 0) snprintf(sdLabel, sizeof(sdLabel), "SD %luMB", (unsigned long)mb);
  dotLabel(51, sdOk ? TFT_GREEN : TFT_RED, true,
           !globalSDState.isMounted ? "NO SD" : (globalSDState.isFull ? "SD FULL" : sdLabel),
           sdOk ? TFT_WHITE : TFT_RED);

  if (!recording) drawVfPhotosLeft();

  if (recording) {
    // Elapsed time with a blinking REC dot, centred in the band below the preview
    const int bandY = VF_IMG_Y + UI_H, bandH = SCREEN_H - bandY;
    tft.fillRect(VF_IMG_X, bandY, UI_W, bandH, TFT_BLACK);
    unsigned long e = (millis() - recordingStartTime) / 1000;
    char t[12];
    snprintf(t, sizeof(t), "%02d:%02d:%02d", (int)(e / 3600), (int)((e % 3600) / 60), (int)(e % 60));
    tft.setTextSize(2);
    const int cxTime = VF_IMG_X + UI_W / 2;
    int w = 2 * 7 + 8 + tft.textWidth(t);
    int left = cxTime - w / 2;
    if ((millis() / 500) % 2 == 0) tft.fillCircle(left + 7, bandY + bandH / 2, 7, TFT_RED);
    tft.setTextDatum(middle_left);
    tft.setTextColor(TFT_WHITE);
    tft.drawString(t, left + 2 * 7 + 8, bandY + bandH / 2);
  }
  tft.setTextDatum(top_left);
}

// Centred transient message. Pausing taskDisplay during the hold is essential
// in IDLE — otherwise the next camera frame pushes over the text within ~40 ms
// and the user only sees a one-frame flash of e.g. "NO SD CARD!".
void showTFTMessage(const char *msg, uint16_t color, int durationMs) {
  AppState saved = appState;
  bool pauseDisplay = (durationMs > 0 && saved == STATE_IDLE);
  if (pauseDisplay) appState = STATE_PHOTO;

  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    // Centred on the camera preview on camera screens, on the active area otherwise
    int cx, cy;
    if (saved == STATE_IDLE || saved == STATE_RECORDING) {
      cx = vfOriginX() + UI_W / 2;  cy = vfOriginY() + UI_H / 2;
    } else {
      cx = tft.width() / 2;         cy = tft.height() / 2;
    }
    tft.fillRoundRect(cx - 140, cy - 30, 280, 60, 10, TFT_BLACK);
    tft.drawRoundRect(cx - 140, cy - 30, 280, 60, 10, color);
    tft.setTextDatum(middle_center);
    tft.setTextSize(2);
    tft.setTextColor(color);
    tft.drawString(msg, cx, cy);
    tft.setTextDatum(top_left);
    xSemaphoreGive(spiMutex);
  }
  if (durationMs > 0) vTaskDelay(pdMS_TO_TICKS(durationMs));

  if (pauseDisplay) appState = saved;
}

// ================= HELPER: EMERGENCY EXIT =================
// Exits any menu/gallery state back to IDLE. Reverts uncommitted settings edits,
// frees gallery memory, reinits camera and clears the screen.
void emergencyExitToIdle() {
  Serial.println("[MENU] Emergency exit -> IDLE");
  navBackState = -1;   // no encoder focus left on a back button for next time
  if (settingsEditing) {
    loadCameraSettings();
    settingsEditing = false;
  }
  freeGalleryFiles();
  initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    xSemaphoreGive(spiMutex);
  }
  appState = STATE_IDLE;
}

// ================= TASK: SD MONITOR (Core 0, Priority 1) =================
static void taskSDMonitor(void *pvParameters) {
  while (true) {
    // WiFi mode: lightweight SD presence check only.
    // Skip remount attempts (SD.end/begin) to avoid colliding with active downloads.
    // Update globalSDState so web routes return correct errors if SD removed.
    // Update TFT status so user can see SD state without browser.
    if (appState == STATE_WIFI_MODE) {
      if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        bool wasMounted = globalSDState.isMounted;
        if (SD.cardType() == CARD_NONE || SD.totalBytes() == 0) {
          globalSDState.isMounted = false;
          globalSDState.isFull = false;
          globalSDState.errorMsg = "SD REMOVED";
        } else {
          globalSDState.isMounted = true;
          uint64_t freeBytes = SD.totalBytes() - SD.usedBytes();
          sdFreeKB = (uint32_t)(freeBytes / 1024);
          globalSDState.isFull = (freeBytes < SD_RESERVE_BYTES);
          globalSDState.errorMsg = globalSDState.isFull ? "SD FULL" : "READY";
        }
        xSemaphoreGive(spiMutex);

        // SD state changed — update TFT bottom bar (not over the firmware update screen)
        if (wasMounted != globalSDState.isMounted && !otaActive) {
          if (!globalSDState.isMounted) {
            Serial.println("[WIFI] SD card removed during WiFi mode.");
            if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(200))) {
              // Red banner over the bottom text lines of the pairing screen
              tft.fillRect(0, SCREEN_H - 34, SCREEN_W, 34, TFT_RED);
              uiFont(&fonts::FreeSansBold12pt7b);
              tft.setTextDatum(middle_center);
              tft.setTextColor(TFT_WHITE);
              tft.drawString("SD CARD REMOVED", SCREEN_W / 2, SCREEN_H - 17);
              uiResetFont();
              xSemaphoreGive(spiMutex);
            }
          } else {
            Serial.println("[WIFI] SD card re-inserted during WiFi mode.");
            drawWiFiQRScreen(WiFi.softAPIP());  // restore the normal pairing screen
          }
        }
      }
      vTaskDelay(pdMS_TO_TICKS(3000));
      continue;
    }

    // During recording: skip SD polling entirely. SD removal and space
    // exhaustion are caught by taskRecorder's write error path, which sends
    // EVT_SD_STOP. Polling here would compete for spiMutex with the recorder
    // on every cycle, reducing effective write throughput.
    if (appState == STATE_RECORDING || appState == STATE_STOPPING) {
      vTaskDelay(pdMS_TO_TICKS(2000));
      continue;
    }

    bool justMounted = false;
    if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {

      bool currentMount = false;
      bool currentFull = false;
      String msg = "";
      const bool wasMounted = globalSDState.isMounted;

      if (SD.cardType() == CARD_NONE || SD.totalBytes() == 0) {
        SD.end();
        if (!SD.begin(SD_CS_PIN, SPI, SD_SPI_HZ)) {
          currentMount = false;
          msg = "NO SD CARD";
        }
        else {
          currentMount = true;
        }
      }
      else {
        currentMount = true;
      }

      if (currentMount) {
        uint64_t total = SD.totalBytes();
        uint64_t used = SD.usedBytes();
        uint64_t freeSpace = total - used;
        sdFreeKB = (uint32_t)(freeSpace / 1024);
        if (!wasMounted) {
          sdClusterBytes = readSdClusterBytes(total);
          sdCardMB = (uint32_t)(SD.cardSize() / 1000000ULL);
        }

        if (freeSpace < SD_RESERVE_BYTES) {
          currentFull = true;
          msg = "SD FULL";
        }
        else {
          currentFull = false;
          msg = "READY";
        }
      } else {
        sdFreeKB = 0;
      }

      globalSDState.isMounted = currentMount;
      globalSDState.isFull = currentFull;
      globalSDState.errorMsg = msg;
      justMounted = currentMount && !wasMounted;

      xSemaphoreGive(spiMutex);
    }

    // A recording cut by a power loss or a pulled card is repaired as soon as the
    // card is back (takes spiMutex in batches; the viewfinder keeps running).
    if (justMounted || (globalSDState.isMounted && aviRecoveryPending.exchange(false))) {
      recoverInterruptedVideo();
    }

    // With a card: poll every 2 s (removal, free space). Without one, every
    // SD.begin() attempt holds the shared bus ~600 ms and the viewfinder stutters
    // (5-10 FPS instead of ~15), so retry less and less often: 3, 6, 12, 15 s.
    // Anything that needs the card calls sdRequestCheck() to retry right away.
    static uint32_t noCardDelayMs = 0;
    if (globalSDState.isMounted) noCardDelayMs = 0;
    else noCardDelayMs = noCardDelayMs == 0 ? 3000 : min<uint32_t>(noCardDelayMs * 2, 15000);
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(globalSDState.isMounted ? 2000 : noCardDelayMs));
  }
}

// Wakes taskSDMonitor for an immediate mount attempt (e.g. the user just tried to
// take a photo without a card: the card may have been inserted since the last try).
void sdRequestCheck() {
  if (sdMonitorHandle) xTaskNotifyGive(sdMonitorHandle);
}

// FAT cluster size of the mounted card, for the remaining-photos estimate: every
// file takes whole clusters (often 32 KB), which matters for ~40 KB photos.
// The Arduino SD class hides its FatFs drive number, so read drive "0:" and accept
// it only if it is the same volume (same total size). Caller holds spiMutex.
static uint32_t readSdClusterBytes(uint64_t totalBytes) {
  FATFS *fs = nullptr;
  DWORD freeClust = 0;
  if (f_getfree("0:", &freeClust, &fs) == FR_OK && fs) {
#if FF_MAX_SS != FF_MIN_SS
    const uint32_t ss = fs->ssize;
#else
    const uint32_t ss = FF_MAX_SS;
#endif
    const uint32_t cluster = (uint32_t)fs->csize * ss;
    if ((uint64_t)cluster * (fs->n_fatent - 2) == totalBytes) {
      Serial.printf("[SD] Cluster size: %u bytes\n", (unsigned)cluster);
      return cluster;
    }
  }
  Serial.println("[SD] Cluster size unknown, assuming 32 KB");
  return 32 * 1024;
}

// ================= NAVIGATION STATE MACHINE =================
// Handles one encoder-style event (CW/CCW/CLICK/LONG) for the current menu state.
// Runs only in taskInput; touch gestures reach it through translateTouch().
//
// Touch emits the encoder event that does what the tapped button does (e.g. a
// swipe = CW = next photo). The physical encoder instead moves a focus over the
// buttons (see ENCODER FOCUS in shared.h), so the two are told apart by navTouch.
static bool navTouch = false;   // the event comes from translateTouch, not the encoder

static void navRedraw() {
  galleryNeedsRedraw = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

static void navSetBack(bool on) { navBackState = on ? (int)appState : -1; }

// Encoder turn over `count` list items plus the header back button, which sits
// between the last item and the first (reachable from either end).
static void navListStep(bool cw, int &sel, int count) {
  if (navBackFocused()) {
    navSetBack(false);
    sel = cw ? 0 : count - 1;
  } else if (cw ? sel >= count - 1 : sel <= 0) {
    navSetBack(true);
  } else {
    sel += cw ? 1 : -1;
  }
}

// Screens whose back is "long press": a click on the focused back button is one.
static bool navBackIsLong(AppState s) {
  return s == STATE_GALLERY_TYPE || s == STATE_GALLERY_PHOTOS || s == STATE_GALLERY_VIDEOS ||
         s == STATE_GALLERY_PHOTO_VIEW || s == STATE_GALLERY_VIDEO_VIEW ||
         s == STATE_DELETE_CONFIRM || (s == STATE_SETTINGS && !settingsEditing);
}

// Grids: the back button sits between the last cell and the first. Returns true
// when this turn moved the focus to or from it (the normal cell step otherwise).
static bool navGridBackStep(bool cw) {
  if (navBackFocused()) {
    navSetBack(false);
    const int oldPage = gridPage;
    galleryIndex = cw ? 0 : galleryFileCount - 1;
    gridPage = galleryIndex / GRID_ITEMS_PER_PAGE;
    if (gridPage != oldPage) navRedraw();   // new page: full redraw
    else gridRefreshFocus();                // header + cursor only
    return true;
  }
  if (cw ? galleryIndex >= galleryFileCount - 1 : galleryIndex <= 0) {
    navSetBack(true);
    gridRefreshFocus();
    return true;
  }
  return false;
}

// Photo / video view: turning still changes the photo; turning back past the
// first one moves the focus to <, and turning forward from there leaves it.
static bool navMediaBackStep(const InputEvent &ev) {
  if (ev.type == INPUT_ENC_CW && navBackFocused()) {
    navSetBack(false);
    mediaRefreshHeader();
    return true;
  }
  if (ev.type == INPUT_ENC_CCW && (navBackFocused() || galleryIndex == 0)) {
    if (!navBackFocused()) {
      navSetBack(true);
      mediaRefreshHeader();
    }
    return true;
  }
  return false;
}

static void handleNavEvent(const InputEvent &evIn) {
  InputEvent ev = evIn;
  if (navTouch) {
    navSetBack(false);   // a tap acts directly; the encoder focus starts over
  } else if (ev.type == INPUT_ENC_CLICK && navBackFocused() && navBackIsLong(appState)) {
    navSetBack(false);
    ev.type = INPUT_ENC_LONG;
  }
  // Going back (long press) leaves this screen: don't bring the focus back with it
  if (ev.type == INPUT_ENC_LONG) navSetBack(false);

  switch (appState) {
    case STATE_IDLE:
      if (navTouch) {
        if (vfFxEditing) {   // a tap ends an FX edit started with the encoder
          vfFxEditing = false;
          vfBarDirty = true;
        }
        if (ev.type == INPUT_ENC_CLICK) {
          // Menu is always accessible regardless of SD state.
          // SD checks happen per-item (Gallery, WiFi) inside STATE_MENU_MAIN.
          menuMainSelection = 0;
          enterMenuMain();
        } else if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
          vfCycleEffect(ev.type == INPUT_ENC_CW ? 1 : -1);   // the FX button
        }
        break;
      }
      if (vfFxEditing) {
        // Editing FX: turn = effect, click (or long press) = done
        if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
          vfCycleEffect(ev.type == INPUT_ENC_CW ? 1 : -1);
        } else if (ev.type == INPUT_ENC_CLICK || ev.type == INPUT_ENC_LONG) {
          vfFxEditing = false;
          vfBarDirty = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
        break;
      }
      if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        const int old = vfFocus;
        const int dir = (ev.type == INPUT_ENC_CW) ? 1 : -1;
        vfFocus = (old + dir + VF_FOCUS_COUNT) % VF_FOCUS_COUNT;
        vfBarDirty = true;
        if (old == VF_FOCUS_MENU || vfFocus == VF_FOCUS_MENU) vfPanelDirty = true;   // MENU's border
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_CLICK) {
        switch (vfFocus.load()) {
          case VF_FOCUS_GRID:  vfToggleGrid(); break;
          case VF_FOCUS_TIMER: vfCycleTimer(); break;
          case VF_FOCUS_DATE:  vfToggleDateStamp(); break;
          case VF_FOCUS_FX:
            vfFxEditing = true;
            vfBarDirty = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            break;
          default:
            menuMainSelection = 0;
            enterMenuMain();
            break;
        }
      }
      break;

    case STATE_MENU_MAIN:
      if (ev.type == INPUT_ENC_CW) {
        menuMainSelection = (menuMainSelection + 1) % MENU_MAIN_SLOTS;
        galleryNeedsRedraw = true;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_CCW) {
        menuMainSelection = (menuMainSelection + MENU_MAIN_SLOTS - 1) % MENU_MAIN_SLOTS;
        galleryNeedsRedraw = true;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_CLICK) {
        switch (menuMainSelection) {
          case 0: // Gallery — requires SD
            if (!globalSDState.isMounted) {
              sdRequestCheck();
              showTFTMessage("SD REQUIRED!", TFT_RED, 2000);
              galleryNeedsRedraw = true;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
              break;
            }
            galleryTypeSelection = 0;
            galleryNeedsRedraw = true;
            appState = STATE_GALLERY_TYPE;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            break;
          case 1: // WiFi — requires SD
            if (!globalSDState.isMounted) {
              sdRequestCheck();
              showTFTMessage("SD REQUIRED!", TFT_RED, 2000);
              galleryNeedsRedraw = true;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
              break;
            }
            startWiFiMode();
            break;
          case 2: // Settings — no SD needed
            settingsIndex = 0;
            settingsEditing = false;
            galleryNeedsRedraw = true;
            appState = STATE_SETTINGS;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            break;
          case 3: // Timelapse — requires SD
            if (!globalSDState.isMounted) {
              sdRequestCheck();
              showTFTMessage("SD REQUIRED!", TFT_RED, 2000);
              galleryNeedsRedraw = true;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
              break;
            }
            appState = STATE_TIMELAPSE;
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            break;
          case 4: // Slideshow — requires SD
            if (!globalSDState.isMounted) {
              sdRequestCheck();
              showTFTMessage("SD REQUIRED!", TFT_RED, 2000);
              galleryNeedsRedraw = true;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
              break;
            }
            appState = STATE_SLIDESHOW;
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            break;
          case MENU_MAIN_BACK: // header back button -> viewfinder
            exitMenuToIdle();
            break;
        }
      } else if (ev.type == INPUT_ENC_LONG) {
        exitMenuToIdle();
      }
      break;

    case STATE_WIFI_MODE:
      // Leaving tears down the server and the OTA task: not while an update is
      // writing the flash (it ends by restarting, or fails back to this screen).
      if (otaActive) break;
      if (ev.type == INPUT_ENC_CLICK || ev.type == INPUT_ENC_LONG) {
        stopWiFiMode();
      }
      break;

    case STATE_GALLERY_TYPE:
      if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        if (navTouch) galleryTypeSelection = 1 - galleryTypeSelection;
        else navListStep(ev.type == INPUT_ENC_CW, galleryTypeSelection, 2);   // Photos, Videos, <
        galleryNeedsRedraw = true;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_CLICK) {
        drawGalleryStatus("Scanning SD card...", TFT_YELLOW);
        scanGalleryFiles(galleryTypeSelection == 1);
        if (galleryFileCount > 0) {
          galleryIndex = 0;
          gridPage = 0;
          galleryNeedsRedraw = true;
          appState = (galleryTypeSelection == 0) ? STATE_GALLERY_PHOTOS : STATE_GALLERY_VIDEOS;
        } else {
          drawGalleryStatus("No files found", TFT_RED);
        }
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_LONG) {
        freeGalleryFiles();
        galleryNeedsRedraw = true;
        menuMainSelection = 0;
        appState = STATE_MENU_MAIN;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      }
      break;

    case STATE_GALLERY_PHOTOS: {
      // Grid view: cursor moves between cells, page changes trigger full redraw
      if (!navTouch && (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) &&
          navGridBackStep(ev.type == INPUT_ENC_CW)) {
        // the back button took or gave the focus (handled)
      } else if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        int oldIdx = galleryIndex;
        int oldPage = gridPage;
        if (ev.type == INPUT_ENC_CW && galleryIndex < galleryFileCount - 1) {
          galleryIndex++;
        } else if (ev.type == INPUT_ENC_CCW && galleryIndex > 0) {
          galleryIndex--;
        }
        gridPage = galleryIndex / GRID_ITEMS_PER_PAGE;
        if (gridPage != oldPage) {
          // Page changed — full grid redraw
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (galleryIndex != oldIdx) {
          // Same page — just move the cursor border
          int pageStart = gridPage * GRID_ITEMS_PER_PAGE;
          int oldLocal = oldIdx - pageStart;
          int newLocal = galleryIndex - pageStart;
          clearGridCursor(oldLocal % GRID_COLS, oldLocal / GRID_COLS);
          drawGridCursor(newLocal % GRID_COLS, newLocal / GRID_COLS, TFT_CYAN);
        }
      } else if (ev.type == INPUT_ENC_CLICK) {
        // Drill down to detail view
        galleryNeedsRedraw = true;
        appState = STATE_GALLERY_PHOTO_VIEW;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_LONG) {
        freeGalleryFiles();
        galleryNeedsRedraw = true;
        appState = STATE_GALLERY_TYPE;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      }
      break;
    }

    case STATE_GALLERY_PHOTO_VIEW:
      // Detail view: CW/CCW = prev/next, CLICK = delete, LONG = back to grid.
      // Encoder: turning back past the first photo puts the focus on <.
      if (!navTouch && navMediaBackStep(ev)) {
        // handled
      } else if (ev.type == INPUT_ENC_CW) {
        if (galleryIndex < galleryFileCount - 1) {
          galleryIndex++;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
      } else if (ev.type == INPUT_ENC_CCW) {
        if (galleryIndex > 0) {
          galleryIndex--;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
      } else if (ev.type == INPUT_ENC_CLICK) {
        deleteSelection = 0;
        galleryNeedsRedraw = true;
        appState = STATE_DELETE_CONFIRM;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_LONG) {
        // Return to grid, update gridPage to match current index
        gridPage = galleryIndex / GRID_ITEMS_PER_PAGE;
        galleryNeedsRedraw = true;
        appState = STATE_GALLERY_PHOTOS;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      }
      break;

    case STATE_GALLERY_VIDEOS: {
      // Video grid view
      if (!navTouch && (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) &&
          navGridBackStep(ev.type == INPUT_ENC_CW)) {
        // the back button took or gave the focus (handled)
      } else if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        int oldIdx = galleryIndex;
        int oldPage = gridPage;
        if (ev.type == INPUT_ENC_CW && galleryIndex < galleryFileCount - 1) {
          galleryIndex++;
        } else if (ev.type == INPUT_ENC_CCW && galleryIndex > 0) {
          galleryIndex--;
        }
        gridPage = galleryIndex / GRID_ITEMS_PER_PAGE;
        if (gridPage != oldPage) {
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (galleryIndex != oldIdx) {
          int pageStart = gridPage * GRID_ITEMS_PER_PAGE;
          int oldLocal = oldIdx - pageStart;
          int newLocal = galleryIndex - pageStart;
          clearGridCursor(oldLocal % GRID_COLS, oldLocal / GRID_COLS);
          drawGridCursor(newLocal % GRID_COLS, newLocal / GRID_COLS, TFT_CYAN);
        }
      } else if (ev.type == INPUT_ENC_CLICK) {
        // Drill down to video detail view
        galleryNeedsRedraw = true;
        appState = STATE_GALLERY_VIDEO_VIEW;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_LONG) {
        freeGalleryFiles();
        galleryNeedsRedraw = true;
        appState = STATE_GALLERY_TYPE;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      }
      break;
    }

    case STATE_GALLERY_VIDEO_VIEW:
      // Video detail view: CW/CCW = prev/next, CLICK = play, LONG = back to grid
      if (!navTouch && navMediaBackStep(ev)) {
        // handled
      } else if (ev.type == INPUT_ENC_CW) {
        if (galleryIndex < galleryFileCount - 1) {
          galleryIndex++;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
      } else if (ev.type == INPUT_ENC_CCW) {
        if (galleryIndex > 0) {
          galleryIndex--;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
      } else if (ev.type == INPUT_ENC_CLICK) {
        appState = STATE_VIDEO_PLAYING;
        galleryNeedsRedraw = true;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_LONG) {
        gridPage = galleryIndex / GRID_ITEMS_PER_PAGE;
        galleryNeedsRedraw = true;
        appState = STATE_GALLERY_VIDEOS;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      }
      break;

    case STATE_DELETE_CONFIRM:
      if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        if (navTouch) deleteSelection = 1 - deleteSelection;
        else navListStep(ev.type == INPUT_ENC_CW, deleteSelection, 2);   // Cancel, Delete, <
        galleryNeedsRedraw = true;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      } else if (ev.type == INPUT_ENC_CLICK) {
        if (deleteSelection == 1 && galleryFileCount > 0) {
          // Delete the file (photos or videos)
          bool ok = false;
          if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
            ok = SD.remove(galleryFiles[galleryIndex]);
            xSemaphoreGive(spiMutex);
          }
          Serial.printf("[GAL] Delete %s: %s\n", galleryFiles[galleryIndex], ok ? "OK" : "FAIL");
          if (ok) {
            thumbRemoveFile(galleryFiles[galleryIndex]);
            galleryRemoveEntry(galleryIndex);   // under the list mutex (taskDisplay reads it)
          }
          // Return to grid view (or type selector if empty)
          if (galleryFileCount > 0) {
            gridPage = galleryIndex / GRID_ITEMS_PER_PAGE;
            appState = (galleryTypeSelection == 0) ? STATE_GALLERY_PHOTOS : STATE_GALLERY_VIDEOS;
          } else {
            freeGalleryFiles();
            appState = STATE_GALLERY_TYPE;
          }
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else {
          // "Cancel" selected (deleteSelection == 0): back to the detail view
          appState = (galleryTypeSelection == 0) ? STATE_GALLERY_PHOTO_VIEW : STATE_GALLERY_VIDEO_VIEW;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
      } else if (ev.type == INPUT_ENC_LONG) {
        // Cancel — go back to detail view
        appState = (galleryTypeSelection == 0) ? STATE_GALLERY_PHOTO_VIEW : STATE_GALLERY_VIDEO_VIEW;
        galleryNeedsRedraw = true;
        if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
      }
      break;

    case STATE_SETTINGS: {
      // Settings menu: browse or edit camera parameters.
      // settingsIndex is the row on screen; sid is the setting it shows.
      const int sid = settingId(settingsIndex);
      if (!settingsEditing) {
        // Browsing mode: CW/CCW move highlight, CLICK enters edit.
        // Encoder: the back button is one more stop, between the last row and the first.
        if (!navTouch && (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW)) {
          navListStep(ev.type == INPUT_ENC_CW, settingsIndex, SETTINGS_COUNT);
          navRedraw();
        } else if (ev.type == INPUT_ENC_CW) {
          settingsIndex = (settingsIndex + 1) % SETTINGS_COUNT;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (ev.type == INPUT_ENC_CCW) {
          settingsIndex = (settingsIndex + SETTINGS_COUNT - 1) % SETTINGS_COUNT;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (ev.type == INPUT_ENC_CLICK && sid == SET_ID_TOUCH_CAL) {
          // Touch calibration (index 16) — runs immediately, no edit mode
          runTouchCalibration();
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (ev.type == INPUT_ENC_CLICK && sid == SET_ID_CLOCK) {
          // Date & Time editor — blocking, like the calibration
          if (runClockEditor()) break;   // shutter pressed: already back in IDLE
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (ev.type == INPUT_ENC_CLICK) {
          resetCounterConfirm = 0;  // safety: always start at "No"
          settingsEditing = true;
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        } else if (ev.type == INPUT_ENC_LONG) {
          // Save and return to main menu
          saveCameraSettings();
          galleryNeedsRedraw = true;
          menuMainSelection = 0;
          appState = STATE_MENU_MAIN;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
        }
      } else {
        // Editing mode: CW/CCW adjust value, CLICK confirms

        // Special case: counter reset (index 12) — action-type setting
        if (sid == 12) {
          if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
            resetCounterConfirm = 1 - resetCounterConfirm;
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          } else if (ev.type == INPUT_ENC_CLICK) {
            if (resetCounterConfirm == 1) {
              // Execute counter reset
              pictureNumber = 0;
              videoNumber = 0;
              { Preferences p; p.begin("cnt", false); p.putInt("pic", 0); p.putInt("vid", 0); p.end(); }
              Serial.println("[NVS] File counters reset to 0.");

              // Show warning on TFT
              settingsEditing = false;
              resetCounterConfirm = 0;
              if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
                // Full-screen notice (the Settings screen is on the 480x320 layout)
                tft.fillScreen(TFT_BLACK);
                uiDrawHeader("COUNTERS RESET", TFT_GREEN, false);
                tft.setTextDatum(middle_center);
                uiFont(&fonts::FreeSansBold18pt7b);
                tft.setTextColor(TFT_RED);
                tft.drawString("WARNING", SCREEN_W / 2, 100);
                uiFont(&fonts::FreeSans12pt7b);
                tft.setTextColor(TFT_WHITE);
                tft.drawString("Photos and videos now start again at 0,", SCREEN_W / 2, 150);
                tft.drawString("so the gallery order will be wrong.", SCREEN_W / 2, 178);
                tft.setTextColor(TFT_CYAN);
                tft.drawString("Back up your files via WiFi,", SCREEN_W / 2, 226);
                tft.drawString("then delete them from the SD card.", SCREEN_W / 2, 254);
                uiResetFont();
                tft.setTextDatum(top_left);
                xSemaphoreGive(spiMutex);
              }
              vTaskDelay(pdMS_TO_TICKS(4000));
              galleryNeedsRedraw = true;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            } else {
              // "No" selected — cancel
              settingsEditing = false;
              resetCounterConfirm = 0;
              galleryNeedsRedraw = true;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            }
          } else if (ev.type == INPUT_ENC_LONG) {
            // Cancel
            settingsEditing = false;
            resetCounterConfirm = 0;
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          }
          break;  // handled — skip normal val logic
        }

        // Special case: WiFi reset (index 15) — action-type setting, same flow
        if (sid == 15) {
          if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
            resetCounterConfirm = 1 - resetCounterConfirm;
          } else if (ev.type == INPUT_ENC_CLICK) {
            if (resetCounterConfirm == 1) resetWiFiCredentials();
            settingsEditing = false;
            resetCounterConfirm = 0;
          } else if (ev.type == INPUT_ENC_LONG) {
            settingsEditing = false;
            resetCounterConfirm = 0;
          }
          galleryNeedsRedraw = true;
          if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          break;  // handled — skip normal val logic
        }

        int *val = nullptr;
        int lo = 0, hi = 0;
        switch (sid) {
          case 0: val = &camSettings.brightness;    lo = -2; hi = 2; break;
          case 1: val = &camSettings.contrast;      lo = -2; hi = 2; break;
          case 2: val = &camSettings.saturation;    lo = -2; hi = 2; break;
          case 3: val = &camSettings.ae_level;      lo = -2; hi = 2; break;
          case 4: val = &camSettings.wb_mode;       lo = 0;  hi = 4; break;
          case 5: val = &camSettings.special_effect; lo = 0; hi = FX_COUNT - 1; break;
          case 6: val = &camSettings.hmirror;       lo = 0;  hi = 1; break;
          case 7: val = &camSettings.vflip;         lo = 0;  hi = 1; break;
          case SET_ID_PHOTO_Q: val = &camSettings.jpeg_quality; break;   // presets below
          case 9: val = &camSettings.timelapse_interval; break;
          case 10: val = &camSettings.rec_max_seconds;  break;
          case 13: val = &camSettings.selftimer_seconds; break;
          case 14: val = &camSettings.slideshow_interval; break;
          case SET_ID_DATE_FMT: val = &camSettings.date_format; lo = 0; hi = 1; break;
          case SET_ID_SCREEN_FLIP: val = &camSettings.screen_flip; lo = 0; hi = 1; break;
        }
        if (val) {
          if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
            bool cw = (ev.type == INPUT_ENC_CW);
            if (sid == SET_ID_PHOTO_Q) {
              // Photo Quality levels, worst to best: + = better quality
              int li = photoQualityLevel(*val);
              if (cw && li < PHOTO_QUALITY_COUNT - 1) li++;
              else if (!cw && li > 0) li--;
              *val = PHOTO_QUALITY_LEVELS[li];
            } else if (sid == 9) {
              // Timelapse interval: step through presets
              static const int p[] = {5,10,15,30,60,120,300,600};
              int n = 8, ci = 0;
              for (int i = 0; i < n; i++) { if (p[i] >= *val) { ci = i; break; } if (i == n-1) ci = n-1; }
              if (cw && ci < n-1) *val = p[ci+1];
              else if (!cw && ci > 0) *val = p[ci-1];
            } else if (sid == 10) {
              // Rec duration limit: step through presets
              static const int p[] = {0,30,60,120,300,600,900};
              int n = 7, ci = 0;
              for (int i = 0; i < n; i++) { if (p[i] >= *val) { ci = i; break; } if (i == n-1) ci = n-1; }
              if (cw && ci < n-1) *val = p[ci+1];
              else if (!cw && ci > 0) *val = p[ci-1];
            } else if (sid == 13) {
              // Self-timer: 0 (off), 3, 5, 10 seconds
              static const int sp[] = {0, 3, 5, 10};
              int sn = 4, sci = 0;
              for (int i = 0; i < sn; i++) { if (sp[i] >= *val) { sci = i; break; } if (i == sn-1) sci = sn-1; }
              if (cw && sci < sn-1) *val = sp[sci+1];
              else if (!cw && sci > 0) *val = sp[sci-1];
            } else if (sid == 14) {
              // Slideshow interval: 3, 5, 10 seconds
              static const int slp[] = {3, 5, 10};
              int sln = 3, slci = 0;
              for (int i = 0; i < sln; i++) { if (slp[i] >= *val) { slci = i; break; } if (i == sln-1) slci = sln-1; }
              if (cw && slci < sln-1) *val = slp[slci+1];
              else if (!cw && slci > 0) *val = slp[slci-1];
            } else {
              // Linear range settings
              if (cw) { if (*val < hi) (*val)++; }
              else { if (*val > lo) (*val)--; }
            }
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          } else if (ev.type == INPUT_ENC_CLICK) {
            // Confirm edit — save to NVS immediately
            settingsEditing = false;
            saveCameraSettings();
            if (sid == SET_ID_SCREEN_FLIP) applyScreenFlip();   // on confirm, not while turning
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          } else if (ev.type == INPUT_ENC_LONG) {
            // Cancel edit — revert to saved
            loadCameraSettings();
            settingsEditing = false;
            galleryNeedsRedraw = true;
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          }
        }
      }
      break;
    }

    default:
      break;
  }
}

// ================= TASK: INPUT HANDLER (Core 0, Priority 2) =================
//
// Queue-based input pipeline.
// All physical inputs are translated into InputEvent and pushed to inputEventQueue.
// Encoder ISRs push CW/CCW/CLICK/LONG directly; shutter button is polled here.
//
// State machine:
//   IDLE -> ENC_CLICK -> MENU_MAIN -> (Gallery | WiFi | Settings | Timelapse | Slideshow | back)
//   ENC_LONG = universal "go back one level"
//   SHUTTER short = photo (IDLE), stop recording, or emergency exit from any menu
//   SHUTTER long  = start recording (from IDLE or any menu — auto-exits first)
//
// Boot button disabled in Phase 10 — mirror toggle and WiFi entry handled via encoder menu.
// The physical shutter button or a finger held on the viewfinder (touch).
static inline bool shutterIsPressed() {
  return digitalRead(SHUTTER_BTN_PIN_2) == LOW || touchShutterDown.load();
}

static void taskInput(void *pvParameters) {
  bool lastShutter = HIGH;
  unsigned long shutterPressTime = 0;
  bool pressBeganRecording = false;  // press started while already recording (= a stop press)

  auto sendEvent = [](InputEventType t) {
    InputEvent e = { t };
    xQueueSend(inputEventQueue, &e, 0);
#if DEBUG_INPUT
    static const char* const names[] = {
      "BTN_SHORT", "BTN_LONG",
      "ENC_CW",   "ENC_CCW",  "ENC_CLICK",  "ENC_LONG",
      "TOUCH_TAP", "TOUCH_SWIPE", "TOUCH_CAL"
    };
    Serial.printf("[INPUT] %s\n", (t < 9) ? names[t] : "?");
#endif
  };

  while (true) {
    // The DS3231's SCL is the shutter pin: while rtc.cpp uses the I2C bus the pin
    // toggles, which would read as presses. Skip the shutter until it is released.
    if (rtcBusActive.load()) {
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    bool shutterNow = shutterIsPressed() ? LOW : HIGH;

    // ── SHUTTER press edge ──
    if (lastShutter == HIGH && shutterNow == LOW) {
      shutterPressTime = millis();
      pressBeganRecording = (appState == STATE_RECORDING);
    }

    // ── SHUTTER release edge ──
    if (lastShutter == LOW && shutterNow == HIGH) {
      unsigned long dur = millis() - shutterPressTime;

      if (appState == STATE_RECORDING) {
        // Any press stops recording (after the 2 s minimum), short or long. While
        // recording the touch is read only ~5x/s, so its release is seen ~0.6 s
        // late and a normal tap on STOP looked like a long press and was ignored.
        // Only a press that began during recording: releasing the hold that
        // started it must not stop it.
        if (pressBeganRecording && millis() - recordingStartTime > 2000) {
          xEventGroupSetBits(appEvents, EVT_STOP_RECORDING);
          sendEvent(INPUT_BTN_SHORT);
        }
      } else if (dur < 1000) {
        // Short press
        if (appState == STATE_IDLE) {
          // Take photo — respect self-timer if configured
          bool canSave = false;
          String errMsg = "";
          // Plain flag reads (no spiMutex): with a timeout, a busy bus (e.g. the
          // SD monitor retrying a mount, ~600 ms) silently dropped the photo.
          if (!globalSDState.isMounted) errMsg = "NO SD CARD!";
          else if (globalSDState.isFull)  errMsg = "SD FULL!";
          else canSave = true;
          if (canSave) {
            if (camSettings.selftimer_seconds > 0) {
              // Intercept: show countdown, then fire the photo at 0.
              // taskDisplay will call runSelfTimerCountdown() which sends EVT_TAKE_PHOTO.
              appState = STATE_SELFTIMER_COUNTDOWN;
              if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
            } else {
              xEventGroupSetBits(appEvents, EVT_TAKE_PHOTO);
              sendEvent(INPUT_BTN_SHORT);
            }
          } else {
            sdRequestCheck();
            showTFTMessage(errMsg.c_str(), TFT_RED, 2000);
          }
        } else if (appState == STATE_SELFTIMER_COUNTDOWN) {
          // Shutter press during countdown cancels it
          appState = STATE_IDLE;
        } else if (appState == STATE_TIMELAPSE) {
          // Safe exit: use intermediate state so runTimelapse() handles camera cleanup.
          // Don't call emergencyExitToIdle() — it would race with camera ops in runTimelapse.
          appState = STATE_MENU_MAIN;
        } else if (appState == STATE_SLIDESHOW) {
          // Slideshow: short press = emergency exit to IDLE (reinit camera, same as other menus).
          // runSlideshow() in taskDisplay detects the state change and exits its loop cleanly.
          emergencyExitToIdle();
        } else if (appState == STATE_MENU_MAIN || appState == STATE_SETTINGS ||
                   appState == STATE_GALLERY_TYPE || appState == STATE_GALLERY_PHOTOS ||
                   appState == STATE_GALLERY_VIDEOS || appState == STATE_DELETE_CONFIRM ||
                   appState == STATE_VIDEO_PLAYING ||
                   appState == STATE_GALLERY_PHOTO_VIEW || appState == STATE_GALLERY_VIDEO_VIEW) {
          // Emergency exit from any gallery/menu state -> IDLE
          emergencyExitToIdle();
        }
      }
      // Long press released: timelapse needs explicit cleanup; slideshow handled via isMenu below
      else if (appState == STATE_TIMELAPSE) {
        appState = STATE_MENU_MAIN;
      }
      // Other long presses handled by held detection below
    }

    // ── SHUTTER held long (>1s) -> start recording ──
    // Works from IDLE or any gallery state (exits gallery first, reinits camera)
    {
      AppState cs = appState;
      bool isMenu = (cs == STATE_MENU_MAIN || cs == STATE_SETTINGS ||
                     cs == STATE_GALLERY_TYPE || cs == STATE_GALLERY_PHOTOS ||
                     cs == STATE_GALLERY_VIDEOS || cs == STATE_DELETE_CONFIRM ||
                     cs == STATE_VIDEO_PLAYING || cs == STATE_SLIDESHOW ||
                     cs == STATE_GALLERY_PHOTO_VIEW || cs == STATE_GALLERY_VIDEO_VIEW);
      if (shutterNow == LOW && (cs == STATE_IDLE || isMenu) &&
          (millis() - shutterPressTime > 1000) && shutterPressTime != 0) {
        // Exit menu/gallery first if needed
        if (isMenu) {
          Serial.println("[MENU] Shutter long press -> exit menu, start recording");
          emergencyExitToIdle();
        }

        bool cardReady = false;
        String errorMsg = "";
        if (!globalSDState.isMounted) errorMsg = "NO SD CARD!";
        else if (globalSDState.isFull)  errorMsg = "SD FULL!";
        else if (aviRecoveryBusy)       errorMsg = "FIXING LAST VIDEO";
        else cardReady = true;
        if (cardReady) {
          sendEvent(INPUT_BTN_LONG);
          xEventGroupSetBits(appEvents, EVT_START_RECORDING);
          // wait for state change to avoid re-trigger
          while (appState == STATE_IDLE && shutterIsPressed()) {
            vTaskDelay(pdMS_TO_TICKS(50));
          }
          shutterPressTime = 0;  // re-arm
        } else {
          sdRequestCheck();
          showTFTMessage(errorMsg.c_str(), TFT_RED, 2000);
          shutterPressTime = 0;
        }
      }
    }

    // ── Process encoder events from ISR queue ──
    // Unified consumer: all encoder-based state transitions handled here.
    // Skipped during video playback, timelapse, and slideshow — those modes consume events directly.
    if (appState != STATE_VIDEO_PLAYING && appState != STATE_TIMELAPSE &&
        appState != STATE_SLIDESHOW && appState != STATE_SELFTIMER_COUNTDOWN) {
      InputEvent ev;
      while (xQueueReceive(inputEventQueue, &ev, 0) == pdTRUE) {
        if (ev.type == INPUT_TOUCH_CALIBRATE) {
          // Shortcut from the viewfinder: open Settings (stops the camera, static
          // screen) and run the "Touch Calib" row, as if navigated by hand.
          if (appState == STATE_IDLE) {
            InputEvent click = { INPUT_ENC_CLICK, 0, 0 };
            navTouch = true;                       // direct presses, not encoder focus
            handleNavEvent(click);                 // IDLE -> main menu
            menuMainSelection = 2;
            handleNavEvent(click);                 // menu -> Settings
            settingsIndex = settingRow(SET_ID_TOUCH_CAL);
            handleNavEvent(click);                 // Touch Calib row -> calibrate
            navTouch = false;
          }
          continue;
        }
        if (ev.type == INPUT_TOUCH_TAP || ev.type == INPUT_TOUCH_SWIPE) {
          // Touch: map the gesture onto the equivalent encoder events for this screen.
          // Any touch drops the encoder focus on a back button (some taps, like
          // the grid page buttons, act without going through handleNavEvent).
          navBackState = -1;
          InputEvent tev[3];
          int n = translateTouch(ev, tev, 3);
          navTouch = true;
          for (int k = 0; k < n; k++) handleNavEvent(tev[k]);
          navTouch = false;
          continue;
        }
        if (ev.type != INPUT_ENC_CW && ev.type != INPUT_ENC_CCW &&
            ev.type != INPUT_ENC_CLICK && ev.type != INPUT_ENC_LONG) continue;

        handleNavEvent(ev);
      }
    }

    lastShutter = shutterNow;

#if DEBUG_INPUT
    // Print ISR-generated encoder events (not routed through sendEvent).
    // Uses snapshot deltas so we don't miss rapid pulses.
    static uint32_t lastCw = 0, lastCcw = 0, lastClick = 0, lastLong = 0;
    uint32_t cw = dbgEncCw, ccw = dbgEncCcw, clk = dbgEncClick, lng = dbgEncLong;
    if (cw  != lastCw)  { Serial.printf("[ENC] CW  x%lu\n",  cw  - lastCw);  lastCw  = cw;  }
    if (ccw != lastCcw) { Serial.printf("[ENC] CCW x%lu\n",  ccw - lastCcw); lastCcw = ccw; }
    if (clk != lastClick) { Serial.printf("[ENC] CLICK\n");                  lastClick = clk; }
    if (lng != lastLong)  { Serial.printf("[ENC] LONG PRESS\n");              lastLong  = lng; }
#endif

    vTaskDelay(pdMS_TO_TICKS(20));  // 50 Hz polling
  }
}

// ================= ENCODER ISRs =================
// Placed in IRAM so they execute even during Flash cache misses (e.g. SD writes).
// Both ISRs push directly to inputEventQueue — the same queue taskInput uses —
// so all menu logic consumes from a single source.
static void IRAM_ATTR encoderISR() {
  // Read current 2-bit state: (CLK << 1) | DT
  uint8_t s = ((uint8_t)digitalRead(ENC_CLK) << 1) | (uint8_t)digitalRead(ENC_DT);

  // Lookup direction from state transition table
  int8_t dir = ENC_TABLE[(encPrevState << 2) | s];
  encPrevState = s;
  if (dir == 0) return;  // invalid transition (bounce) — discard silently

  encAccum += dir;

  // Emit event only at detent rest position (both pins HIGH = 0b11).
  // This absorbs all intermediate bounce and partial-rotation noise;
  // the accumulated direction tells us which way the knob actually moved.
  if (s == 0b11) {
    if (encAccum > 0) {
      InputEvent e = { INPUT_ENC_CW };
#if DEBUG_INPUT
      dbgEncCw = dbgEncCw + 1;
#endif
      BaseType_t woken = pdFALSE;
      xQueueSendFromISR(inputEventQueue, &e, &woken);
      if (woken) portYIELD_FROM_ISR();
    } else if (encAccum < 0) {
      InputEvent e = { INPUT_ENC_CCW };
#if DEBUG_INPUT
      dbgEncCcw = dbgEncCcw + 1;
#endif
      BaseType_t woken = pdFALSE;
      xQueueSendFromISR(inputEventQueue, &e, &woken);
      if (woken) portYIELD_FROM_ISR();
    }
    encAccum = 0;
  }
}

static void IRAM_ATTR encSwISR() {
  uint32_t now = millis();
  if (digitalRead(ENC_SW) == LOW) {
    // Falling edge — record press start time.
    encSwPressMs = now;
  } else {
    // Rising edge — reject contact bounce (< 30 ms press is physically impossible).
    uint32_t dur = now - encSwPressMs;
    if (dur < 30) return;
    InputEvent e;
    e.type = (dur > 500) ? INPUT_ENC_LONG : INPUT_ENC_CLICK;
#if DEBUG_INPUT
    if (e.type == INPUT_ENC_LONG) dbgEncLong  = dbgEncLong  + 1;
    else                          dbgEncClick = dbgEncClick + 1;
#endif
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(inputEventQueue, &e, &woken);
    if (woken) portYIELD_FROM_ISR();
  }
}

// ================= TASK: CAMERA CAPTURE (Core 1, Priority 6) =================
static void taskCapture(void *pvParameters) {
  int fail_count = 0;

  // Camera watchdog timer — persists across iterations (local static)
  // Tracks time since last reinit; reset to 0 whenever we leave IDLE.
  static unsigned long camWdgLastReset = 0;

  while (true) {
    // Skip capture when camera is deinited (WiFi mode, gallery/menu/slideshow states).
    // STATE_SELFTIMER_COUNTDOWN is NOT in this list — camera stays alive so taskCapture
    // can process EVT_TAKE_PHOTO at countdown end.
    {
      AppState cs = appState;
      if (cs == STATE_WIFI_MODE || cs == STATE_MENU_MAIN || cs == STATE_SETTINGS ||
          cs == STATE_GALLERY_TYPE || cs == STATE_GALLERY_PHOTOS ||
          cs == STATE_GALLERY_VIDEOS || cs == STATE_DELETE_CONFIRM ||
          cs == STATE_VIDEO_PLAYING || cs == STATE_TIMELAPSE ||
          cs == STATE_GALLERY_PHOTO_VIEW || cs == STATE_GALLERY_VIDEO_VIEW ||
          cs == STATE_SLIDESHOW) {
        camWdgLastReset = 0;  // not in IDLE — reset timer when we return
        vTaskDelay(pdMS_TO_TICKS(100));
        continue;
      }
    }

    // ── Camera watchdog: periodic re-anchor to prevent AEC/AGC drift ──
    // After long operation in low-light, the OV2640 gain algorithm can drift,
    // causing a greenish/overexposed viewfinder. Every 30 s in IDLE the sensor
    // settings and the AEC/AGC/AWB loops are re-applied over SCCB (a few ms).
    // This used to be a full camera re-init, which froze the preview ~0.4 s
    // every 30 s. If the drift comes back, restore initCamera() here.
    // Not applied during recording, photo capture, timelapse, or menu states.
    if (appState == STATE_IDLE) {
      unsigned long now = millis();
      if (camWdgLastReset == 0) {
        camWdgLastReset = now;                            // arm timer on first IDLE frame
      } else if (now - camWdgLastReset >= 30000UL) {
        camWdgLastReset = now;
        sensor_t *s = esp_camera_sensor_get();
        if (s) {
          applySettings(s);
          // Restart the auto loops from a clean state (off -> on)
          s->set_exposure_ctrl(s, 0); s->set_exposure_ctrl(s, 1);
          s->set_gain_ctrl(s, 0);     s->set_gain_ctrl(s, 1);
          s->set_whitebal(s, 0);      s->set_whitebal(s, 1);
          s->set_awb_gain(s, 1);
          s->set_aec2(s, 1);
          s->set_gainceiling(s, GAINCEILING_2X);          // as initCamera() for RGB565
        }
      }
    } else {
      camWdgLastReset = 0;  // recording/photo/stopping — re-arm after returning to IDLE
    }

    // FX changed from the viewfinder: apply between frames (SCCB, a few ms)
    if (appState == STATE_IDLE && vfApplyPending.exchange(false)) {
      applySettings(esp_camera_sensor_get());
    }

    // ---- Handle state transition events ----
    EventBits_t bits = xEventGroupGetBits(appEvents);

    // TAKE PHOTO
    if (bits & EVT_TAKE_PHOTO) {
      xEventGroupClearBits(appEvents, EVT_TAKE_PHOTO);
      savePhotoHighRes();
      continue;
    }

    // START RECORDING
    if ((bits & EVT_START_RECORDING) && appState == STATE_IDLE) {
      xEventGroupClearBits(appEvents, EVT_START_RECORDING | EVT_STOP_RECORDING | EVT_SD_STOP);

      initCamera(VIDEO_MODE, VIDEO_RESOLUTION, VIDEO_JPEG_QUALITY);

      bool started = false;
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        String path = "/vid_" + String(videoNumber) + ".avi";
        // Skip past any existing files (prevents overwrite on NVS counter reset)
        while (SD.exists(path.c_str())) {
          videoNumber++;
          path = "/vid_" + String(videoNumber) + ".avi";
        }
        Serial.printf("Video Start: %s\n", path.c_str());
        strncpy(recVideoPath, path.c_str(), sizeof(recVideoPath) - 1);
        recThumbLen = 0;
        videoFile = SD.open(path.c_str(), FILE_WRITE);
        if (videoFile) {
          videoNumber++;
          { Preferences p; p.begin("cnt", false); p.putInt("vid", videoNumber); p.end(); }
          aviMarkRecording(path.c_str());   // cleared by endAVI() once the file is complete
          startAVI(videoFile, 10, 480, 320);
          started = true;
        } else {
          Serial.println("Video file create failed");
        }
        xSemaphoreGive(spiMutex);
      }

      if (started) {
        recFreeAtStartKB = sdFreeKB.load();
        recStopReason = REC_STOP_NONE;
        initMicrophone();
        recPoolWriteIdx = 0;
        recordingStartTime = millis();
        appState = STATE_RECORDING;
        Serial.println("Recording started.");
      }

      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        tft.fillScreen(TFT_BLACK);
        xSemaphoreGive(spiMutex);
      }
      if (!started) {
        // Back to the preview mode: VIDEO_MODE delivers JPEG, which the
        // viewfinder would push as RGB565 garbage.
        initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);
        sdRequestCheck();
        showTFTMessage("SD WRITE ERROR", TFT_RED, 2000);
      }
      continue;
    }

    // STOP RECORDING
    if ((bits & (EVT_STOP_RECORDING | EVT_SD_STOP)) && appState == STATE_RECORDING) {
      bool wasSdStop = (bits & EVT_SD_STOP) != 0;
      xEventGroupClearBits(appEvents, EVT_STOP_RECORDING | EVT_SD_STOP);

      appState = STATE_STOPPING; // signals audio/recorder to stop, blocks taskDisplay

      // wait for recorder queue to drain (max 500ms)
      int drainTimeout = 50;
      while (uxQueueMessagesWaiting(recFrameQueue) > 0 && --drainTimeout > 0) {
        vTaskDelay(pdMS_TO_TICKS(10));
      }
      vTaskDelay(pdMS_TO_TICKS(50)); // let recorder finish last write

      deinitMicrophone();

      // close AVI file
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        if (videoFile) endAVI(videoFile, 10, 480, 320);
        xSemaphoreGive(spiMutex);
      }

      // show saved/error message
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        if (wasSdStop) {
          const int ox = vfOriginX(), oy = vfOriginY();
          tft.fillRect(ox, oy, UI_W, UI_H, TFT_BLACK);
          tft.setTextSize(2);
          tft.setTextColor(TFT_RED);
          tft.setCursor(ox + 20, oy + 90);
          tft.print("REC STOPPED");
          tft.setCursor(ox + 20, oy + 120);
          tft.print(recStopReason == REC_STOP_FULL ? "SD FULL!" : "SD WRITE ERROR");
        } else {
          const int ox = vfOriginX(), oy = vfOriginY();
          tft.fillRoundRect(ox + 60, oy + 85, 200, 50, 8, TFT_WHITE);
          tft.drawRoundRect(ox + 60, oy + 85, 200, 50, 8, TFT_BLACK);
          tft.setTextSize(2);
          tft.setTextColor(TFT_BLACK);
          tft.setCursor(ox + 68, oy + 102);
          tft.print("VIDEO SAVED #" + String(videoNumber - 1));
        }
        xSemaphoreGive(spiMutex);
      }
      Serial.println("Recording stopped.");

      // Gallery thumbnail from the saved copy of frame 12, while the banner is up
      const uint32_t bannerShown = millis();
      size_t thumbLen = recThumbLen.exchange(0);
      // A clip stopped because the card was almost full is complete; one stopped
      // by a write error may not be.
      if ((!wasSdStop || recStopReason == REC_STOP_FULL) && thumbLen > 0) {
        uint32_t fileSize = 0;
        if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
          File vf = SD.open(recVideoPath, FILE_READ);
          if (vf) { fileSize = vf.size(); vf.close(); }
          xSemaphoreGive(spiMutex);
        }
        if (fileSize > 0) thumbSaveFromJpeg(recVideoPath, recThumbJpg, thumbLen, fileSize, true);
        // Real bitrate for the remaining-video estimate (clips of 5 s or more)
        const uint32_t recMs = millis() - recordingStartTime;
        if (fileSize > 0 && recMs >= 5000) lastVideoBps = (uint32_t)((uint64_t)fileSize * 1000 / recMs);
      }

      // keep the notification visible ~1 s in total
      uint32_t shown = millis() - bannerShown;
      if (shown < 1000) vTaskDelay(pdMS_TO_TICKS(1000 - shown));

      initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);
      appState = STATE_IDLE;  // resume display after notification shown
      continue;
    }

    // ---- Normal frame capture ----
    const uint32_t tGet0 = micros();
    camera_fb_t *fb = esp_camera_fb_get();
    if (DEBUG_PERF && fb) { perfGetUs += micros() - tGet0; perfGetN++; }

    if (!fb) {
      fail_count++;
      Serial.printf("Cam Fail: %d\n", fail_count);
      if (fail_count > 10) {
        if (appState == STATE_RECORDING) {
          xEventGroupSetBits(appEvents, EVT_STOP_RECORDING);
          Serial.println("Cam error! Requesting recording stop.");
        } else {
          if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
            tft.fillScreen(TFT_RED);
            tft.setTextSize(2);
            tft.drawString("CAM RESET...", 20, 110);
            xSemaphoreGive(spiMutex);
          }
          delay(100);
          initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);
        }
        fail_count = 0;
      }
      vTaskDelay(10);
      continue;
    }
    fail_count = 0;

    // Copy frame for display (double buffer ping-pong)
    // Skip during gallery states — dispBuf is reused for JPEG file decode.
    // Skip if taskDisplay is currently rendering this slot, or taskFx working on it.
    // With a software effect the frame goes to taskFx first (it publishes it);
    // while taskFx is still busy the frame is dropped (the effect sets the pace).
    {
      AppState cs = appState;
      if (cs == STATE_IDLE || cs == STATE_RECORDING) {
        int ws = dispWriteSlot.load();
        const bool viaFx = cs == STATE_IDLE && taskFxHandle &&
                           FX_SOFTWARE[constrain(camSettings.special_effect, 0, FX_COUNT - 1)];
        if (ws != dispRendering.load() && ws != dispFxBusy.load() &&
            !(viaFx && dispFxBusy.load() >= 0) && fb->len <= DISP_BUF_SIZE && dispBuf[ws]) {
          const uint32_t tCpy0 = micros();
          memcpy(dispBuf[ws], fb->buf, fb->len);
          if (DEBUG_PERF) { perfCopyUs += micros() - tCpy0; perfCopyN++; }
          dispLen[ws] = fb->len;
          dispWriteSlot.store(1 - ws);
          if (viaFx) {
            dispFxBusy.store(ws);              // before the hand-off: never overwritten meanwhile
            xTaskNotify(taskFxHandle, (uint32_t)ws, eSetValueWithOverwrite);
          } else {
            dispReadSlot.store(ws);
            if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
          }
        }
      }
    }

    // Copy frame for recorder (if recording), paced to exactly TARGET_FPS.
    // The AVI header declares TARGET_FPS and every frame carries 1/TARGET_FPS s of
    // audio, so recording faster (the camera can now exceed it) would play back in
    // slow motion with silence padding, and slower would drop audio. A fixed
    // schedule (not "100 ms since the last one") keeps the average exact.
    static uint32_t nextRecFrameMs = 0;
    bool recThisFrame = false;
    if (appState == STATE_RECORDING && fb->format == PIXFORMAT_JPEG) {
      const uint32_t now = millis(), period = 1000 / TARGET_FPS;
      if (nextRecFrameMs == 0 || (int32_t)(now - nextRecFrameMs) > (int32_t)(2 * period)) {
        nextRecFrameMs = now;                    // start, or fell far behind: resync
      }
      if ((int32_t)(now - nextRecFrameMs) >= 0) {
        recThisFrame = true;
        nextRecFrameMs += period;
      }
    } else {
      nextRecFrameMs = 0;
    }
    if (recThisFrame) {
      if (xSemaphoreTake(recPoolFree, 0) == pdTRUE) {
        int idx = recPoolWriteIdx;
        recPoolWriteIdx = (recPoolWriteIdx + 1) % REC_POOL_SIZE;
        if (recPool[idx] && fb->len <= REC_BUF_SIZE) {
          memcpy(recPool[idx], fb->buf, fb->len);
          RecFrame rf = { idx, (size_t)fb->len };
          xQueueSend(recFrameQueue, &rf, 0);
        } else {
          xSemaphoreGive(recPoolFree); // return slot if copy failed
        }
      }
    }

    // Return camera buffer immediately — this is the key to preventing FB-OVF
    esp_camera_fb_return(fb);

    // Auto-stop recording if duration limit is configured and exceeded
    if (appState == STATE_RECORDING && camSettings.rec_max_seconds > 0) {
      unsigned long elapsedSec = (millis() - recordingStartTime) / 1000;
      if (elapsedSec >= (unsigned long)camSettings.rec_max_seconds) {
        Serial.printf("[REC] Duration limit reached (%ds), auto-stopping.\n", camSettings.rec_max_seconds);
        xEventGroupSetBits(appEvents, EVT_STOP_RECORDING);
      }
    }

    // Auto-stop before the AVI index tables fill up (MAX_AVI_FRAMES frames, ~15 min
    // at TARGET_FPS): past that point frames are not indexed and players cannot
    // seek. A small margin covers the frames still queued for the recorder.
    if (appState == STATE_RECORDING &&
        (avi_total_frames >= MAX_AVI_FRAMES - REC_POOL_SIZE - 2 ||
         avi_total_chunks >= MAX_AVI_CHUNKS - 2 * (REC_POOL_SIZE + 2))) {
      static uint32_t lastLimitLog = 0;
      if (millis() - lastLimitLog > 1000) {
        lastLimitLog = millis();
        Serial.printf("[REC] AVI index full (%d frames), auto-stopping.\n", avi_total_frames);
      }
      xEventGroupSetBits(appEvents, EVT_STOP_RECORDING);
    }

    vTaskDelay(1);
  }
}

// ================= TASK: SOFTWARE EFFECT (Core 0, Priority 3) =================
// Applies the viewfinder's software effect to the frame taskCapture handed over
// (slot in the notification value), then publishes it to taskDisplay. On core 0
// it overlaps with the SPI push on core 1 instead of adding to it; before, the
// effect ran inside taskDisplay, with the SPI bus held.
static void taskFx(void *pvParameters) {
  while (true) {
    uint32_t slot = 0;
    xTaskNotifyWait(0, 0xFFFFFFFF, &slot, portMAX_DELAY);
    if (slot > 1 || !dispBuf[slot]) { dispFxBusy = -1; continue; }
    const uint8_t swfx = FX_SOFTWARE[constrain(camSettings.special_effect, 0, FX_COUNT - 1)];
    if (swfx && appState == STATE_IDLE) {
      const uint32_t tFx0 = micros();
      swEffectApply((uint16_t *)dispBuf[slot], UI_W, UI_H, 0, UI_H, swfx);
      if (DEBUG_PERF) { perfFxUs += micros() - tFx0; perfFxN++; }
    }
    dispReadSlot.store((int)slot);
    dispFxBusy.store(-1);
    if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
  }
}

// ================= TASK: TFT DISPLAY (Core 1, Priority 3) =================
static void taskDisplay(void *pvParameters) {
  uint32_t last_fps_time = 0;
  uint32_t frame_count = 0;
  float fps = 0;

  while (true) {
    // wait for a new frame notification (200ms timeout for FPS update even if no frames)
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200));

    // Coming back to the camera from another screen: whoever left that screen
    // cleared the panel, so the button column has to be redrawn.
    AppState curState = appState;
    static AppState lastLoopState = STATE_IDLE;
    if (isCameraState(curState) && !isCameraState(lastLoopState)) vfPanelDirty = true;
    lastLoopState = curState;

    // Don't render during photo/stopping/wifi — let notifications stay on screen
    if (appState == STATE_PHOTO || appState == STATE_STOPPING || appState == STATE_WIFI_MODE) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    // Menu and gallery states — render on demand, skip camera preview
    if (appState == STATE_MENU_MAIN || appState == STATE_SETTINGS ||
        appState == STATE_GALLERY_TYPE || appState == STATE_GALLERY_PHOTOS ||
        appState == STATE_GALLERY_VIDEOS || appState == STATE_DELETE_CONFIRM ||
        appState == STATE_GALLERY_PHOTO_VIEW || appState == STATE_GALLERY_VIDEO_VIEW) {
      if (galleryNeedsRedraw) {
        galleryNeedsRedraw = false;
        switch (appState) {
          case STATE_MENU_MAIN:           drawMenuMain(); break;
          case STATE_SETTINGS:            drawSettingsMenu(); break;
          case STATE_GALLERY_TYPE:        drawGalleryTypeMenu(); break;
          case STATE_GALLERY_PHOTOS:      drawPhotoGrid(); break;
          case STATE_GALLERY_VIDEOS:      drawVideoGrid(); break;
          case STATE_GALLERY_PHOTO_VIEW:  drawGalleryPhotoView(); break;
          case STATE_GALLERY_VIDEO_VIEW:  drawGalleryVideoView(); break;
          case STATE_DELETE_CONFIRM:      drawDeleteConfirm(); break;
          default: break;
        }
      }
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    // Video playback — blocking render loop until stopped
    if (appState == STATE_VIDEO_PLAYING) {
      playVideoOnTFT();
      continue;
    }

    // Timelapse — blocking capture loop until stopped
    if (appState == STATE_TIMELAPSE) {
      runTimelapse();
      continue;
    }

    // Self-timer countdown — blocking digit display until 0 or cancelled
    if (appState == STATE_SELFTIMER_COUNTDOWN) {
      runSelfTimerCountdown();
      continue;
    }

    // Slideshow — blocking photo cycling until stopped
    if (appState == STATE_SLIDESHOW) {
      runSlideshow();
      continue;
    }

    int rs = dispReadSlot.load();
    if (rs < 0 || !dispBuf[rs]) {
      vTaskDelay(10);
      continue;
    }

    dispRendering.store(rs);  // mark slot as being rendered

    const uint32_t tLock0 = micros();
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      if (DEBUG_PERF) { perfLockUs += micros() - tLock0; perfLockN++; }
      tft.startWrite();
      const bool rec  = (appState == STATE_RECORDING);
      const int ox = vfOriginX(), oy = vfOriginY();

      // Full-screen layout: (re)draw the button column when it is new or the
      // recording state flips (shutter <-> stop, MENU dimmed while recording).
      if (vfPanelDirty.exchange(false) || rec != vfPanelRec) {
        // Entering or leaving recording: clear the whole left side (the recording
        // preview is smaller, and its elapsed-time band sits below the preview)
        if (rec != vfPanelRec) tft.fillRect(0, 0, VF_PANEL_X, SCREEN_H, TFT_BLACK);
        vfPanelRec = rec;
        drawVfSidePanel(rec);
        drawVfStatus(fps, rec);
        vfBarDirty = !rec;
      }
      if (!rec && vfBarDirty.exchange(false)) drawVfBottomBar();

      if (rec) {
        // Recording frames are 480x320 JPEGs. 1/2 scale (240x160) uses the
        // decoder's native downscaling, so it stays cheap; anything between 1/2
        // and 1 needs a full decode and more SPI time, which the SD writer needs.
        // Only every REC_PREVIEW_EVERY-th frame is drawn: decoding and pushing the
        // preview holds the shared SPI bus the SD writer needs (experiment to see
        // whether the recording frame rate goes up). FPS still counts every frame.
        static uint32_t recPreviewCount = 0;
        if ((recPreviewCount++ % REC_PREVIEW_EVERY) == 0) {
          tft.drawJpg(dispBuf[rs], dispLen[rs], ox + (UI_W - 240) / 2, oy + (UI_H - 160) / 2, 240, 160, 0, 0, 0.5f);
        }

        // REC dot + elapsed time in the button column; 4 Hz is enough for the
        // blink and the seconds, and keeps SPI time for the preview.
        static uint32_t lastRecStatus = 0;
        uint32_t m = millis();
        if (m - lastRecStatus >= 250) { lastRecStatus = m; drawVfStatus(fps, true); }
      }
      else {
        // idle: the whole 320x240 frame in one transfer
        // (software effect: already applied by taskFx)
        if (vfGridOn) {
          // Rule-of-thirds lines drawn into the frame itself (no flicker, ~free).
          // White is 0xFFFF in either byte order.
          uint16_t *px = (uint16_t *)dispBuf[rs];
          for (int y = 0; y < UI_H; y++) {
            px[y * UI_W + UI_W / 3] = 0xFFFF;
            px[y * UI_W + 2 * UI_W / 3] = 0xFFFF;
          }
          for (int x = 0; x < UI_W; x++) {
            px[(UI_H / 3) * UI_W + x] = 0xFFFF;
            px[(2 * UI_H / 3) * UI_W + x] = 0xFFFF;
          }
        }
        if (dateStampOn) {
          // Same stamp the photo gets ("-- -- '--" while the clock is not set,
          // and then the photo gets none). Drawn into the frame: no flicker.
          char stamp[16];
          dateStampText(stamp, sizeof(stamp));
          dateStampDraw((uint16_t *)dispBuf[rs], UI_W, UI_H, stamp);
        }
        const uint32_t tPush0 = micros();
        tft.pushImage(ox, oy, UI_W, UI_H, (uint16_t *)dispBuf[rs]);
        if (DEBUG_PERF) { perfPushUs += micros() - tPush0; perfPushN++; }
      }

      tft.endWrite();
      xSemaphoreGive(spiMutex);
    }

    dispRendering.store(-1);  // slot is free now

    // FPS calculation
    frame_count++;
    uint32_t now = millis();
    if (now - last_fps_time >= 1000) {
      fps = frame_count * 1000.0 / (now - last_fps_time);
      drawStatusBar(fps);
      if (DEBUG_PERF && appState == STATE_IDLE) {
        auto avg = [](uint32_t us, uint32_t n) { return n ? us / 1000.0f / n : 0.0f; };
        Serial.printf("[PERF] fps %.1f | fb_get %.1f ms (x%lu) | copy %.1f ms | lock wait %.1f ms | push %.1f ms (x%lu) | fx %s %.1f ms\n",
                      fps, avg(perfGetUs, perfGetN), (unsigned long)perfGetN, avg(perfCopyUs, perfCopyN),
                      avg(perfLockUs, perfLockN), avg(perfPushUs, perfPushN), (unsigned long)perfPushN,
                      FX_NAMES[constrain(camSettings.special_effect, 0, FX_COUNT - 1)], avg(perfFxUs, perfFxN));
        perfGetUs = perfGetN = perfCopyUs = perfCopyN = perfLockUs = perfLockN = perfPushUs = perfPushN = 0;
        perfFxUs = perfFxN = 0;
      }
      frame_count = 0;
      last_fps_time = now;
    }
  }
}

// Refreshes the status block of the camera button column (FPS, SD).
// Called from taskDisplay whenever the 1-second FPS window elapses; while
// recording the block is refreshed from the render path instead.
static void drawStatusBar(float fps) {
  if (appState == STATE_RECORDING || !isCameraState(appState)) return;
  if (!xSemaphoreTake(spiMutex, pdMS_TO_TICKS(10))) return;
  drawVfStatus(fps, false);
  xSemaphoreGive(spiMutex);
}

// ================= TASK: AVI RECORDER (Core 0, Priority 4) =================
static void taskRecorder(void *pvParameters) {
  while (true) {
    if (appState != STATE_RECORDING && appState != STATE_STOPPING) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    RecFrame rf;
    if (xQueueReceive(recFrameQueue, &rf, pdMS_TO_TICKS(100)) == pdTRUE) {
      // Drain all the audio captured since the previous frame (variable size, no
      // zero padding: padding to a fixed 1/TARGET_FPS s per frame produced audible
      // pops). The AVI audio stream is timed by its sample count and endAVI()
      // derives the video rate from it, so the two stay in sync. Whatever does not
      // fit in the buffer stays in the DMA ring for the next frame.
      size_t audio_bytes_read = 0;
      if (i2s_rx_handle && audioRecBuf) {
        while (audio_bytes_read < AUDIO_REC_BUF_SIZE) {
          size_t n = 0;
          i2s_channel_read(i2s_rx_handle, (uint8_t*)audioRecBuf + audio_bytes_read,
                           AUDIO_REC_BUF_SIZE - audio_bytes_read, &n, 0);
          if (n == 0) break;
          audio_bytes_read += n;
        }
        audio_bytes_read &= ~(size_t)1;  // whole 16-bit samples
      }

      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        if (videoFile) {
          // Frame 12 is the gallery thumbnail frame: keep a copy for when we stop
          if (avi_total_frames == 12 && recThumbJpg && rf.len <= REC_BUF_SIZE) {
            memcpy(recThumbJpg, recPool[rf.idx], rf.len);
            recThumbLen = rf.len;
          }
          bool ok = writeAVIFrameFromBuf(videoFile, recPool[rf.idx], rf.len);
          if (ok && audio_bytes_read > 0) {
            writeAVIAudioChunk(videoFile, (uint8_t*)audioRecBuf, audio_bytes_read);
          }
          // Commit the file size to the directory about once a second: without it
          // a power loss leaves a 0-byte file and recoverInterruptedVideo() has
          // nothing to work with.
          if (ok && avi_total_frames % AVI_FLUSH_FRAMES == 0) {
            videoFile.flush();
            // Stop while SD_RESERVE_BYTES are still free: endAVI() needs room for
            // INFO + idx1, or the clip is left unplayable.
            if (appState == STATE_RECORDING && recFreeAtStartKB > 0 &&
                (uint64_t)videoFile.position() + SD_RESERVE_BYTES >= (uint64_t)recFreeAtStartKB * 1024) {
              Serial.println("[REC] Card almost full, stopping recording.");
              recStopReason = REC_STOP_FULL;
              globalSDState.isFull = true;
              xEventGroupSetBits(appEvents, EVT_SD_STOP);
            }
          }
          if (!ok) {
            recStopReason = REC_STOP_WRITE_ERROR;
            Serial.println("Write error! Requesting recording stop (SD lost).");
            xSemaphoreGive(spiMutex);
            xSemaphoreGive(recPoolFree);
            xEventGroupSetBits(appEvents, EVT_SD_STOP);
            while (appState == STATE_RECORDING) {
              vTaskDelay(pdMS_TO_TICKS(10));
            }
            continue;
          }
        }
        xSemaphoreGive(spiMutex);
      }
      xSemaphoreGive(recPoolFree);
    }
  }
}

// ================= PHOTO CAPTURE =================
static void savePhotoHighRes() {
  appState = STATE_PHOTO;

  // Show "HOLD ON..." — taskDisplay skips rendering during STATE_PHOTO
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    const int ox = vfOriginX(), oy = vfOriginY();
    tft.fillRoundRect(ox + 60, oy + 85, 200, 50, 8, TFT_BLUE);
    tft.drawRoundRect(ox + 60, oy + 85, 200, 50, 8, TFT_WHITE);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE);
    tft.setCursor(ox + 95, oy + 102);
    tft.print("HOLD ON...");
    xSemaphoreGive(spiMutex);
  }

  Serial.println("--- HD Mode Start ---");

  char thumbPath[GALLERY_NAME_LEN] = "";   // saved photo, for its gallery thumbnail
  uint32_t thumbFileSize = 0;
  size_t thumbJpgLen = 0;
  const uint32_t tPhotoStart = millis();   // for the timing log below
  initCamera(PHOTO_MODE, PHOTO_RESOLUTION, camSettings.jpeg_quality);  // Settings > Photo Quality

  // warm up
  camera_fb_t *fb = NULL;
  // fb_get blocks until the next frame, so no extra sleep: the 15 frames are
  // the exposure warm-up, a delay between them only added ~300 ms.
  for (int i = 0; i < 15; i++) {
    fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
  }

  fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Cam error!");
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      tft.setTextSize(2);
      tft.setCursor(95, 102);
      tft.print("CAM ERROR");
      xSemaphoreGive(spiMutex);
    }
  }
  else {
    bool saved = false;
    bool writeErr = false;
    bool sdLost = false;

    // Software effect (Vignette, Grain, Pixel...) and/or date stamp: the sensor
    // JPEG is decoded, processed and encoded again before saving (~3-5 s more).
    // Falls back to the plain photo.
    const uint8_t *jpg = fb->buf;
    size_t jpgLen = fb->len;
    const int fxIdx = constrain(camSettings.special_effect, 0, FX_COUNT - 1);
    const uint8_t swfx = FX_SOFTWARE[fxIdx];
    char stampBuf[16];
    // No stamp without a real date: a 1970 or build date would look like a real one
    const char *stamp = (dateStampOn && dateStampText(stampBuf, sizeof(stampBuf))) ? stampBuf : nullptr;
    Serial.printf("[FX] Photo effect: %s (%d)%s%s%s\n", FX_NAMES[fxIdx], fxIdx, swfx ? ", software" : "",
                  stamp ? ", date stamp " : (dateStampOn ? ", no date stamp (clock not set)" : ""),
                  stamp ? stamp : "");
    if (swfx || stamp) {
      const uint8_t *fxJpg = nullptr;
      size_t fxLen = 0;
      if (swEffectPhoto(fb->buf, fb->len, swfx, camSettings.jpeg_quality, stamp, &fxJpg, &fxLen)) {
        jpg = fxJpg;
        jpgLen = fxLen;
      }
    }

    // SD write — separate mutex take to avoid nesting
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      if (SD.totalBytes() > 0) {
        String path = "/hd_pic_" + String(pictureNumber) + ".jpg";
        // Skip past any existing files (prevents overwrite on NVS counter reset)
        while (SD.exists(path.c_str())) {
          pictureNumber++;
          path = "/hd_pic_" + String(pictureNumber) + ".jpg";
        }
        Serial.printf("Saving (%u bytes, quality %d): %s\n", (unsigned)jpgLen, camSettings.jpeg_quality, path.c_str());
        const uint32_t tWriteStart = millis();

        File file = SD.open(path.c_str(), FILE_WRITE);
        if (file) {
          // Write SOI (first 2 bytes) + EXIF block + rest of JPEG
          const uint8_t *exifData = nullptr;
          size_t exifLen = getExifBlock(&exifData);
          bool writeOk = true;
          // SOI marker (0xFFD8)
          if (file.write(jpg, 2) != 2) writeOk = false;
          // EXIF APP1 segment
          if (writeOk && exifLen > 0 && exifData) {
            if (file.write(exifData, exifLen) != exifLen) writeOk = false;
          }
          // Rest of JPEG (skip SOI)
          size_t remaining = jpgLen - 2;
          if (writeOk && file.write(jpg + 2, remaining) != remaining) writeOk = false;
          file.close();
          if (writeOk) {
            // Capture = camera re-init + exposure warm-up + grab; write = SD only
            Serial.printf("SUCCESS! capture %lu ms, SD write %lu ms\n",
                          (unsigned long)(tWriteStart - tPhotoStart), (unsigned long)(millis() - tWriteStart));
            pictureNumber++;
            { Preferences p; p.begin("cnt", false); p.putInt("pic", pictureNumber); p.end(); }
            saved = true;
            // Remaining-photos estimate: real size at this quality, and the space
            // used now (taskSDMonitor corrects it within 2 s)
            // Plain photos only: one with a software effect is several times
            // bigger and made the count drop ~5x after a single shot
            if (!swfx) {
              lastPhotoBytes = jpgLen + exifLen;
              lastPhotoQuality = camSettings.jpeg_quality;
            }
            {
              const uint32_t cl = max<uint32_t>(sdClusterBytes.load(), 512);
              const uint32_t usedKB = ((jpgLen + exifLen + cl - 1) / cl * cl) / 1024;
              uint32_t f = sdFreeKB.load();
              sdFreeKB = f > usedKB ? f - usedKB : 0;
            }
            // Keep a copy of the JPEG to build the gallery thumbnail after the
            // camera is back in viewfinder mode (dispBuf[0] is idle in STATE_PHOTO)
            if (jpgLen <= DISP_BUF_SIZE && dispBuf[0]) {   // bigger: built on first view
              memcpy(dispBuf[0], jpg, jpgLen);
              thumbJpgLen = jpgLen;
              thumbFileSize = jpgLen + exifLen;
              strncpy(thumbPath, path.c_str(), sizeof(thumbPath) - 1);
            }
          } else {
            Serial.printf("[ERR] Photo write incomplete (EXIF inject)\n");
            writeErr = true;
          }
        }
        else {
          Serial.println("File Open Error");
          writeErr = true;
        }
      }
      else {
        Serial.println("SD Lost during capture");
        sdLost = true;
      }
      xSemaphoreGive(spiMutex);
    }

    esp_camera_fb_return(fb);

    // Show result on TFT — separate mutex take
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      const int ox = vfOriginX(), oy = vfOriginY();
      if (saved) {
        tft.fillRoundRect(ox + 60, oy + 85, 200, 50, 8, TFT_WHITE);
        tft.drawRoundRect(ox + 60, oy + 85, 200, 50, 8, TFT_BLACK);
        tft.setTextSize(2);
        tft.setTextColor(TFT_BLACK);
        tft.setCursor(ox + 75, oy + 102);
        tft.print("PIC SAVED #" + String(pictureNumber - 1));
      } else if (writeErr) {
        tft.setTextSize(2);
        tft.setCursor(ox + 10, oy + 10);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.print("WRITE ERROR");
      } else if (sdLost) {
        tft.setTextSize(2);
        tft.setCursor(ox + 10, oy + 10);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.print("SD CONNECTION LOST");
      }
      xSemaphoreGive(spiMutex);
    }
  }

  Serial.println("--- Returning to Idle Mode ---");

  // Re-init the viewfinder camera while the result banner is on screen (STATE_PHOTO
  // keeps taskDisplay from drawing over it), and keep the banner up for at least
  // PHOTO_BANNER_MS in total. Before, a fixed 1 s wait came first and the re-init
  // after it, so the viewfinder came back ~0.5 s later than needed.
  const uint32_t bannerShown = millis();
  initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);
  // Gallery thumbnail, also while the banner is up (~0.3 s decode + save)
  if (thumbJpgLen > 0) thumbSaveFromJpeg(thumbPath, dispBuf[0], thumbJpgLen, thumbFileSize);
  const uint32_t PHOTO_BANNER_MS = 800;
  uint32_t elapsed = millis() - bannerShown;
  if (elapsed < PHOTO_BANNER_MS) vTaskDelay(pdMS_TO_TICKS(PHOTO_BANNER_MS - elapsed));
  appState = STATE_IDLE;
}

// ================= CAMERA INIT =================
void initCamera(pixformat_t format, framesize_t size, int jpeg_quality) {
  esp_camera_deinit();

  config.pixel_format = format;
  config.frame_size = size;
  config.jpeg_quality = jpeg_quality;
  config.fb_count = (format == PIXFORMAT_RGB565) ? 3 : 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;

  if (esp_camera_init(&config) != ESP_OK) {
    Serial.println("Cam init error");
    return;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    // Image effects are for photos (and the preview that frames them), not video
    const bool isVideo = (format == VIDEO_MODE && size == VIDEO_RESOLUTION);
    applySettings(s, !isVideo);

    // These are always-on control flags, not user-tuneable.
    s->set_whitebal(s, 1);
    s->set_awb_gain(s, 1);
    s->set_exposure_ctrl(s, 1);
    s->set_aec2(s, 1);

    if (format == PIXFORMAT_JPEG)
      s->set_gainceiling(s, GAINCEILING_16X);
    else
      s->set_gainceiling(s, GAINCEILING_2X);  // IDLE/RGB565: conservative gain reduces green-drift risk
  }
  delay(100);
}

// ================= MICROPHONE =================
void initMicrophone() {
  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  // DMA geometry: the recorder drains whatever is available once per video frame.
  //   dma_frame_num=160 -> 160 x 2 bytes = 320 bytes per DMA slot (fills in 10 ms)
  //   dma_desc_num=32   -> 32 x 320 = 10240 bytes = 320 ms capacity, so an SD write
  //   stall of a few frames does not overflow the ring (lost audio = clicks).
  chan_cfg.dma_desc_num  = 32;
  chan_cfg.dma_frame_num = 160;
  chan_cfg.auto_clear    = true;

  esp_err_t err = i2s_new_channel(&chan_cfg, NULL, &i2s_rx_handle);
  if (err != ESP_OK) {
    Serial.printf("I2S channel error: %d\n", err);
    return;
  }

  i2s_pdm_rx_config_t pdm_rx_cfg = {
    .clk_cfg = I2S_PDM_RX_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE),
    .slot_cfg = I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
    .gpio_cfg = {
      .clk = (gpio_num_t)I2S_MIC_CLK_PIN,
      .din = (gpio_num_t)I2S_MIC_DATA_PIN,
      .invert_flags = { .clk_inv = false },
    },
  };

  err = i2s_channel_init_pdm_rx_mode(i2s_rx_handle, &pdm_rx_cfg);
  if (err != ESP_OK) {
    Serial.printf("I2S PDM init error: %d\n", err);
    i2s_del_channel(i2s_rx_handle);
    i2s_rx_handle = NULL;
    return;
  }

  i2s_channel_enable(i2s_rx_handle);
  Serial.println("Microphone ready.");
}

void deinitMicrophone() {
  if (i2s_rx_handle) {
    i2s_channel_disable(i2s_rx_handle);
    i2s_del_channel(i2s_rx_handle);
    i2s_rx_handle = NULL;
  }
}

// ================= TIMELAPSE MODE =================
// Runs in taskDisplay context (Core 1). Camera is reinited for HD JPEG.
// taskCapture is idle (STATE_TIMELAPSE is in its skip list).
// Encoder events consumed directly from inputEventQueue (like video playback).
// Exit via: ENC_LONG, shutter button (appState changed externally by taskInput),
// or SD card removal.
// ---- Timelapse screen (480x320). Caller holds spiMutex for both. ----
// focus: encoder focus, 0 = Pause, 1 = Stop, 2 = header back (also stops).
static void drawTimelapseButtons(bool paused, int focus) {
  uiDrawBackButton(focus == 2);
  uiDrawTile(TL_PAUSE_BTN, paused ? "Resume" : "Pause", "", TFT_YELLOW, focus == 0);
  uiDrawTile(TL_STOP_BTN, "Stop", "", TFT_RED, focus == 1);
}

// Status, big countdown (remaining < 0 = none), counters and last save result.
static void drawTimelapseStatus(const char *status, uint16_t statusColor, int remaining,
                                int photos, int interval, unsigned long elapsedSec,
                                const char *lastMsg, uint16_t lastMsgColor) {
  tft.fillRect(0, UI_HEADER_H, SCREEN_W, TL_PAUSE_BTN.y - UI_HEADER_H - 2, TFT_BLACK);
  tft.setTextDatum(middle_center);
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextColor(statusColor);
  tft.drawString(status, SCREEN_W / 2, 80);
  if (remaining >= 0) {
    char c[8];
    snprintf(c, sizeof(c), "%d", remaining);
    tft.setFont(&fonts::Font7);              // 7-segment digits
    tft.setTextColor(TFT_GREEN);
    tft.drawString(c, SCREEN_W / 2, 136);
  }
  char info[48];
  snprintf(info, sizeof(info), "Photos: %d     Interval: %ds     %02lu:%02lu",
           photos, interval, elapsedSec / 60, elapsedSec % 60);
  uiFont(&fonts::FreeSans12pt7b);
  tft.setTextColor(TFT_WHITE);
  tft.drawString(info, SCREEN_W / 2, 196);
  if (lastMsg && lastMsg[0]) {
    uiFont(&fonts::FreeSans9pt7b);
    tft.setTextColor(lastMsgColor);
    tft.drawString(lastMsg, SCREEN_W / 2, 226);
  }
  uiResetFont();
}

static void runTimelapse() {
  int interval = camSettings.timelapse_interval;
  if (interval < 1) interval = 10;

  Serial.printf("[TL] Starting timelapse, interval=%ds\n", interval);

  // Camera was deinited during menu navigation — reinit for HD photo capture
  initCamera(PHOTO_MODE, PHOTO_RESOLUTION, camSettings.jpeg_quality);

  // Warm up sensor (auto-exposure settle)
  for (int i = 0; i < 10; i++) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
    vTaskDelay(pdMS_TO_TICKS(50));
  }

  int captureCount = 0;
  bool paused = false;
  bool tlStopped = false;
  unsigned long startTime = millis();
  unsigned long lastCaptureTime = 0;  // 0 = capture immediately on first iteration
  unsigned long lastDisplayUpdate = 0;

  // Static chrome: header + Pause / Stop buttons (redrawn when pause toggles)
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    uiDrawHeader("TIMELAPSE", TFT_CYAN, true);
    drawTimelapseButtons(false, 0);
    xSemaphoreGive(spiMutex);
  }
  char lastMsg[32] = "";
  uint16_t lastMsgColor = TFT_GREEN;

  int tlFocus = 0;   // encoder focus: 0 Pause, 1 Stop, 2 back (a click = the old click)
  while (appState == STATE_TIMELAPSE && !tlStopped) {
    // ── Input: Pause = pause-resume; long press, Stop or back = stop.
    // Encoder: turn moves the focus over Pause / Stop / <, click presses it. ──
    InputEvent ev;
    while (xQueueReceive(inputEventQueue, &ev, 0) == pdTRUE) {
      bool tap = (ev.type == INPUT_TOUCH_TAP);
      if (ev.type == INPUT_ENC_CW || ev.type == INPUT_ENC_CCW) {
        tlFocus = (tlFocus + (ev.type == INPUT_ENC_CW ? 1 : 2)) % 3;
        if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
          drawTimelapseButtons(paused, tlFocus);
          xSemaphoreGive(spiMutex);
        }
      } else if (ev.type == INPUT_ENC_LONG || (ev.type == INPUT_ENC_CLICK && tlFocus != 0) ||
          (tap && (TL_STOP_BTN.contains(ev.x, ev.y) || UI_BACK_HIT.contains(ev.x, ev.y)))) {
        tlStopped = true;
      } else if (ev.type == INPUT_ENC_CLICK || (tap && TL_PAUSE_BTN.contains(ev.x, ev.y))) {
        paused = !paused;
        if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
          drawTimelapseButtons(paused, tlFocus);
          if (paused) drawTimelapseStatus("PAUSED", TFT_YELLOW, -1, captureCount, interval,
                                          (millis() - startTime) / 1000, lastMsg, lastMsgColor);
          xSemaphoreGive(spiMutex);
        }
        lastDisplayUpdate = 0; // force redraw on resume
      }
    }
    if (tlStopped) break;

    // ── Paused: just wait ──
    if (paused) {
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }

    unsigned long now = millis();
    unsigned long sinceCapture = (lastCaptureTime == 0) ? (unsigned long)interval * 1000 : (now - lastCaptureTime);
    int remaining = interval - (int)(sinceCapture / 1000);
    if (remaining < 0) remaining = 0;

    // ── Time to capture? ──
    if (sinceCapture >= (unsigned long)interval * 1000) {
      // Stop at the reserve, like single photos: past it the saves fail and the
      // timelapse used to loop on "Save failed!" forever.
      if (!globalSDState.isMounted || globalSDState.isFull) {
        Serial.println("[TL] SD full or missing, stopping.");
        showTFTMessage(globalSDState.isMounted ? "SD FULL!" : "NO SD CARD!", TFT_RED, 2000);
        break;
      }
      // Show capturing indicator
      if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
        drawTimelapseStatus("CAPTURING...", TFT_GREEN, 0, captureCount, interval,
                            (millis() - startTime) / 1000, lastMsg, lastMsgColor);
        xSemaphoreGive(spiMutex);
      }

      camera_fb_t *fb = esp_camera_fb_get();
      if (fb) {
        bool saved = false;
        char tlThumbPath[GALLERY_NAME_LEN] = "";
        uint32_t tlThumbSize = 0;
        if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
          if (globalSDState.isMounted) {
            String path = "/hd_pic_" + String(pictureNumber) + ".jpg";
            while (SD.exists(path.c_str())) {
              pictureNumber++;
              path = "/hd_pic_" + String(pictureNumber) + ".jpg";
            }
            File file = SD.open(path.c_str(), FILE_WRITE);
            if (file) {
              // Write SOI + EXIF + rest of JPEG (same pattern as savePhotoHighRes)
              const uint8_t *exifData = nullptr;
              size_t exifLen = getExifBlock(&exifData);
              bool writeOk = true;
              if (file.write(fb->buf, 2) != 2) writeOk = false;
              if (writeOk && exifLen > 0 && exifData) {
                if (file.write(exifData, exifLen) != exifLen) writeOk = false;
              }
              size_t remaining = fb->len - 2;
              if (writeOk && file.write(fb->buf + 2, remaining) != remaining) writeOk = false;
              file.close();
              if (writeOk) {
                pictureNumber++;
                { Preferences p; p.begin("cnt", false); p.putInt("pic", pictureNumber); p.end(); }
                captureCount++;
                saved = true;
                Serial.printf("[TL] Saved: %s (%u bytes)\n", path.c_str(), fb->len);
                strncpy(tlThumbPath, path.c_str(), sizeof(tlThumbPath) - 1);
                tlThumbSize = fb->len + exifLen;
                // Space used now (taskSDMonitor corrects it later), so isFull
                // trips at the reserve even between monitor polls
                const uint32_t cl = max<uint32_t>(sdClusterBytes.load(), 512);
                const uint32_t usedKB = ((tlThumbSize + cl - 1) / cl * cl) / 1024;
                uint32_t f = sdFreeKB.load();
                sdFreeKB = f > usedKB ? f - usedKB : 0;
                if ((uint64_t)sdFreeKB.load() * 1024 < SD_RESERVE_BYTES) globalSDState.isFull = true;
              } else {
                Serial.printf("[TL] Write incomplete (EXIF inject)\n");
              }
            }
          }
          xSemaphoreGive(spiMutex);
        }
        // Gallery thumbnail straight from the frame (~0.3 s; the interval is >= 5 s)
        if (saved) thumbSaveFromJpeg(tlThumbPath, fb->buf, fb->len, tlThumbSize);
        esp_camera_fb_return(fb);

        // Remember the save result; it is shown with the next status refresh
        if (saved) {
          snprintf(lastMsg, sizeof(lastMsg), "Last: hd_pic_%d.jpg saved", pictureNumber - 1);
          lastMsgColor = TFT_GREEN;
        } else {
          snprintf(lastMsg, sizeof(lastMsg), "Save failed!");
          lastMsgColor = TFT_RED;
        }

        // SD removed during timelapse — stop
        if (!saved && !globalSDState.isMounted) {
          Serial.println("[TL] SD removed, stopping.");
          break;
        }
      }
      lastCaptureTime = millis();
    }

    // ── Update display (~500ms rate) ──
    now = millis();
    if (now - lastDisplayUpdate >= 500) {
      lastDisplayUpdate = now;
      unsigned long elapsedSec = (now - startTime) / 1000;
      // Recalculate remaining after potential capture
      if (lastCaptureTime > 0) {
        remaining = interval - (int)((now - lastCaptureTime) / 1000);
        if (remaining < 0) remaining = 0;
      }

      if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(50))) {
        drawTimelapseStatus("Next photo in", TFT_WHITE, remaining, captureCount, interval,
                            elapsedSec, lastMsg, lastMsgColor);
        xSemaphoreGive(spiMutex);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }

  Serial.printf("[TL] Timelapse ended. %d photos in %lus.\n",
                captureCount, (millis() - startTime) / 1000);

  // Back to the main menu, like every other screen's "back" (Timelapse selected).
  // The camera goes off as in all menus; it is re-initialised on exit to the viewfinder.
  esp_camera_deinit();
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    xSemaphoreGive(spiMutex);
  }
  if (appState == STATE_TIMELAPSE || appState == STATE_MENU_MAIN) {
    menuMainSelection = 3;
    galleryNeedsRedraw = true;
    appState = STATE_MENU_MAIN;
    if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
  }
}

// ================= SELF-TIMER COUNTDOWN =================
// Runs in taskDisplay context (Core 1).
// Camera stays ALIVE in IDLE mode — taskCapture continues to fill dispBuf,
// but this function blocks taskDisplay from rendering those frames.
// At countdown end, EVT_TAKE_PHOTO is fired and STATE_SELFTIMER_COUNTDOWN
// transitions to STATE_PHOTO via the normal savePhotoHighRes() path in taskCapture.
//
// Cancellation: taskInput sets appState = STATE_IDLE on shutter/ENC_CLICK.
// The while loop checks appState every 100ms and exits cleanly.
static void runSelfTimerCountdown() {
  int seconds = camSettings.selftimer_seconds;
  if (seconds <= 0) {
    // Timer unexpectedly 0 — fire immediately
    xEventGroupSetBits(appEvents, EVT_TAKE_PHOTO);
    appState = STATE_IDLE;
    return;
  }

  Serial.printf("[TIMER] Self-timer started: %d seconds\n", seconds);

  // Draw static chrome: title
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    uiDrawHeader("SELF TIMER", TFT_WHITE, false);
    uiDrawInfoLine("Tap the screen or press the shutter to cancel", SCREEN_H - 16);
    xSemaphoreGive(spiMutex);
  }

  // Drain any pending encoder events (don't process them during countdown)
  {
    InputEvent ev;
    while (xQueueReceive(inputEventQueue, &ev, 0) == pdTRUE) { (void)ev; }
  }

  // Digit loop: one iteration per second
  for (int remaining = seconds; remaining > 0; remaining--) {
    if (appState != STATE_SELFTIMER_COUNTDOWN) {
      // Cancelled externally (shutter button in taskInput)
      Serial.println("[TIMER] Countdown cancelled.");
      // Drain encoder events that queued up during the blocked countdown
      { InputEvent _ev; while (xQueueReceive(inputEventQueue, &_ev, 0) == pdTRUE) {} }
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        tft.fillScreen(TFT_BLACK);
        xSemaphoreGive(spiMutex);
      }
      return;
    }

    // Draw large digit
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      tft.fillRect(0, UI_HEADER_H, SCREEN_W, SCREEN_H - UI_HEADER_H - 34, TFT_BLACK);
      tft.setTextDatum(middle_center);
      tft.setFont(&fonts::Font7);   // 7-segment digits, doubled (~100 px tall)
      tft.setTextSize(2);
      // Last second: red countdown; otherwise white
      tft.setTextColor(remaining == 1 ? TFT_RED : TFT_WHITE);
      char buf[4];
      snprintf(buf, sizeof(buf), "%d", remaining);
      tft.drawString(buf, SCREEN_W / 2, 172);
      uiResetFont();
      xSemaphoreGive(spiMutex);
    }

    // One second per digit, in 100 ms steps so a cancel is seen quickly
    for (int t = 0; t < 10 && appState == STATE_SELFTIMER_COUNTDOWN; t++) {
      vTaskDelay(pdMS_TO_TICKS(100));
    }
  }

  // Final check: still running? (cancelled during the last second)
  if (appState != STATE_SELFTIMER_COUNTDOWN) {
    { InputEvent _ev; while (xQueueReceive(inputEventQueue, &_ev, 0) == pdTRUE) {} }
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      tft.fillScreen(TFT_BLACK);
      xSemaphoreGive(spiMutex);
    }
    return;
  }

  // Show camera emoji / flash
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillRect(0, UI_HEADER_H, SCREEN_W, SCREEN_H - UI_HEADER_H - 34, TFT_BLACK);
    tft.setTextDatum(middle_center);
    uiFont(&fonts::FreeSansBold24pt7b);
    tft.setTextColor(TFT_WHITE);
    tft.drawString("CLICK!", SCREEN_W / 2, 172);
    uiResetFont();
    xSemaphoreGive(spiMutex);
  }

  // Drain any encoder events that queued up during the countdown before firing.
  { InputEvent _ev; while (xQueueReceive(inputEventQueue, &_ev, 0) == pdTRUE) {} }

  // Clear the countdown now: savePhotoHighRes() draws "HOLD ON" over the camera
  // layout right away, and taskDisplay only redraws the button column.
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    xSemaphoreGive(spiMutex);
  }

  // Return to IDLE then fire photo event.
  // savePhotoHighRes() sets STATE_PHOTO itself; IDLE here lets taskCapture proceed.
  appState = STATE_IDLE;
  xEventGroupSetBits(appEvents, EVT_TAKE_PHOTO);
  Serial.println("[TIMER] Countdown complete, firing photo.");
}

// ================= MENU HELPERS =================

// Enter main menu from IDLE: deinit camera, set state, trigger redraw.
// Camera is powered down during menu navigation to free PSRAM and reduce power.
void enterMenuMain() {
  // Suppress any pending redraw — taskDisplay would otherwise race us during
  // the deinit delay, paint the menu, then get wiped by our fillScreen below.
  galleryNeedsRedraw = false;
  appState = STATE_MENU_MAIN;
  vTaskDelay(pdMS_TO_TICKS(150));
  esp_camera_deinit();
  Serial.println("[MENU] Camera deinited for menu");
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    xSemaphoreGive(spiMutex);
  }
  galleryNeedsRedraw = true;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
}

// Exit menu back to IDLE: reinit camera, clear screen.
void exitMenuToIdle() {
  freeGalleryFiles();
  initCamera(IDLE_MODE, IDLE_RESOLUTION, IDLE_JPEG_QUALITY);
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    tft.fillScreen(TFT_BLACK);
    xSemaphoreGive(spiMutex);
  }
  appState = STATE_IDLE;
}

