#ifndef DISPLAY_CONFIG_H
#define DISPLAY_CONFIG_H

// ================= DISPLAY SELECTION =================
// The display is chosen at build time via a PlatformIO environment, which
// defines exactly one of these macros (see platformio.ini):
//   pio run -e st7789   -> 2.0" ST7789VW 240x320 (original build)
//   pio run -e ili9488  -> 3.5" ILI9488 320x480 (Hosyond / MSP3520 style)
//
// All display-specific code lives in this file. The rest of the firmware only
// uses the `tft` object and the SCREEN_* / UI_* constants below.

#include <LovyanGFX.hpp>

#if defined(DISPLAY_ST7789) + defined(DISPLAY_ILI9488) != 1
  #error "Define exactly one display: -DDISPLAY_ST7789 or -DDISPLAY_ILI9488 (select a PlatformIO env)"
#endif

// ================= TFT PINS (shared by both displays) =================
// TFT and SD card share SPI2_HOST (SCK/MOSI/MISO). Every access must hold spiMutex.
#define TFT_CS            1
#define TFT_DC            2
#define TFT_SCK           7
#define TFT_MISO          8   // used by the SD card; the TFT never reads (see ILI9488 note)
#define TFT_MOSI          9

// ================= UI GEOMETRY =================
// The UI is laid out for a 320x240 landscape canvas (UI_W x UI_H).
// SCREEN_W/H is the physical landscape resolution of the panel.
#define UI_W              320
#define UI_H              240

#if defined(DISPLAY_ST7789)
  #define DISPLAY_NAME    "ST7789 2.0in"
  #define SCREEN_W        320
  #define SCREEN_H        240
  #define TFT_RST         3
  #define HAS_TOUCH       0
  #define TOUCH_CS        -1  // no touch panel on this module
#elif defined(DISPLAY_ILI9488)
  #define DISPLAY_NAME    "ILI9488 3.5in"
  #define SCREEN_W        480
  #define SCREEN_H        320
  // All 11 usable XIAO GPIOs are taken, so the touch controller's chip select
  // reuses GPIO 3. The module's RESET pin is tied to 3.3 V instead and the panel
  // is reset by software (SWRESET) in initDisplay().
  #define TFT_RST         -1
  #define HAS_TOUCH       1
  #define TOUCH_CS        3   // XPT2046 T_CS. T_DIN/T_DO/T_CLK share MOSI/MISO/SCK. T_IRQ unused.
#endif

// Top-left corner of the UI window on the physical panel (0,0 when they match).
#define UI_OFF_X          ((SCREEN_W - UI_W) / 2)
#define UI_OFF_Y          ((SCREEN_H - UI_H) / 2)

// ================= TFT CLASS =================
class LGFX : public lgfx::LGFX_Device {
#if defined(DISPLAY_ST7789)
  lgfx::Panel_ST7789 _panel;
#elif defined(DISPLAY_ILI9488)
  lgfx::Panel_ILI9488 _panel;
#endif
  lgfx::Bus_SPI _bus;
#if HAS_TOUCH
  lgfx::Touch_XPT2046 _touch;
#endif

public:
  LGFX() {
    auto bcfg = _bus.config();
    bcfg.spi_host = SPI2_HOST;
    bcfg.spi_mode = 0;
#if defined(DISPLAY_ST7789)
    bcfg.freq_write = 80000000;  // 80 MHz
#elif defined(DISPLAY_ILI9488)
    // ILI9488 is specified for much slower SPI; 40 MHz is the usual stable value.
    // Over SPI it only accepts 18-bit colour (3 bytes/pixel); LovyanGFX converts
    // RGB565 automatically, so full-frame pushes cost ~1.5x more bytes per pixel.
    bcfg.freq_write = 40000000;  // 40 MHz
#endif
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
    pcfg.bus_shared = true;    // SD card shares the SPI bus
#if defined(DISPLAY_ST7789)
    pcfg.panel_width  = 240;
    pcfg.panel_height = 320;
    pcfg.memory_width  = 240;
    pcfg.memory_height = 320;
    pcfg.invert    = true;
    pcfg.rgb_order = false;
#elif defined(DISPLAY_ILI9488)
    // IMPORTANT (hardware): do NOT wire the module's SDO(MISO) pin. The ILI9488
    // does not tri-state SDO when CS is high and would block the SD card.
    pcfg.panel_width  = 320;   // native portrait
    pcfg.panel_height = 480;
    pcfg.memory_width  = 320;
    pcfg.memory_height = 480;
    pcfg.invert    = false;    // flip if colours look inverted
    pcfg.rgb_order = false;    // flip if red and blue are swapped
#endif
    _panel.config(pcfg);

#if HAS_TOUCH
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
#endif

    setPanel(&_panel);
  }

  // Initialise the panel, clear it, and set the landscape rotation used by the UI.
  // On panels larger than the UI canvas, the drawable area is restricted to a
  // UI_W x UI_H window centred on the screen (black border around it), so the
  // existing 320x240 UI works unchanged. Coordinates (0,0) and tft.width()/height()
  // refer to that window.
  void initDisplay() {
    init();
#if TFT_RST < 0
    // No reset line: after a soft reboot the panel keeps its old state, so issue
    // a software reset and run the init sequence again on a clean controller.
    startWrite();
    writeCommand(0x01);  // SWRESET
    endWrite();
    delay(150);
    init();
#endif
    setRotation(1);
    fillScreen(TFT_BLACK);   // clears the whole physical panel
    setFullScreen(false);
  }

  // Switch the drawable area between the whole panel (SCREEN_W x SCREEN_H) and
  // the centred UI_W x UI_H window used by screens not yet laid out for the big
  // panel. Coordinates and width()/height() follow the active area. No-op when
  // the panel and the UI canvas are the same size. Caller holds spiMutex.
  void setFullScreen(bool full) {
#if (SCREEN_W != UI_W) || (SCREEN_H != UI_H)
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
#else
    (void)full;
#endif
  }
};

#endif // DISPLAY_CONFIG_H
