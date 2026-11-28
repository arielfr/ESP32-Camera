#ifndef DISPLAY_CONFIG_H
#define DISPLAY_CONFIG_H

// ================= DISPLAY =================
// 3.5" ILI9488 320x480 SPI module (Hosyond / MSP3520 style) with XPT2046 resistive
// touch, used in landscape (480x320). The original 2.0" ST7789 build lives in the
// upstream repository (barkinsarikartal/ESP32-Camera); this fork targets the ILI9488 only.
//
// All panel-specific code lives in this file. The rest of the firmware only uses
// the `tft` object and the SCREEN_* / UI_* constants below.

#include <LovyanGFX.hpp>

#define DISPLAY_NAME      "ILI9488 3.5in"

// ================= TFT + TOUCH PINS =================
// TFT, touch and SD card share SPI2_HOST (SCK/MOSI/MISO). Every access must hold spiMutex.
#define TFT_CS            1
#define TFT_DC            2
#define TFT_SCK           7
#define TFT_MISO          8   // SD card and touch T_DO; the TFT never reads (see note below)
#define TFT_MOSI          9
// All 11 usable XIAO GPIOs are taken, so the touch controller's chip select
// reuses GPIO 3. The module's RESET pin is tied to 3.3 V instead and the panel
// is reset by software (SWRESET) in initDisplay().
#define TFT_RST           -1
#define TOUCH_CS          3   // XPT2046 T_CS. T_DIN/T_DO/T_CLK share MOSI/MISO/SCK. T_IRQ unused.

// ================= GEOMETRY =================
// SCREEN_W/H: the physical landscape resolution, used by the redesigned screens.
// UI_W/H: the legacy 320x240 canvas. It is also the camera preview size. Screens
// not yet redesigned are drawn in a UI_W x UI_H window centred on the panel
// (see setFullScreen / applyUiLayout).
#define SCREEN_W          480
#define SCREEN_H          320
#define UI_W              320
#define UI_H              240

// Top-left corner of the legacy UI window on the panel.
#define UI_OFF_X          ((SCREEN_W - UI_W) / 2)
#define UI_OFF_Y          ((SCREEN_H - UI_H) / 2)

// ================= TFT CLASS =================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9488 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Touch_XPT2046 _touch;

public:
  LGFX() {
    auto bcfg = _bus.config();
    bcfg.spi_host = SPI2_HOST;
    bcfg.spi_mode = 0;
    // ILI9488 is specified for much slower SPI; 40 MHz is the usual stable value.
    // Over SPI it only accepts 18-bit colour (3 bytes/pixel); LovyanGFX converts
    // RGB565 automatically, so full-frame pushes cost ~1.5x more bytes per pixel.
    bcfg.freq_write = 40000000;  // 40 MHz
    bcfg.pin_sclk = TFT_SCK;
    bcfg.pin_mosi = TFT_MOSI;
    bcfg.pin_miso = TFT_MISO;
    bcfg.pin_dc   = TFT_DC;
    _bus.config(bcfg);
    _panel.setBus(&_bus);

    auto pcfg = _panel.config();
    pcfg.pin_cs  = TFT_CS;
    pcfg.pin_rst = TFT_RST;
    pcfg.offset_x = 0;
    pcfg.offset_y = 0;
    pcfg.readable = false;     // never read back from the panel
    pcfg.bus_shared = true;    // SD card and touch share the SPI bus
    // IMPORTANT (hardware): do NOT wire the module's SDO(MISO) pin. The ILI9488
    // does not tri-state SDO when CS is high and would block the SD card.
    pcfg.panel_width  = 320;   // native portrait
    pcfg.panel_height = 480;
    pcfg.memory_width  = 320;
    pcfg.memory_height = 480;
    pcfg.invert    = false;    // flip if colours look inverted
    pcfg.rgb_order = false;    // flip if red and blue are swapped
    _panel.config(pcfg);

    // Resistive XPT2046 on the same SPI bus. The firmware reads raw values only
    // (getTouchRaw) and maps them with its own calibration, so x/y_min/max and
    // offset_rotation here do not matter.
    auto tcfg = _touch.config();
    tcfg.spi_host   = SPI2_HOST;
    tcfg.freq       = 1000000;   // XPT2046 max is ~2.5 MHz; 1 MHz is robust
    tcfg.pin_sclk   = TFT_SCK;
    tcfg.pin_mosi   = TFT_MOSI;
    tcfg.pin_miso   = TFT_MISO;
    tcfg.pin_cs     = TOUCH_CS;
    tcfg.pin_int    = -1;
    tcfg.bus_shared = true;
    _touch.config(tcfg);
    _panel.setTouch(&_touch);

    setPanel(&_panel);
  }

  // Initialise the panel, clear it, and set the landscape rotation.
  // Starts in the legacy 320x240 window (boot animation); taskDisplay then picks
  // the layout for each screen.
  void initDisplay() {
    init();
    // No reset line: after a soft reboot the panel keeps its old state, so issue
    // a software reset and run the init sequence again on a clean controller.
    startWrite();
    writeCommand(0x01);  // SWRESET
    endWrite();
    delay(150);
    init();
    setRotation(1);
    fillScreen(TFT_BLACK);   // clears the whole physical panel
    setFullScreen(false);
  }

  // Switch the drawable area between the whole panel (SCREEN_W x SCREEN_H) and
  // the centred UI_W x UI_H window used by screens not yet laid out for the big
  // panel. Coordinates and width()/height() follow the active area. Caller holds spiMutex.
  void setFullScreen(bool full) {
    auto pcfg = _panel.config();
    // Panel coordinates are native portrait: width <-> landscape height.
    if (full) {
      pcfg.panel_width  = pcfg.memory_width;
      pcfg.panel_height = pcfg.memory_height;
      pcfg.offset_x = 0;
      pcfg.offset_y = 0;
    } else {
      pcfg.panel_width  = UI_H;
      pcfg.panel_height = UI_W;
      pcfg.offset_x = (pcfg.memory_width  - UI_H) / 2;
      pcfg.offset_y = (pcfg.memory_height - UI_W) / 2;
    }
    _panel.config(pcfg);
    setRotation(1);          // recomputes offsets and logical size
  }
};

#endif // DISPLAY_CONFIG_H
