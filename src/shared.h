#ifndef SHARED_H
#define SHARED_H

#include <Arduino.h>
#include <LovyanGFX.hpp>
#include "display_config.h"
#include <Preferences.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include "esp_camera.h"
#include "esp_bt.h"
#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include "img_converters.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "driver/i2s_pdm.h"
#include <atomic>
#include <memory>

// ================= EXTERNAL PINS =================
// Boot button (GPIO 0) — disabled in Phase 10.
// Mirror toggle and WiFi entry are accessible via encoder menu.
#define SD_CS_PIN         21
// SD card SPI clock. 20 MHz worked on the breadboard, but once soldered (longer
// wires on the shared MISO, also the touch's T_DO) the card's write responses
// came back corrupted and every photo failed. 10 MHz writes cleanly and still
// keeps video at ~10 FPS (measured 2026-12-13).
#define SD_SPI_HZ         10000000

#define SHUTTER_BTN_PIN_2 5

// DS3231 RTC on I2C. All 11 XIAO pins are taken, so SCL shares the shutter pin:
// a button only pulls SCL low, and without a START condition (SDA falling while
// SCL is high) the DS3231 ignores it. The bus is only used at boot and when the
// clock is set; rtc.cpp hands the pin back to the shutter afterwards and
// taskInput skips the shutter while rtcBusActive is set. GPIO4 was the LED
// flashlight, which was removed to free it.
#define RTC_SDA_PIN       4
#define RTC_SCL_PIN       SHUTTER_BTN_PIN_2

// TFT pins: see display_config.h

// ================= MIC PINS (XIAO ESP32-S3 Sense built-in PDM) =================
#define I2S_MIC_CLK_PIN   42
#define I2S_MIC_DATA_PIN  41

// ================= CAM PINS (XIAO ESP32-S3 Sense) =================
#define PWDN_GPIO_NUM     -1
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM     10
#define SIOD_GPIO_NUM     40
#define SIOC_GPIO_NUM     39
#define Y9_GPIO_NUM       48
#define Y8_GPIO_NUM       11
#define Y7_GPIO_NUM       12
#define Y6_GPIO_NUM       14
#define Y5_GPIO_NUM       16
#define Y4_GPIO_NUM       18
#define Y3_GPIO_NUM       17
#define Y2_GPIO_NUM       15
#define VSYNC_GPIO_NUM    38
#define HREF_GPIO_NUM     47
#define PCLK_GPIO_NUM     13

// ================= ENCODER PINS =================
#define ENC_CLK  6
#define ENC_DT   43
#define ENC_SW   44

// ================= CAMERA MODES =================
#define PHOTO_MODE        PIXFORMAT_JPEG
#define PHOTO_RESOLUTION  FRAMESIZE_HD
#define VIDEO_MODE        PIXFORMAT_JPEG
#define VIDEO_RESOLUTION  FRAMESIZE_HVGA
#define IDLE_MODE         PIXFORMAT_RGB565
#define IDLE_RESOLUTION   FRAMESIZE_QVGA
// JPEG quality: lower number = better quality, bigger files.
// Photos: Settings > Photo Quality, one of PHOTO_QUALITY_LEVELS (default: Best).
// Video: fixed. Measured at HVGA, a lower-quality setting barely helped the frame
// rate; the recording preview was the real limit (see REC_PREVIEW_EVERY).
#define PHOTO_JPEG_QUALITY_DEFAULT 4
#define VIDEO_JPEG_QUALITY         12
// Photo Quality choices, worst to best (the "+" button moves right).
// Measured HD photo sizes: 12 ~30 KB, 8 ~37 KB, 4 ~59 KB; same save time.
static constexpr int  PHOTO_QUALITY_LEVELS[] = { 12, 8, 4 };
static constexpr int  PHOTO_QUALITY_COUNT    = 3;
static constexpr const char *PHOTO_QUALITY_NAMES[] = { "Normal", "High", "Best" };
// Typical HD photo size per level (measured, KB): the remaining-photos estimate
// uses it until a photo has been taken at the current level.
static constexpr int  PHOTO_QUALITY_EST_KB[] = { 30, 37, 59 };
// Index of the level closest to a stored value (older firmware allowed 4..63).
inline int photoQualityLevel(int q) {
  int best = 0;
  for (int i = 1; i < PHOTO_QUALITY_COUNT; i++)
    if (abs(PHOTO_QUALITY_LEVELS[i] - q) < abs(PHOTO_QUALITY_LEVELS[best] - q)) best = i;
  return best;
}
#define IDLE_JPEG_QUALITY 0

// Image effects (Settings > Effect and the viewfinder FX button), applied by the
// sensor, on the preview and photos (not video). NVS "fx" holds the position in
// this list (migrated once from the sensor id, see loadCameraSettings()).
// Own tints written to the sensor's SDE registers were tried and dropped: on this
// panel they could not be told apart from Gray.
// The last ones are software effects (sw_effects.cpp), alone or on top of a
// sensor effect; for now they are drawn on the preview only (not on the photo).
enum { FX_NONE, FX_NEG, FX_GRAY, FX_SEPIA, FX_VIGNETTE, FX_GRAIN, FX_PIXEL, FX_OLD,
       FX_SCANLINES, FX_LIGHT_LEAK, FX_DITHER, FX_COUNT };
static constexpr const char *FX_NAMES[FX_COUNT] = {
  "None", "Neg", "Gray", "Sepia", "Vignette", "Grain", "Pixel", "Old",
  "Scanlines", "Light Leak", "GB Camera"   // GB Camera = FX_DITHER (1-bit ordered dither)
};
// esp32-camera set_special_effect() id applied under each one
static constexpr int FX_SENSOR_ID[FX_COUNT] = { 0, 1, 2, 6, 0, 0, 0, 6, 0, 0, 0 };
enum : uint8_t { SWFX_VIGNETTE = 1, SWFX_GRAIN = 2, SWFX_PIXEL = 4,
                 SWFX_SCANLINES = 8, SWFX_LEAK = 16, SWFX_DITHER = 32 };
static constexpr uint8_t FX_SOFTWARE[FX_COUNT] = {
  0, 0, 0, 0, SWFX_VIGNETTE, SWFX_GRAIN, SWFX_PIXEL, SWFX_VIGNETTE | SWFX_GRAIN,
  SWFX_SCANLINES, SWFX_LEAK, SWFX_DITHER
};
// While recording, draw the preview for 1 of every N frames (1 = every frame).
// 3: ~3 FPS preview, the recording itself gets the bus (measured: 1 -> ~5 FPS,
// 2 -> ~9 FPS at quality 12).
#ifndef REC_PREVIEW_EVERY
#define REC_PREVIEW_EVERY 3
#endif

// ================= WIFI AP CONFIG =================
// Defaults only: the active credentials live in NVS (see wifi_server.cpp).
// An empty default password means an open network.
#define WIFI_DEFAULT_SSID "ESP32-Camera"
#define WIFI_DEFAULT_PASS ""
// mDNS host name: the portal is announced as http://<WIFI_MDNS_HOST>.local so the
// pairing screen can show a friendly name instead of the AP's IP address.
#define WIFI_MDNS_HOST "camera"
// Network firmware updates (ArduinoOTA / espota), only while WiFi Transfer is open.
#define OTA_PORT 3232

// ================= DEBUG FLAGS =================
// Set to 1 to enable Serial.printf for every InputEvent sent.
#define DEBUG_INPUT 0
// Set to 1 to add 8s boot delay for Serial Monitor attachment.
#define DEBUG_BOOT_DELAY 0
// Set to 1 to log every touch (raw ADC + mapped UI coordinates) and gesture.
// Can also be enabled without editing: PLATFORMIO_BUILD_FLAGS=-DDEBUG_TOUCH=1
#ifndef DEBUG_TOUCH
#define DEBUG_TOUCH 0
#endif
// Set to 1 to log, once per second, where the idle viewfinder frame time goes
// (camera fb_get, copy to the display buffer, mutex wait, SPI push).
// Without editing: PLATFORMIO_BUILD_FLAGS=-DDEBUG_PERF=1
#ifndef DEBUG_PERF
#define DEBUG_PERF 0
#endif

// ================= AUDIO SETTINGS =================
#define AUDIO_SAMPLE_RATE       16000
#define AUDIO_REC_BUF_SIZE       8192

// ================= VIDEO / AUDIO TIMING =================
// Recording is paced to TARGET_FPS (taskCapture). Audio chunks are variable-size
// (all audio captured since the previous frame) and endAVI() derives the video
// rate from the audio duration, so audio and video stay in sync (AGENTS rule 4).
#define TARGET_FPS               10

// ================= AVI CAPACITY =================
// Pre-sized for max ~15 min @ 10 FPS. Allocated once at boot to avoid PSRAM fragmentation.
#define MAX_AVI_FRAMES  9000
#define MAX_AVI_CHUNKS  (MAX_AVI_FRAMES * 2)
#define AVI_HEADER_SIZE 324

// ================= BUFFER SIZES =================
// Display double buffer (ping-pong): decouples capture from TFT rendering.
// The gallery also loads whole photo JPEGs into it: a plain HD photo is ~30-60 KB,
// but one with a software effect is re-encoded and can be several hundred KB
// (grain and dither compress badly), so it is 512 KB (was 160 KB: those photos
// could not be opened). The recorder only needs 80KB (HVGA JPEG @ q12 ≈ 15-25KB).
#define DISP_BUF_SIZE      (512 * 1024)
#define REC_BUF_SIZE       (80 * 1024)
#define REC_POOL_SIZE       3

// ================= SD CARD =================
// Free space kept in reserve: below it the card counts as full.
#define SD_RESERVE_BYTES   (10ULL * 1024 * 1024)

// ================= GALLERY =================
#define GALLERY_MAX_FILES  2000
#define GALLERY_NAME_LEN   24

// Grid gallery layout (320×240 landscape)
#define GRID_COLS           4
#define GRID_ROWS           3
#define GRID_ITEMS_PER_PAGE (GRID_COLS * GRID_ROWS)   // 12
#define THUMB_W            106  // 16:9 like the HD photos (see gridCellRect)
#define THUMB_H            60

// ================= VIEWFINDER LAYOUT =================
// Camera screens use the whole panel: the 320x240 preview on the left, vertically
// centred, and a column of finger-sized touch buttons on the right.
// Drawing (main.cpp) and touch hit-testing (touch_input.cpp) share these values.
#define VF_IMG_X        0
#define VF_IMG_Y        ((SCREEN_H - UI_H) / 2)      // 40 on the ILI9488
#define VF_PANEL_X      UI_W                         // right-hand button column
#define VF_PANEL_W      (SCREEN_W - UI_W)            // 160 on the ILI9488
#define VF_PANEL_CX     (VF_PANEL_X + VF_PANEL_W / 2)
#define VF_SHUTTER_CY   160                          // shutter button: circle
#define VF_SHUTTER_R    52                           //   ~16 mm across
#define VF_SHUTTER_HIT_Y0  96                        // shutter tap zone (whole column width)
#define VF_SHUTTER_HIT_Y1  226
#define VF_MENU_Y       240                          // MENU button: 140x68 (~10 mm tall)
#define VF_MENU_H       68
#define VF_MENU_HIT_Y0  232                          // MENU tap zone down to the bottom edge
// Hit tests for the column buttons (also used by the video player: pause / stop)
inline bool vfShutterHit(int x, int y) { return x >= VF_PANEL_X && y >= VF_SHUTTER_HIT_Y0 && y < VF_SHUTTER_HIT_Y1; }
inline bool vfMenuHit(int x, int y)    { return x >= VF_PANEL_X && y >= VF_MENU_HIT_Y0; }

// ================= 480x320 SCREEN LAYOUTS =================
// Rectangles shared by drawing and touch hit-testing (ui_widgets.cpp, touch_input.cpp).
// Touch targets are finger-sized: at least ~60 px (~10 mm) in the short side.
struct UiRect {
  int16_t x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
// Bands above and below the preview (VF_IMG_Y = 40 px each). Top-left: photos
// left on the card. Bottom: GRID, TIMER (self-timer), DATE (date stamp) and FX
// (effect name) buttons (idle only; while recording the bottom band shows the
// elapsed time).
#define VF_BOT_BAND_Y   (VF_IMG_Y + UI_H)            // 280
static constexpr UiRect VF_GRID_BTN  = { 4,   VF_BOT_BAND_Y + 3, 56,  34 };
static constexpr UiRect VF_TIMER_BTN = { 64,  VF_BOT_BAND_Y + 3, 56,  34 };
static constexpr UiRect VF_DATE_BTN  = { 124, VF_BOT_BAND_Y + 3, 58,  34 };
static constexpr UiRect VF_FX_BTN    = { 186, VF_BOT_BAND_Y + 3, 130, 34 };   // "Light Leak" = 120 px
// The band is only 40 px tall, so the tap zones reach 24 px up into the preview
// (which ignores taps): 64 px tall, each at least 61 px wide.
static constexpr int VF_BAR_HIT_Y = VF_BOT_BAND_Y - 24, VF_BAR_HIT_H = SCREEN_H - VF_BOT_BAND_Y + 24;
static constexpr UiRect VF_GRID_HIT  = { 0,   VF_BAR_HIT_Y, 62,        VF_BAR_HIT_H };
static constexpr UiRect VF_TIMER_HIT = { 62,  VF_BAR_HIT_Y, 60,        VF_BAR_HIT_H };
static constexpr UiRect VF_DATE_HIT  = { 122, VF_BAR_HIT_Y, 62,        VF_BAR_HIT_H };
static constexpr UiRect VF_FX_HIT    = { 184, VF_BAR_HIT_Y, UI_W - 184, VF_BAR_HIT_H };

#define UI_HEADER_H     56                                 // title bar with back button
static constexpr UiRect UI_BACK_BTN = { 6, 4, 84, 48 };    // drawn back button
static constexpr UiRect UI_BACK_HIT = { 0, 0, 110, 60 };   // its (larger) tap zone

// Main menu: 5 tiles (3 + 2) below the header
static constexpr int MENU_TILE_W = 148, MENU_TILE_H = 120, MENU_TILE_GAP = 8;
static constexpr int MENU_TILE_X0 = (SCREEN_W - 3 * MENU_TILE_W - 2 * MENU_TILE_GAP) / 2;
static constexpr int MENU_TILE_Y0 = UI_HEADER_H + 6;
inline UiRect menuTileRect(int i) {
  // 3 tiles on the first row, 2 centred on the second
  const int rowShift = (i / 3 == 1) ? (MENU_TILE_W + MENU_TILE_GAP) / 2 : 0;
  return { (int16_t)(MENU_TILE_X0 + rowShift + (i % 3) * (MENU_TILE_W + MENU_TILE_GAP)),
           (int16_t)(MENU_TILE_Y0 + (i / 3) * (MENU_TILE_H + MENU_TILE_GAP)),
           MENU_TILE_W, MENU_TILE_H };
}

// Header action button (top-right, e.g. "Delete" in the gallery detail views)
static constexpr UiRect UI_ACTION_BTN = { 372, 4, 102, 48 };
static constexpr UiRect UI_ACTION_HIT = { 360, 0, 120, 60 };

// Gallery type selector
static constexpr UiRect GAL_TYPE_PHOTOS = { 16, 72, 216, 232 };
static constexpr UiRect GAL_TYPE_VIDEOS = { 248, 72, 216, 232 };

// Gallery grid: GRID_COLS x GRID_ROWS thumbnails + page buttons in the footer
static constexpr int GRID_X0 = 16, GRID_Y0 = UI_HEADER_H + 6, GRID_GAP = 8;
inline UiRect gridCellRect(int i) {
  return { (int16_t)(GRID_X0 + (i % GRID_COLS) * (THUMB_W + GRID_GAP)),
           (int16_t)(GRID_Y0 + (i / GRID_COLS) * (THUMB_H + GRID_GAP)),
           THUMB_W, THUMB_H };
}
static constexpr UiRect GRID_PREV_BTN = { 16, 262, 150, 54 };
static constexpr UiRect GRID_NEXT_BTN = { 314, 262, 150, 54 };

// Photo / video detail view: media below the header; side zones = previous / next
static constexpr UiRect MEDIA_PREV_HIT = { 0, UI_HEADER_H, 140, SCREEN_H - UI_HEADER_H };
static constexpr UiRect MEDIA_NEXT_HIT = { 340, UI_HEADER_H, 140, SCREEN_H - UI_HEADER_H };
static constexpr int    MEDIA_CY = 180;   // vertical centre of the media (play button, arrows)

// Delete confirmation
static constexpr UiRect DEL_CANCEL_BTN = { 24, 150, 204, 130 };
static constexpr UiRect DEL_DELETE_BTN = { 252, 150, 204, 130 };

// Settings: SET_VISIBLE rows with a scroll column on the right. While a row is
// being edited it shows large - / + buttons and the header gets an OK button.
static constexpr int SET_VISIBLE = 4, SET_ROW_H = 64, SET_Y0 = UI_HEADER_H + 4;
inline UiRect settingsRowRect(int v) {           // v = visible slot 0..SET_VISIBLE-1
  return { 4, (int16_t)(SET_Y0 + v * SET_ROW_H), 392, SET_ROW_H - 4 };
}
inline UiRect settingsMinusRect(int v) { UiRect r = settingsRowRect(v); return { 184, (int16_t)(r.y + 4), 60, (int16_t)(r.h - 8) }; }
inline UiRect settingsPlusRect(int v)  { UiRect r = settingsRowRect(v); return { 328, (int16_t)(r.y + 4), 60, (int16_t)(r.h - 8) }; }
static constexpr UiRect SET_UP_BTN   = { 404, 60, 72, 124 };
static constexpr UiRect SET_DOWN_BTN = { 404, 192, 72, 124 };

// Date & Time editor (Settings > Date & Time): day / month / year on the first
// row, hour : minute on the second, large - / + buttons below. OK (header) saves.
#define CLOCK_FIELDS 5                         // 0 day, 1 month, 2 year, 3 hour, 4 minute
inline UiRect clockFieldRect(int f) {
  static constexpr UiRect r[CLOCK_FIELDS] = {
    { 24, 66, 120, 72 }, { 160, 66, 120, 72 }, { 296, 66, 160, 72 },
    { 96, 148, 120, 72 }, { 264, 148, 120, 72 },
  };
  return r[f];
}
static constexpr int CLOCK_INFO_Y = 236;       // hint line between the fields and the buttons
static constexpr UiRect CLOCK_MINUS_BTN = { 24, 252, 204, 62 };
static constexpr UiRect CLOCK_PLUS_BTN  = { 252, 252, 204, 62 };

// Timelapse: Pause / Stop buttons at the bottom
static constexpr UiRect TL_PAUSE_BTN = { 24, 248, 204, 64 };
static constexpr UiRect TL_STOP_BTN  = { 252, 248, 204, 64 };

// ================= MENU =================
#define MENU_MAIN_ITEMS 5                    // tiles
#define MENU_MAIN_BACK  MENU_MAIN_ITEMS      // encoder cursor on the header back button
#define MENU_MAIN_SLOTS (MENU_MAIN_ITEMS + 1)
#define SETTINGS_ID_COUNT 20   // setting ids 0..19 (names / values tables)
#define SETTINGS_COUNT  17     // rows shown in Settings
// Rows are shown in this order; values are setting ids (the indices used by the
// settings code and the value table). New ids go at the end so existing ids keep
// their meaning; the table places them where they belong on screen.
// Effect (5) and Self Timer (13) are not listed: they moved to the viewfinder's
// bottom bar (FX / TIMER). Their ids and NVS keys are unchanged.
// Id 11 (Flashlight) is retired: the LED was removed to free GPIO4 for the RTC.
#define SET_ID_PHOTO_Q   8
#define SET_ID_TOUCH_CAL 16
#define SET_ID_CLOCK     17    // Date & Time: opens the clock editor
#define SET_ID_DATE_FMT  18    // date stamp order: MM DD 'YY or DD MM 'YY
#define SET_ID_SCREEN_FLIP 19  // whole display turned 180 degrees (panel mounted upside down)
static constexpr uint8_t SETTINGS_ORDER[SETTINGS_COUNT] = {
  0, 1, 2, 3, 4, 6, 7, SET_ID_PHOTO_Q, 9, 10, SET_ID_CLOCK, SET_ID_DATE_FMT, 12, 14, 15,
  SET_ID_SCREEN_FLIP, SET_ID_TOUCH_CAL
};
// Self-timer choices (seconds, 0 = off), cycled by the viewfinder TIMER button
static constexpr int SELFTIMER_STEPS[] = { 0, 3, 5, 10 };
static constexpr int SELFTIMER_STEP_COUNT = 4;
inline int settingId(int row) { return SETTINGS_ORDER[row]; }
inline int settingRow(int id) {
  for (int r = 0; r < SETTINGS_COUNT; r++) if (SETTINGS_ORDER[r] == id) return r;
  return 0;
}

// ================= APP STATE & EVENTS =================
enum AppState {
  STATE_IDLE,
  STATE_RECORDING,
  STATE_PHOTO,
  STATE_STOPPING,
  STATE_MENU_MAIN,
  STATE_GALLERY_TYPE,
  STATE_GALLERY_PHOTOS,       // photo grid view (4×3 thumbnails)
  STATE_GALLERY_VIDEOS,       // video grid view (4×3 thumbnails)
  STATE_GALLERY_PHOTO_VIEW,   // single-photo detail view (from grid click)
  STATE_GALLERY_VIDEO_VIEW,   // single-video detail view (from grid click)
  STATE_VIDEO_PLAYING,
  STATE_DELETE_CONFIRM,
  STATE_WIFI_MODE,
  STATE_SETTINGS,
  STATE_TIMELAPSE,
  STATE_SELFTIMER_COUNTDOWN,  // self-timer: large digit on screen, fires photo at 0
  STATE_SLIDESHOW,            // auto-advancing photo slideshow from gallery
};

#define EVT_START_RECORDING  (1 << 0)
#define EVT_STOP_RECORDING   (1 << 1)
#define EVT_TAKE_PHOTO       (1 << 2)
#define EVT_SD_STOP          (1 << 3)

// ================= INPUT EVENT QUEUE =================
// Queue-based input pipeline replaces direct EventGroup GPIO signals.
// Boot button events removed in Phase 10 — mirror toggle and WiFi entry
// are handled via the encoder-driven menu system.
enum InputEventType {
  INPUT_BTN_SHORT,   // shutter short press
  INPUT_BTN_LONG,    // shutter long press
  INPUT_ENC_CW,      // encoder clockwise
  INPUT_ENC_CCW,     // encoder counter-clockwise
  INPUT_ENC_CLICK,   // encoder button short tap
  INPUT_ENC_LONG,    // encoder button long press (>500 ms)
  INPUT_TOUCH_TAP,   // touch tap at (x, y) in UI coordinates
  INPUT_TOUCH_SWIPE, // touch swipe, direction in x (TouchSwipeDir)
  INPUT_TOUCH_CALIBRATE, // MENU button held 3 s in the viewfinder: run calibration
};
// x/y are only meaningful for touch events.
struct InputEvent { InputEventType type; int16_t x; int16_t y; };
enum TouchSwipeDir { SWIPE_LEFT, SWIPE_RIGHT, SWIPE_UP, SWIPE_DOWN };

// ================= STRUCTS =================
struct SDStatus {
  bool isMounted;
  bool isFull;
  String errorMsg;
};

struct CameraSettings {
  int brightness;          // -2..+2   (default: 1)
  int contrast;            // -2..+2   (default: 0)
  int saturation;          // -2..+2   (default: 2)
  int ae_level;            // -2..+2   (default: 0)
  int wb_mode;             // 0=Auto 1=Sunny 2=Cloudy 3=Office 4=Home
  int special_effect;      // 0=None 1=Neg 2=Gray 3=Red 4=Green 5=Blue 6=Sepia
  int hmirror;             // 0/1      (default: 1)
  int vflip;               // 0/1      (default: 1, the camera is mounted upside down)
  int jpeg_quality;        // photos (HD + timelapse): one of PHOTO_QUALITY_LEVELS (default 4 = Best)
  int timelapse_interval;  // seconds between captures (default: 10)
  int rec_max_seconds;     // 0=unlimited, >0=auto-stop after N seconds (default: 0)
  int selftimer_seconds;   // 0=off, 3, 5, or 10 seconds (default: 0)
  int slideshow_interval;  // seconds per slide: 3, 5, or 10 (default: 5)
  int date_format;         // date stamp: 0 = MM DD 'YY (default), 1 = DD MM 'YY
  int screen_flip;         // 0/1: display turned 180 degrees (default: 1, as the case mounts it)
};

typedef struct { int idx; size_t len; } RecFrame;

// ================= TFT CLASS =================
// Display-specific class and pins live in display_config.h (selected per PlatformIO env).

// ================= EXTERN GLOBALS — main.cpp =================
extern LGFX tft;
extern SemaphoreHandle_t spiMutex;
extern volatile AppState appState;
// Atomically sets appState to `to` only if it is still `from`. Used by
// long-running screens (player, slideshow) on exit, so they don't overwrite a
// state another task set meanwhile (e.g. the shutter's exit to IDLE, rule 7).
static inline bool appStateTransition(AppState from, AppState to) {
  AppState expected = from;
  return __atomic_compare_exchange_n(&appState, &expected, to, false,
                                     __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
extern EventGroupHandle_t appEvents;
extern QueueHandle_t inputEventQueue;
extern SDStatus globalSDState;
extern CameraSettings camSettings;
extern camera_config_t config;
extern int pictureNumber;
extern int videoNumber;
extern unsigned long recordingStartTime;
extern File videoFile;
extern TaskHandle_t taskDisplayHandle;
extern TaskHandle_t sdMonitorHandle;
extern std::atomic<uint32_t> sdFreeKB;        // free space on the card (taskSDMonitor)
extern std::atomic<uint32_t> sdClusterBytes;  // FAT cluster size of the card

// Display double buffer
extern uint8_t *dispBuf[2];
extern volatile size_t dispLen[2];
extern std::atomic<int> dispWriteSlot;
extern std::atomic<int> dispReadSlot;
extern std::atomic<int> dispRendering;

// Recorder pool
extern uint8_t *recPool[REC_POOL_SIZE];
extern QueueHandle_t recFrameQueue;
extern SemaphoreHandle_t recPoolFree;
extern int recPoolWriteIdx;

// Audio
extern int16_t *audioRecBuf;
extern i2s_chan_handle_t i2s_rx_handle;

// Gallery state
extern char **galleryFiles;
extern int galleryFileCount;
extern int galleryIndex;
extern int galleryTypeSelection;
extern int deleteSelection;
extern volatile bool galleryNeedsRedraw;
extern int gridPage;           // current grid page (0-indexed)

// Menu state
extern int menuMainSelection;
extern int settingsIndex;
extern bool settingsEditing;
extern int resetCounterConfirm;  // 0=No, 1=Yes — for counter reset confirmation

// Encoder ISR state
extern volatile uint8_t encPrevState;
extern volatile int8_t  encAccum;
extern volatile uint32_t encSwPressMs;

// ================= EXTERN GLOBALS — avi_writer.cpp =================
extern long avi_movi_size;
extern unsigned long avi_start_time;
extern int avi_total_frames;
extern uint32_t *avi_frame_sizes;
extern uint32_t *avi_audio_sizes;
extern int avi_total_audio_chunks;
extern uint8_t *avi_chunk_order;
extern int avi_total_chunks;

// ================= EXTERN GLOBALS — wifi_server.cpp =================
extern AsyncWebServer *webServer;

// ================= FUNCTION PROTOTYPES — main.cpp =================
void initCamera(pixformat_t format, framesize_t size, int jpeg_quality);
void initMicrophone();
void deinitMicrophone();
void allocateBuffers();
void enterMenuMain();
void exitMenuToIdle();
void emergencyExitToIdle();
void showTFTMessage(const char *msg, uint16_t color, int durationMs = 0);
void sdRequestCheck();   // ask taskSDMonitor to try mounting the card now
// Viewfinder bottom bar (taskInput: encoder in IDLE, touch via translateTouch)
void vfToggleGrid();          // rule-of-thirds overlay on / off (saved in NVS)
void vfCycleEffect(int dir);  // next (+1) / previous (-1) image effect (saved)
void vfCycleTimer();          // self-timer Off -> 3 -> 5 -> 10 s (saved)
void vfToggleDateStamp();     // date stamp on photos on / off (saved in NVS)

// ================= FUNCTION PROTOTYPES — avi_writer.cpp =================
void startAVI(File &file, int fps, int width, int height);
bool writeAVIFrameFromBuf(File &file, uint8_t *buf, size_t len);
bool writeAVIAudioChunk(File &file, uint8_t *buf, size_t bytes);
void endAVI(File &file, int fps, int width, int height);
// Crash safety: the path of the clip being recorded is kept in NVS until endAVI()
// finishes it. If the power or the card goes first, recoverInterruptedVideo()
// rebuilds its header and index from the chunks on the card (taskSDMonitor, when
// the card is mounted). The recorder flushes the file every AVI_FLUSH_FRAMES.
#define AVI_FLUSH_FRAMES 10
void aviMarkRecording(const char *path);
void aviClearRecording();
void recoverInterruptedVideo();
extern std::atomic<bool> aviRecoveryBusy;     // a clip is being repaired: don't record
extern std::atomic<bool> aviRecoveryPending;  // endAVI() left a clip incomplete

// ================= FUNCTION PROTOTYPES — wifi_server.cpp =================
void startWiFiMode();
void stopWiFiMode();
void loadWiFiCredentials(String &ssid, String &pass);
void resetWiFiCredentials();
// A firmware update is being written (portal or network): the WiFi screen can't
// be left until it finishes or fails (wifi_server.cpp).
extern std::atomic<bool> otaActive;

// Origin of the camera preview on the panel (for overlays drawn on top of it).
inline int vfOriginX() { return VF_IMG_X; }
inline int vfOriginY() { return VF_IMG_Y; }

// First settings row shown (the selection is kept visible). Shared by drawing and touch.
// settingsIndex is a row (display position); settingId(row) gives the setting.
inline int settingsScrollTop() { return settingsIndex >= SET_VISIBLE ? settingsIndex - SET_VISIBLE + 1 : 0; }

// ================= UI WIDGETS — ui_widgets.cpp (caller holds spiMutex) =================
void uiResetFont();
// Selects a FreeSans font at text size 1. Use it instead of tft.setFont(): the
// camera screen draws with setTextSize(2/3) on Font0, and a FreeSans font picked
// up that scale (the menu header was drawn huge when coming from the viewfinder).
inline void uiFont(const lgfx::IFont *f) { tft.setFont(f); tft.setTextSize(1); }
// backSelected: the encoder cursor is on the back button (drawn highlighted)
void uiDrawHeader(const char *title, uint16_t color, bool backButton, bool backSelected = false);
void uiDrawTile(const UiRect &r, const char *label, const char *label2, uint16_t accent, bool selected);
void uiDrawHeaderAction(const char *label, uint16_t color, bool focused = false);  // UI_ACTION_BTN
void uiDrawBackButton(bool selected);                         // UI_BACK_BTN alone
void uiDrawFocusRing(const UiRect &r, uint16_t color = TFT_CYAN);  // encoder focus marker

// ================= ENCODER FOCUS =================
// The physical encoder moves a focus over every button of a screen: turn = next /
// previous button, click = press it, long press = back (shortcut). Touch keeps
// pressing buttons directly. On screens whose items are a list (grids, settings,
// tiles), the header back button is one more stop: navBackState holds the state
// whose back button has the focus (-1: none), so a state change drops it.
extern volatile int navBackState;
inline bool navBackFocused() { return navBackState == (int)appState; }
void uiDrawPageButton(const UiRect &r, bool next, bool enabled);
void uiDrawSideArrow(int cx, int cy, bool right);           // prev/next hint over media
void uiDrawInfoLine(const char *text, int cy);              // small grey centred text
void uiDrawArrowButton(const UiRect &r, bool up, bool enabled);
void uiDrawSmallButton(const UiRect &r, const char *label, uint16_t bg, uint16_t fg);

// ================= JPEG DECODE — jpeg_view.cpp =================
// Fast JPEGDEC decode at the best native reduction + bilinear scale to exactly
// dstW x dstH (big-endian RGB565, ready for tft.pushImage / sprite buffers).
// No SPI access; thread-safe. dstStride = pixels per dst row (0 = dstW).
void jpegViewInit();                               // once at boot (allocateBuffers)
bool jpegDecodeScaled(const uint8_t *jpg, size_t len, uint16_t *dst, int dstW, int dstH, int dstStride = 0);
// Full-resolution decode into dst (at most maxPixels); w / h get the image size.
bool jpegDecodeFull(const uint8_t *jpg, size_t len, uint16_t *dst, size_t maxPixels, int &w, int &h);
// Boot-allocated SCREEN_W x SCREEN_H output buffer for the full-screen viewers
// (taskDisplay only: photo / video views, slideshow, playback).
uint16_t *jpegViewBuffer();

// ================= SOFTWARE EFFECTS — sw_effects.cpp =================
// Applies FX_SOFTWARE flags in place to a strip of `rows` rows starting at row y0
// of a w x fullH big-endian RGB565 image. No SPI, no allocation.
void swEffectApply(uint16_t *px, int w, int rows, int y0, int fullH, uint8_t flags);
void swEffectBenchmark(uint16_t *buf);   // DEBUG_PERF, at boot: times each effect
void swEffectInit();                     // once at boot (allocateBuffers): photo buffers
// Applies software effect `flags` to an HD photo JPEG: decode, effect, encode.
// On success *out points to the new JPEG (valid until the next call). No SPI.
// `stamp` (may be nullptr): date text burned into the corner (dateStampDraw).
bool swEffectPhoto(const uint8_t *jpg, size_t len, uint8_t flags, int sensorQuality,
                   const char *stamp, const uint8_t **out, size_t *outLen);

// ================= DATE STAMP — date_stamp.cpp =================
// Film-camera style date ("11 29 '26" or "29 11 '26", Settings > Date Format: orange 7-segment digits with a glow) in the
// bottom-right corner of a big-endian RGB565 image. Size scales with the width, so
// the preview (320 px) and the HD photo (1280 px) look the same. Digits, ' and -.
extern std::atomic<bool> dateStampOn;          // NVS cam/dstamp, VF bar DATE button
void dateStampDraw(uint16_t *px, int w, int h, const char *text);
// Text for the current time; false if the clock is not set (then `out` = "-- -- '--").
bool dateStampText(char *out, size_t n);

// ================= TOUCH — touch_input.cpp =================
// Touch is translated into the same InputEvents the encoder produces, so every
// screen works with either. Touching the viewfinder acts as the shutter button.
extern std::atomic<bool> touchShutterDown;  // finger held as a virtual shutter
void initTouch();                           // loads calibration, starts taskTouch
int  translateTouch(const InputEvent &ev, InputEvent *out, int maxOut);  // taskInput only
void runTouchCalibration();                 // blocking, called from taskInput

// ================= FUNCTION PROTOTYPES — gallery.cpp =================
void scanGalleryFiles(bool videosOnly);
void freeGalleryFiles();
// Copies entry `idx` of the gallery list (thread-safe). False if out of range.
bool galleryCopyPath(int idx, char *out, size_t n);
void galleryRemoveEntry(int idx);   // after deleting the file; adjusts galleryIndex
void drawGalleryTypeMenu();
void drawPhotoGrid();
void drawVideoGrid();
void drawGalleryPhotoView();
void drawGalleryVideoView();
size_t extractAVIFrame(File &aviFile, uint8_t *buf, size_t bufSize, int targetFrame);
void drawDeleteConfirm();
void playVideoOnTFT();
void drawGridCursor(int col, int row, uint16_t color);
void clearGridCursor(int col, int row);
void gridRefreshFocus();      // grid: redraw the header back button and the cell cursor
void mediaRefreshHeader();    // photo / video view: redraw the header (back focus)
void drawGalleryStatus(const char *msg, uint16_t color);  // takes spiMutex

// Gallery thumbnails (gallery.cpp), saved on the SD card in /.thumbs.
void thumbInit();                                  // once at boot (allocateBuffers)
void thumbRemoveFile(const char *path);            // after deleting a file (takes spiMutex)
// Saved thumbnail of `path` (THUMB_W x THUMB_H RGB565) if present and current. Takes spiMutex.
bool thumbReadFile(const char *path, uint16_t *out);
// Build and save the thumbnail of a just-saved photo (or of a video, from its
// frame 12). srcSize = saved file size. Takes spiMutex: call without holding it.
void thumbSaveFromJpeg(const char *path, const uint8_t *jpg, size_t len, uint32_t srcSize, bool isVideo = false);
void runSlideshow();

// ================= FUNCTION PROTOTYPES — settings.cpp =================
void loadCameraSettings();
void saveCameraSettings();
// Turns the panel (and the touch mapping) 180 degrees to match camSettings.screen_flip.
// Called at boot and when the setting is confirmed; the caller redraws the screen.
void applyScreenFlip();
extern std::atomic<bool> screenFlipped;   // orientation the panel currently has (touch reads it)
// withEffect = false: video, which is always recorded without the image effect.
void applySettings(sensor_t *s, bool withEffect = true);
void drawSettingsMenu();
void drawMenuMain();
// Settings > Date & Time editor. Blocking, called from taskInput (like the touch
// calibration). Returns true if the shutter was pressed and it exited to IDLE.
bool runClockEditor();

// ================= RTC — rtc.cpp (DS3231 on I2C, SCL shared with the shutter) =================
extern std::atomic<bool> rtcBusActive;   // I2C in use: taskInput ignores the shutter pin
// Once in setup(), before the tasks start: detects the DS3231 and, if it holds a
// valid time, sets the system clock from it.
void rtcInitAtBoot();
bool rtcPresent();
// Sets the system clock (wall-clock time as epoch seconds, TZ stays UTC) and, if
// the DS3231 is present, writes it there too. Returns false if the RTC write failed.
bool clockSet(time_t t);
// The system clock holds a real date (it was set from the RTC, the portal or Settings)
bool clockIsValid();
// Wall-clock date and time (month 1..12) to epoch seconds, TZ-independent
time_t clockMakeTime(int year, int month, int day, int hour, int minute, int second = 0);

// ================= FUNCTION PROTOTYPES — exif_writer.cpp =================
void buildExifBlock();
size_t getExifBlock(const uint8_t **out);

// ================= FUNCTION PROTOTYPES — qr_render.cpp =================
void drawWiFiQRScreen(IPAddress ip);

#endif // SHARED_H
