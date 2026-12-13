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
// SCREEN_W/H: the landscape resolution every screen is laid out for.
// UI_W/H: the camera preview size (QVGA), drawn 1:1 on the camera screens.
#define SCREEN_W          480
#define SCREEN_H          320
#define UI_W              320
#define UI_H              240

// Offset of the old centred 320x240 UI window. Only used to convert touch
// calibrations saved by earlier firmware (see touch_input.cpp).
#define UI_OFF_X          ((SCREEN_W - UI_W) / 2)
#define UI_OFF_Y          ((SCREEN_H - UI_H) / 2)

// ================= TFT CLASS =================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9488 _panel;
  lgfx::Bus_SPI _bus;
  // The XPT2046 touch is NOT driven through LovyanGFX: its SPI helper rewrites
  // the bus registers without restoring them, which broke SD writes (and
  // returned garbage touches) while recording. touch_input.cpp reads it with the
  // Arduino SPI driver, the same one the SD card uses.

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
    setPanel(&_panel);
  }

  // Initialise the panel, clear it, and set the landscape rotation (480x320).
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
    fillScreen(TFT_BLACK);
  }

  // Landscape the right way up (rotation 1) or turned 180 degrees (rotation 3),
  // for a panel mounted upside down. The panel does the turn (MADCTL), so drawing
  // costs the same either way.
  void setFlipped(bool flipped) {
    setRotation(flipped ? 3 : 1);
  }
};

#endif // DISPLAY_CONFIG_H
