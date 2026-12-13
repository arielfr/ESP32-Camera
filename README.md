# XIAO ESP32-S3 Sense Retro Camera

A compact retro-styled digital camera built on the Seeed Studio XIAO ESP32-S3 Sense. Captures high-resolution photos and MJPEG/PCM audio video, with a live viewfinder on a 3.5" ILI9488 touch display (480×320). Features a menu system driven by the rotary encoder and/or the touch screen, with on-device gallery (including video thumbnail previews), camera settings, self-timer countdown, timelapse mode, photo slideshow, and a tabbed wireless file manager. Modular codebase with a multi-task FreeRTOS architecture for robust, concurrent operation.

---

## Features

- **High-Resolution Photo Capture** — HD JPEG images (1280×720) saved to SD card
- **Video Recording with Audio** — MJPEG video at 480×320, 10 FPS, with 16 kHz mono PCM audio via the built-in PDM microphone, saved as `.avi`
- **Live Viewfinder** — Real-time 320×240 RGB565 camera preview (~14.8 FPS) next to a column of touch buttons (shutter, MENU) on the 480×320 TFT
- **Main Menu** — Touch / encoder main menu with Gallery, WiFi Transfer, Camera Settings, Timelapse and Slideshow (the header back button returns to the viewfinder)
- **Camera Settings** — On-device configuration of 17 parameters (brightness, contrast, saturation, AE level, white balance, mirror, flip, photo quality, timelapse interval, recording duration limit, date & time, date stamp format, file counter reset, slideshow interval, WiFi reset, screen flip, touch calibration) with NVS persistence; the image effect and the self-timer are set from the viewfinder
- **Self-Timer** — Configurable countdown (3 / 5 / 10 s) before photo capture; large digit on TFT (red in the last second); cancel anytime with the shutter or a tap
- **Timelapse Mode** — Periodic HD photo capture at configurable intervals (5s–10min); TFT shows countdown, photo count, elapsed time; pause/resume/stop via touch or encoder
- **Slideshow Mode** — Auto-advance full-screen photo slideshow from the main menu; configurable interval (3 / 5 / 10 s); pause/resume (tap or encoder click), swipe for next/previous, exit with the back button or encoder long press, emergency exit (shutter)
- **Recording Duration Limit** — Configurable auto-stop for video recording (30 s–15 min, or off; recordings always stop at ~15 min)
- **Date Stamp** — Optional film-camera style date (orange 7-segment digits) burned into the corner of each photo, toggled with the viewfinder's DATE button
- **Real-Time Clock** — A DS3231 module with a coin cell keeps the date and time while the camera is off, so photos always get the right EXIF date. Set it from **Settings → Date & Time** or by opening the WiFi portal
- **FPS Counter & SD Status** — Frame rate and SD card health in the viewfinder's button column
- **WiFi File Server** — AP mode with a tabbed HTML file manager (Photos / Videos tabs with file count badges, sorted newest-first); download with browser progress bar, preview, delete individual files, **bulk-select and delete multiple files**, or **delete all** photos/videos in one tap; video thumbnail support; **two QR codes** on the TFT: one joins the network, the other opens the portal; configurable network name and password from the portal; a **Files** tab to browse the whole card and delete files and folders; clock sync from the browser for EXIF dates; **firmware updates over WiFi** from the portal or from PlatformIO
- **On-Device Gallery** — Browse photos and videos in a **4×3 thumbnail grid** (12 items per page); tap (or encoder click) to open a detail view; video thumbnails show a play icon overlay; Prev / Next buttons and a page indicator
- **Silent Video Playback** — Plays AVI recordings on the TFT by parsing MOVI JPEG chunks; frame timing derived from the AVI header's `microSecPerFrame` for accurate real-time speed; pause/resume/stop by touch or encoder
- **File Deletion** — Delete photos and videos directly from the device with a confirmation dialog
- **Touch + Encoder** — Every screen works with the resistive touch panel (finger-sized buttons, swipes, 4-point calibration stored in NVS) and with the rotary encoder
- **Reliable AVI Encoding** — Accurate `idx1` index table built from actual chunk write order (written in 8 KB batches); recording stops automatically before the index tables fill up (~15 min); `endAVI()` safely handles SD removal mid-recording
- **A/V Synchronisation** — variable-size audio chunks (no padding) and a video rate derived from the audio duration, so audio and video always last the same
- **Atomic Multi-Core Synchronisation** — `std::atomic<int>` for all inter-core display-buffer state, preventing SMP data races
- **PSRAM Efficiency** — Separate `DISP_BUF_SIZE` (160 KB) and `REC_BUF_SIZE` (80 KB) buffer pools save 240 KB PSRAM; AVI metadata arrays allocated once at boot and `memset` per session

---

## Hardware

| Component | Part |
|---|---|
| Microcontroller | Seeed Studio XIAO ESP32-S3 Sense (OV2640 camera, PDM microphone and microSD slot on the expansion board) |
| Display | 3.5" TFT LCD, ILI9488, 320×480 native (used in landscape, 480×320), SPI, with XPT2046 resistive touch (Hosyond / MSP3520 style, 14-pin module) |
| Rotary encoder | KY-040 module (an EC11 with push button on a small board with pull-ups). A bare EC11 also works |
| Shutter button | 1× tactile button |
| Real-time clock | DS3231 module (e.g. ZS-042) with a CR2032 coin cell. Optional: without it the clock is lost at power-off |
| Storage | microSD card, FAT32 formatted, in the XIAO Sense slot |
| Power | 3.7 V LiPo cell (103450, 2500 mAh, with its own protection board), a TP4056 USB-C charger module with protection and a slide switch (SS-12F15). USB-C on the XIAO also works |

---

## Wiring

This is the single reference for all connections. The original 2.0" ST7789 build was removed from this fork; it lives in the upstream repository ([barkinsarikartal/ESP32-Camera](https://github.com/barkinsarikartal/ESP32-Camera)). Display-specific code is all in `src/display_config.h`; pins are defined in `src/display_config.h` (TFT, touch) and `src/shared.h` (everything else).

The **XIAO label** is what is printed on the board; the GPIO number is what the firmware uses.

![Wiring diagram](images/wiring.svg)

Pin usage at a glance: all 11 XIAO pins are used. The only pads on the board that need soldering are the battery pads on the back (see [Battery](#battery-lipo--tp4056-charger)).

| XIAO label | GPIO | Used by |
|---|---|---|
| D0 | 1 | TFT CS |
| D1 | 2 | TFT DC |
| D2 | 3 | Touch CS |
| D3 | 4 | DS3231 SDA |
| D4 | 5 | Shutter button **and** DS3231 SCL (shared) |
| D5 | 6 | Encoder A |
| D6 | 43 | Encoder B |
| D7 | 44 | Encoder push button |
| D8 | 7 | SPI SCK (TFT, touch, SD) |
| D9 | 8 | SPI MISO (touch, SD) |
| D10 | 9 | SPI MOSI (TFT, touch, SD) |

### TFT (ILI9488 module)

| Module pin | XIAO label | GPIO | Note |
|---|---|---|---|
| VCC | 3V3 | - | Power the module from 3.3 V (see power notes below) |
| GND | GND | - | |
| CS | D0 | 1 | |
| DC / RS | D1 | 2 | |
| RESET | 3V3 | - | Tied to 3.3 V: the panel is reset by software at boot |
| SDI (MOSI) | D10 | 9 | Shared with touch and SD |
| SCK | D8 | 7 | Shared with touch and SD |
| LED (backlight) | 3V3 | - | Always on |
| SDO (MISO) | **not connected** | - | **Leave it open.** The ILI9488 does not release this line and would block the SD card |

### Touch (XPT2046, same module)

| Module pin | XIAO label | GPIO | Note |
|---|---|---|---|
| T_CS | D2 | 3 | |
| T_CLK | D8 | 7 | Shared with the TFT SCK |
| T_DIN | D10 | 9 | Shared with the TFT MOSI |
| T_DO | D9 | 8 | Shared MISO (together with the SD card) |
| T_IRQ | not connected | - | The touch is polled |

The module's own SD slot (`SD_*` pins) is **not connected**: photos and videos go to the XIAO Sense microSD slot.

### Buttons and encoder

| Part | Connection | XIAO label | GPIO |
|---|---|---|---|
| Shutter button | one leg to the pin, the other to GND | D4 | 5 |
| Encoder (KY-040) CLK | | D5 | 6 |
| Encoder (KY-040) DT | | D6 | 43 |
| Encoder (KY-040) SW | push button | D7 | 44 |
| Encoder (KY-040) `+` | **3V3, never 5 V** | 3V3 | - |
| Encoder (KY-040) GND | | GND | - |

- **KY-040 `+` goes to 3V3:** it powers the module's pull-up resistors on CLK and DT. On 5 V they would put 5 V into the ESP32 pins, which only take 3.3 V.
- If turning the knob moves the selection the wrong way, swap the CLK and DT wires (no code change).
- The module's GND pin is both the encoder common and the other side of the push button.
- **Bare EC11 instead of the module:** A → D5, B → D6, C (middle pin) → GND, one push-button pin → D7 and the other → GND. Nothing goes to 3V3.
- The firmware enables internal pull-ups on the encoder and shutter pins, so no external resistors are needed (with the KY-040 they are in parallel with the module's, which is fine). It counts one step per detent, at the rest position where both CLK and DT are high, which is how the KY-040 rests.

### Real-time clock (DS3231 module, optional)

| Module pin | XIAO label | GPIO | Note |
|---|---|---|---|
| VCC | 3V3 | - | |
| GND | GND | - | |
| SDA | D3 | 4 | |
| SCL | D4 | 5 | **Same pin as the shutter button:** solder both to D4 |
| 32K, SQW | not connected | - | |

- **Why SCL shares the shutter pin:** there are no free pins left. The I²C bus is only used for a few milliseconds at boot and when the clock is set, and the firmware ignores the shutter meanwhile. Pressing the shutter only pulls SCL low, which the DS3231 ignores (it only listens after an I²C START, which needs SDA to change), so the button can never change the time.
- The module already has the I²C pull-up resistors; nothing else is needed.
- **ZS-042 modules have a coin-cell charging circuit** (a 200 Ω resistor marked `201` next to a diode). At 3.3 V it barely charges, but a normal CR2032 is not rechargeable: remove that resistor to be safe, or use an LIR2032.
- The module's power LED only draws current while the camera is on; removing it is optional.
- The EEPROM on the module (AT24C32, address 0x57) is not used.
- Without the module everything works, but the clock is lost when the camera is powered off.

### Battery (LiPo + TP4056 charger)

The battery doesn't use any GPIO. The TP4056 charges it through its own USB-C port (the one on the case's left wall). The switch is between the charger and the XIAO, so the battery charges with the camera off.

| From | To | Notes |
|---|---|---|
| Battery `+` (red) | TP4056 `B+` | |
| Battery `−` (black) | TP4056 `B−` | |
| TP4056 `OUT+` | Switch, middle pin | |
| Switch, one outer pin | XIAO `BAT+` pad | The other outer pin is not connected |
| TP4056 `OUT−` | XIAO `BAT−` pad | **`OUT−`, not `B−`** |
| TP4056 `IN+` / `IN−` | not connected | Only for an external 5 V input; its USB-C is wired to them |

- **XIAO battery pads:** `BAT+` and `BAT−` are on the back of the XIAO, marked on the silkscreen. Check the polarity before you solder: a reversed battery destroys the board. They are small SMD pads, so tin the wire first and use little heat. If the Sense board gets in the way, unplug it (it's a press-fit connector). Never use the XIAO's `5V` pin for the battery.
- **Why `OUT−` and not `B−`:** on TP4056 modules with protection, the protection chip (DW01 + MOSFET) switches the negative side between `B−` and `OUT−`. If you take the ground from `B−`, nothing cuts the camera off when the battery is flat.
- **Charging:** plug a USB-C cable into the TP4056. Its red LED is on while charging and turns blue/green when the battery is full (about 2.5–3 h for 2500 mAh at 1 A). Charge with the switch **off**: with the camera on, its current confuses the end-of-charge detection.
- **The XIAO's own USB-C** (for flashing and the serial monitor) works with the switch either way. With the switch on, the XIAO's built-in charger also charges the battery slowly (~100 mA). Don't plug in both USB-C cables with the switch on.
- **No battery level on screen:** reading the voltage would need a free ADC pin, and there are none left.

### Built into the XIAO ESP32-S3 Sense (no wiring)

| Part | Pins |
|---|---|
| microSD slot | CS = GPIO 21; SCK / MOSI / MISO shared with the TFT and touch (GPIO 7 / 9 / 8) |
| PDM microphone | CLK = GPIO 42, DATA = GPIO 41 |
| OV2640 camera | Connector on the expansion board (pins in `src/shared.h`) |

TFT, touch and SD share one SPI bus (`SPI2_HOST`), so every access in the firmware goes through `spiMutex`.

### Power notes

- When the board runs from the battery connector, the XIAO's 5 V pin is disabled. Power the **TFT VCC and LED from 3V3** so the display works on battery too.
- If the panel does not light up on 3.3 V, check the module's **J1** jumper: bridge it to bypass the on-board regulator. Only do this if needed; the tested module worked from 3.3 V without it.
- The original build was soldered on perfboard and powered by a 3.7 V 18650 Li-ion cell. The display, touch, SD, encoder and shutter of this fork were tested over USB; the battery wiring above isn't tested yet.

---

## 3D Printable Parts

Models, their parameters and the component dimensions used to design them are documented in [`models/README.md`](models/README.md) (in Spanish). The case of the original 2.0" ST7789 build was removed from this fork; it lives in the upstream repository. The case (140 × 61 × 51, wider than the display, with the encoder knob and the shutter on top like a film camera; rounded, with a knurled front panel) is designed but not test-printed yet.

### Case for the 3.5" display (not test-printed yet)

Two halves that share an outline ([`case_common.scad`](models/case_common.scad)): the back (a bezel the width of the case, with the display in the middle and a blind band on each side) and the front. Seen from the back, the rotary encoder's knob is on the top left and the shutter button on the top right.

| File | Description |
|---|---|
| [`tft35_bezel.scad`](models/tft35_bezel.scad) | Back (OpenSCAD source): display window, bosses with M3 heat-set inserts for the display (M3 × 6 screws), case screw tubes in the blind bands, 18 mm of room behind the display so its pin header clears the perfboard, and a lip that fits a rebate on the front |
| [`tft35_bezel.stl`](models/tft35_bezel.stl) | Exported with the default parameters |
| [`camera_front.scad`](models/camera_front.scad) | Front (OpenSCAD source): a round hole for the lens mount, corners for the XIAO, a slot and two M2 holes for the power switch and an opening for the TP4056's USB-C on the left wall, three posts for a 70 × 50 perfboard behind the XIAO (where everything is wired; M2 screws), holders for the battery and the DS3231 (ribs; fix them with foam tape), a snap-in pocket for the TP4056, a hole for the KY-040 encoder (it hangs from the top by its M7 nut), a holder for the 6 × 6 shutter switch, and posts with inserts for the case screws. `-D 'part="layout"'` previews everything in place |
| [`camera_front.stl`](models/camera_front.stl) | Exported with the default parameters; the XIAO and camera dimensions come from Seeed's official 3D model (not yet checked with calipers) |
| [`camera_mount.stl`](models/camera_mount.stl) | Lens mount: a low lens ring (concentric grooves, lens slightly sunk) with the camera module pocket behind it; it goes into the front's round hole from behind and can be printed in another colour |
| [`shutter_cap.stl`](models/shutter_cap.stl) | Shutter button: goes through the top over the 6 × 6 tactile switch |
| [`shutter_disc.stl`](models/shutter_disc.stl) | Disc under the shutter button: slides in from the back over the switch and the button's two pins are glued into it (CA), so the button cannot come out |
| [`lens_trim.stl`](models/lens_trim.stl) | Knurled trim ring glued round the lens |
| [`encoder_knob.stl`](models/encoder_knob.stl) | Low knurled knob (11 mm above the top) for the encoder's D shaft cut to 6.5 mm, with a skirt that hides the nut |

**Assembly:** 4× M3 heat-set inserts (4 mm long, 4.0 mm hole) in the front's posts and 4× M3 × 30 countersunk screws (ISO 10642 / DIN 7991) from the back, through the bezel's blind bands. The bezel's lip fits a rebate on the front's rim so the parts self-align. Measure your modules (see [`models/README.md`](models/README.md)) and adjust the parameters before printing.

### Community parts

| Part | Link |
|---|---|
| XIAO ESP32-S3 Sense case | [Printables #681623](https://www.printables.com/model/681623-xiao-sense-case-seeed-studio-xiao-esp32s3-sense-ca) |
| Shutter Button Assembly (18 mm cap for 6 mm push button) | [MakerWorld #628744](https://makerworld.com/tr/models/628744-18mm-button-assembly-for-6mm-push-buttons) |
| EC11 Encoder Knob (split shaft) | [MakerWorld #2430821](https://makerworld.com/tr/models/2430821-ec11-encoder-knob-split-shaft) |

---|---|
| Shutter Button Assembly (18 mm cap for 6 mm push button) | [MakerWorld #628744](https://makerworld.com/tr/models/628744-18mm-button-assembly-for-6mm-push-buttons) |
| EC11 Encoder Knob (split shaft) | [MakerWorld #2430821](https://makerworld.com/tr/models/2430821-ec11-encoder-knob-split-shaft) |

---

## Installation & Setup

The project is built with PlatformIO using the **pioarduino** platform (Arduino-ESP32 4.x on ESP-IDF 6.x). Library and platform versions are pinned in `platformio.ini`.

1. Install **Visual Studio Code** with the **pioarduino IDE** extension (do not install the official PlatformIO IDE extension at the same time; they conflict)
2. Clone / open this folder in VS Code
3. The only environment is `ili9488` (selected by default)
4. **Build:** `pio run -e ili9488`
5. **Upload:** connect the XIAO via USB-C, then `pio run -e ili9488 -t upload`
6. **Monitor:** `pio device monitor -b 115200` (serial monitor at **115200 baud**)
7. **Later updates can go over WiFi**, without the USB cable: see [Firmware update over WiFi](#firmware-update-over-wifi). The first flash has to be over USB.

The Arduino IDE is not supported: the build depends on the pinned platform, library versions and compiler flags in `platformio.ini`.

On first use, calibrate the touch panel: hold **MENU** for 3 s on the viewfinder (or **Settings → Touch Calib**) and tap the centre of the four crosses. Until then a rough default mapping is used.

---

## Usage

Every screen works with both the touch panel and the rotary encoder. Buttons are finger-sized.

**Encoder:** turning moves a **focus** over the buttons of the screen, including the **<** back button; the focused button is outlined or filled in cyan. **Click** presses it. A button that holds a value (FX, a setting, a date field) enters edit mode on click: it turns yellow, turning changes the value and another click leaves it. **Long press** (> 0.5 s) is a shortcut for back on every screen. On lists (grids, settings, tiles) **<** sits between the last item and the first, so it can be reached from either end.

### General touch controls
- **Back:** the **<** button at the top-left of every menu screen, or a **long press** (hold > 0.6 s) anywhere.
- **Swipe** left / right: previous / next page or photo. Swipe up / down scrolls the settings list.
- **Touch calibration:** see Installation & Setup. Calibration is stored in NVS.
- The **shutter button** (physical) exits any menu or gallery screen immediately (emergency exit to the viewfinder); a long press there exits and starts recording.

### Viewfinder
- The 320×240 live preview is on the left. The column on the right shows FPS, SD status with the card size (`SD 64GB` / `NO SD` / `SD FULL`), plus the round **shutter** button and the **MENU** button.
- Above the preview: **photos left** on the card on the left (estimated from the free space, the current Photo Quality and the card's cluster size; orange below 20) and **video time left** on the right, after a red dot (from the bitrate of the last recording, ~135 KB/s before the first one; orange below 5 min).
- Below the preview: **GRID** toggles a rule-of-thirds overlay, **TMR** cycles the self-timer (Off, 3, 5, 10 s; it shows "TMR" when off and the seconds when on), **DATE** toggles the date stamp (see below) and the last button cycles the image effect (it shows "FX: None" when off and the effect name when on). Sensor effects: None, Neg, Gray, Sepia. Software effects: Vignette, Grain, Pixel, Old (sepia + vignette + grain), Scanlines, Light Leak and GB Camera (1-bit ordered dither). Effects apply to the preview and photos; videos are always recorded without them. A photo with a software effect takes ~3–8 s more to save (it is decoded, processed and re-encoded) and is several times bigger (up to ~500 KB). All four are remembered. Their tap zones reach a little into the bottom of the preview.
- **Date stamp (DATE):** burns the date into the bottom-right corner of each photo, like 90s film cameras: orange slanted 7-segment digits with a soft glow, as month, day and two-digit year (`11 29 '26`), or day first with **Settings → Date Format** (`29 11 '26`). The preview shows it where it will appear. It needs the clock to be set (DS3231, **Settings → Date & Time** or the portal): until then the preview shows `-- -- '--` and photos are saved without it. Like a software effect, the photo is decoded, stamped and re-encoded, so it takes ~3–5 s more to save and is bigger. Timelapse photos are never stamped.
- Touching the rest of the preview does nothing, so photos are never taken by accident.
- **Encoder:** turning moves the focus over **GRID**, **TMR**, **DATE**, **FX** and **MENU** (the shutter has its own button). Click presses the focused one. On **FX**, click enters edit mode (yellow): turn to change the effect, click again to leave. The focus starts on MENU, so a click opens the menu.
- **Hold MENU for 3 s** = start touch calibration.

### Taking a Photo
- **Short press** (< 1 s) of the shutter button, or **tap** the on-screen shutter
- The camera switches to HD mode, captures and saves `/hd_pic_N.jpg` (with an EXIF block: make, model, software, date)
- The screen shows "HOLD ON..." then "PIC SAVED #N"
- The gallery thumbnail is generated right after saving

### Recording Video
- **Long press** (> 1 s) of the shutter button, or **hold** the on-screen shutter for 1 s, to start
- Records MJPEG (480×320) + PCM audio to `/vid_N.avi`, paced at 10 FPS
- While recording, the preview shrinks to 240×160 and is refreshed for 1 of every 3 frames so the SD card gets the shared SPI bus. The elapsed time (HH:MM:SS) with a blinking red dot shows under the preview, the on-screen shutter becomes a red stop square, and MENU is inactive
- **Press the shutter again** (or tap the red square) to stop; minimum 2 s of recording. The screen then shows "VIDEO SAVED #N"

### SD Card Status
- **Green dot** (viewfinder column) = SD ready
- **Red dot** = card missing, full, or error
- Recording auto-stops if the card is removed or full
- Without a card, the camera retries mounting it less and less often (3 s up to every 15 s) so the viewfinder stays smooth; trying to take a photo, record or open a screen that needs the card retries right away
- **Interrupted videos are repaired:** if the power or the card goes while recording, the clip is fixed the next time the card is mounted (header and index rebuilt from what reached the card; the file is committed about once a second, so at most ~1 s is lost). Recording is blocked while that runs ("FIXING LAST VIDEO")

### Main Menu
- Five tiles: **Gallery**, **WiFi Transfer**, **Settings**, **Timelapse**, **Slideshow**. Tap a tile, or turn the encoder to highlight and click.
- Gallery, WiFi Transfer, Timelapse and Slideshow need an SD card ("SD REQUIRED!" otherwise); Settings does not.
- The header **<** button (or long press) returns to the viewfinder.

### Gallery (Photos & Videos)
- **Gallery** opens a selector with two large tiles: **Photos** and **Videos**.
- **Grid (4×3 thumbnails per page):** tap a thumbnail to open it. **Prev / Next** buttons (or a horizontal swipe) change page; the footer shows "page / pages". With the encoder, turning moves the cursor and rolls over to the next / previous page; click opens the item. Turning past the last item or before the first one moves the focus to **<**.
- **Photo view:** header shows "n / N", the photo is scaled below it, and the footer shows file name and size. Tap the left / right side or swipe for previous / next (encoder: turn). **Delete** in the header (encoder: click) opens the confirmation. **<** or long press returns to the grid; with the encoder, turning back past the first photo moves the focus to **<** (click it to return).
- **Video view:** same layout, with a play button on the thumbnail. Tap the centre (encoder: click) to play. **Delete** in the header deletes the video (touch only; the encoder click plays).
- **Video playback:** silent (the audio is in the file but is not played on the device), for a quick review; watch it on a phone or computer for full quality. It plays at real speed: frames that cannot be decoded in time are skipped (about 4 of the 10 frames per second are shown). The right column shows time and frame counter, a pause / play button and **STOP**. Tap elsewhere to pause / resume; **STOP**, **<** or long press stops and returns to the video view. Encoder: turn moves the focus between pause / play and **STOP**, click presses it.
- **Delete confirmation:** large **Cancel** and **Delete** buttons (encoder: turn to choose **Cancel**, **Delete** or **<**, click to confirm, long press cancels). After deleting you return to the grid.
- Thumbnails are cached on the SD card in a hidden `/.thumbs` folder (about 13 KB per file, rebuilt automatically, safe to delete) so the grid opens quickly.

### Camera Settings
- Select **Settings** from the main menu. The list shows 4 rows at a time; use the **▲ / ▼** buttons or swipe up / down to scroll a page (encoder: turn; past the last row or before the first one the focus goes to **<**, and a click there saves and returns to the menu).
- **Tap a row** (encoder: click) to edit it. The row turns yellow with large **−** / **+** buttons (encoder: turn). **OK** in the header, a tap on the row name, or an encoder click confirms and saves to NVS. **<** or a long press cancels the edit and restores the saved value.
- Leaving the list with **<** or a long press (when not editing) saves and returns to the main menu.
- The 17 settings, in screen order: Brightness, Contrast, Saturation, AE Level, White Balance, H Mirror, V Flip, Photo Quality, TL Interval, Rec Limit, Date & Time, Date Format, Reset Counter, Slide Interval, Reset WiFi, Screen Flip, Touch Calib (Effect and Self Timer are the FX and TMR buttons of the viewfinder)
- **Photo Quality:** Normal / High / Best (default Best). Applies to every photo (shutter and timelapse). Measured HD photo sizes: Normal ~30 KB, High ~37 KB, Best ~59 KB, all saved in ~0.15 s. Video uses a fixed JPEG quality (12).
- **TL Interval:** 5, 10, 15, 30 s, 1, 2, 5, 10 min. **Rec Limit:** off, 30 s, 1, 2, 5, 10, 15 min (even when off, a recording stops by itself at ~15 min, when the AVI index tables are full). **Slide Interval:** 3, 5, 10 s.
- **Reset Counter:** resets the photo and video file counters in NVS to 0, with a two-step confirm (No / YES). Afterwards a warning screen reminds you to back up your files via WiFi and delete them from the SD card before capturing new ones (the camera skips existing filenames automatically, but the gallery order will be wrong until the SD is clean).
- **Reset WiFi:** restores the default network (`ESP32-Camera`, open), with the same No / YES confirm.
- **Date & Time:** the row shows the current date and time ("Not set" if it was never set). Tap it (encoder: click) to open the editor: day / month / year and hour : minute. Tap a field and use **−** / **+**, then **OK** in the header to save (seconds start at 0). With the encoder: turn moves the focus over the fields, **OK** and **<**; click on a field to edit it (turn changes it, click again to leave), click **OK** to save or **<** to cancel. **<**, a long press or the shutter cancels. The time is saved in the DS3231; without the module it lasts until power-off.
- **Date Format:** order of the date stamp: **MM DD** (month first, `11 29 '26`, the default, like 90s cameras) or **DD MM** (day first, `29 11 '26`). The year always goes last, as two digits.
- **Screen Flip:** turns the whole display 180 degrees, for a panel mounted upside down in the case. **On** by default, as the case mounts it. It changes when you confirm it (OK or encoder click), and the touch turns with it, so the calibration stays valid either way.
- **Touch Calib:** starts the four-point calibration immediately. Cancel with a long encoder press; it also times out after 20 s without a touch.

### Self-Timer
- Tap **TMR** under the viewfinder: Off → 3 s → 5 s → 10 s (default: Off; remembered)
- Press the shutter (or tap the on-screen shutter): the screen shows a large countdown digit (red in the last second)
- **Tap anywhere or press the shutter** to cancel
- At 0 the screen shows "CLICK!" and the photo is taken through the normal HD capture path

### Timelapse Mode
- Select **Timelapse** from the main menu (requires SD card)
- The camera switches to HD mode and captures a photo at each configured interval
- The screen shows the countdown to the next capture, photo count, interval and elapsed time, with **Pause / Resume** and **Stop** buttons
- Encoder: turn moves the focus over **Pause**, **Stop** and **<**, click presses it; long press, **Stop**, **<** or the shutter button stops and **returns to the main menu**

### Slideshow Mode
- Select **Slideshow** from the main menu (requires SD card with at least one photo)
- Photos cycle full-screen at the configured interval (Settings → Slide Interval: 3 / 5 / 10 s); the top-right shows "n / N" and the footer the file name
- **Tap or encoder click** = pause / resume (a pause icon appears). **Swipe** left / right or **encoder turn** = next / previous photo. Turning back past the first photo shows **<** with the focus (click = exit; turning forward hides it again)
- **<** or encoder long press = exit to the main menu
- **Shutter short press** = exit to the viewfinder; **shutter long press** = exit and start recording

### WiFi File Manager
- Select **WiFi Transfer** from the main menu (requires SD card)
- The screen shows **two QR codes** side by side:
  1. **Join network:** a `WIFI:` QR code. iOS and Android offer a one-tap "Connect to WiFi" prompt, no password typing needed. The network name and password (or "Open network, no password") are written under it.
  2. **Open portal:** a QR code that opens the portal, with its friendly address, `camera.local`, written below it.
- By default the network is `ESP32-Camera`, an **open network** (no password). **PC/laptop users** can also connect manually.
- Browse to `http://camera.local` (announced by mDNS; if your device doesn't resolve `.local` names, use `http://192.168.4.1`, which the QR code also opens): a tabbed interface with **Photos** and **Videos** tabs, each sorted **newest-first** with file count badges
- Both photos and videos show thumbnail previews; video thumbnails come from the frame ~1.2 s into the clip
- Downloads include a `Content-Length` header so the browser shows a progress bar
- **Bulk delete:** tap **☑ Select**, check individual files, then **Delete Selected (N)** with a single confirmation
- **Delete all:** tap **⚠ Delete All** to remove every file in the current tab with one confirmation
- **WiFi settings** (collapsible section at the bottom of the page): change the network name (1–32 characters) and set a password (8–63 characters, or empty for an open network). They are saved in NVS; after saving, the network restarts and you have to reconnect. **Settings → Reset WiFi** on the camera restores the defaults
- **Clock sync:** opening the page sends the phone/PC time to the camera and saves it in the DS3231 (if fitted), so it also keeps the clock up to date. Photos get that date in EXIF and files get it as their modification time. If the clock was never set, EXIF uses the firmware build date
- **Files tab:** a file explorer for the whole card, folder by folder: every file and folder (including hidden ones such as `/.thumbs`), with size and date. Tap a folder to open it; the path at the top and **⬆ Up** go back. Download any file, or tick several (or **All**) and **Delete selected**. A folder is deleted with everything in it: the camera first counts what it holds and the confirmation says how many files go with it. Large folders are deleted in the background and the page shows the progress. Lists show up to 1000 entries per folder
- The Photos / Videos routes only accept root-level `.jpg` / `.avi` file names; the Files tab accepts any path on the card (no `..`)
- Exit with the header **<** button (encoder click or long press). You return to the main menu. The touch panel ignores other taps here so a stray touch does not drop the connection.

### Firmware update over WiFi
Open **WiFi Transfer** on the camera and join its network. There are two ways to install a new firmware:

- **From the portal:** build it (`pio run -e ili9488`), open `http://camera.local`, expand **Firmware update** at the bottom, choose `.pio/build/ili9488/firmware.bin` and tap **Install**. This works from a phone too, if the file is on it.
- **From PlatformIO,** with the computer on the camera's network:
  ```bash
  pio run -e ili9488 -t upload --upload-port camera.local
  ```
  PlatformIO switches to network upload (espota) by itself when the port is a `.local` name or an IP (`192.168.4.1` if `.local` doesn't resolve). The computer has to accept incoming connections from the camera: if the macOS firewall asks, allow Python.

While it installs, the camera shows a progress bar and can't leave the WiFi screen. When it finishes it restarts into the new firmware and starts on the viewfinder (open WiFi Transfer again for another update). The new firmware goes into the second app slot of the flash and is checked before the camera switches to it, so a failed or interrupted upload keeps the current one. A firmware that is installed fine but doesn't start can only be fixed over USB.

**Security:** anyone on the camera's network can install a firmware while WiFi Transfer is open. The network is open by default: set a password in **WiFi settings** to restrict it.

---

## Source Code Structure

| File | Responsibility |
|---|---|
| `shared.h` | Common includes, defines, structs, enums, layout constants and rectangles, extern declarations, prototypes |
| `display_config.h` | ILI9488: TFT and touch pins, LGFX class, screen geometry (480×320), `initDisplay()` |
| `ui_widgets.cpp` | Shared UI drawing: header with back button, tiles, small buttons, arrows, info line |
| `touch_input.cpp` | Touch (XPT2046): polling task, gestures, mapping to encoder events per screen, calibration |
| `main.cpp` | setup/loop, FreeRTOS tasks (capture, display, recorder, input, SD monitor), ISRs, camera/mic init, photo, timelapse, self-timer |
| `avi_writer.cpp` | AVI file creation: startAVI, writeAVIFrameFromBuf, writeAVIAudioChunk, endAVI |
| `wifi_server.cpp` | WiFi AP (credentials in NVS) + async web server with tabbed HTML file manager, WiFi settings and clock sync |
| `gallery.cpp` | On-device gallery: photo/video browsing, thumbnails, AVI frame extraction, video playback, slideshow |
| `settings.cpp` | Camera settings: NVS load/save, applySettings, settings & main menu UI, Date & Time editor |
| `rtc.cpp` | DS3231 real-time clock on I²C (SCL shared with the shutter): sets the system clock at boot, saved when the clock is set |
| `qr_render.cpp` | WiFi pairing screen: two QR codes (join network, open portal) and their text |
| `exif_writer.cpp` | EXIF APP1 block built at boot and injected into every JPEG (date patched from the system clock when set) |

---

## Technical Details

### Recording Configuration

| Setting | Live Preview | Photo | Video |
|---|---|---|---|
| Format | RGB565 | JPEG | JPEG |
| Resolution | QVGA 320×240 | HD 1280×720 | HVGA 480×320 |
| Target FPS | ~14.8 (camera-limited) | - | 10 (paced) |
| JPEG Quality | - | Settings → Photo Quality (Best 4 / High 8 / Normal 12) | 12 |
| Camera XCLK | 24 MHz | 24 MHz | 24 MHz |

### A/V Synchronisation

- Video frames are paced to exactly `TARGET_FPS` (10) in the capture task.
- Each video frame is followed by **all** the audio captured since the previous one (variable-size chunk, no zero padding, because padding caused audible pops). Audio is 16 kHz mono 16-bit PCM from the PDM microphone.
- At the end, the video rate in the AVI header (`rate/scale` with 1/1000 fps resolution, and `microSecPerFrame`) is derived from the audio duration, so both streams last the same.
- I2S DMA ring: 32 × 320 bytes = 320 ms, enough to ride out SD write stalls.
- While recording, the on-screen preview shows 1 of every 3 frames (`REC_PREVIEW_EVERY`) so the SD card gets the shared SPI bus; this took recording from ~5 to ~10 FPS.

### File Storage

| File | Path pattern | Counter storage |
|---|---|---|
| Photo | `/hd_pic_N.jpg` | NVS (`cnt` namespace) |
| Video | `/vid_N.avi` | NVS (`cnt` namespace) |
| Gallery thumbnail | `/.thumbs/<file>.t` | - (photos: built when taken; videos: on first view; rebuilt if missing or stale) |

### FreeRTOS Task Architecture

| Task | Core | Priority | Stack | Responsibility |
|---|---|---|---|---|
| taskSDMonitor | 0 | 1 | 4 KB | SD health, free space, removal detection (skips SPI polling during recording) |
| taskInput | 0 | 2 | 6 KB | Button/encoder debounce, menu state machine (touch gestures are translated here), touch calibration |
| taskTouch | 0 | 5 | 4 KB | XPT2046 polling (Arduino SPI driver), gestures, virtual shutter |
| taskRecorder | 0 | 4 | 8 KB | SD write, I2S audio read, AVI chunk output |
| taskDisplay | 1 | 3 | 16 KB | TFT frame rendering, menus, gallery UI, video playback |
| taskCapture | 1 | 6 | 8 KB | Camera capture, state transitions, display/recorder buffer copy |
| ota | 0 | 1 | 8 KB | Only in WiFi Transfer: network firmware updates (ArduinoOTA) |

**Synchronisation primitives:**
- `spiMutex` serialises all SPI bus access (TFT, SD and touch share `SPI2_HOST`)
- `std::atomic<int>` for dispWriteSlot, dispReadSlot, dispRendering (inter-core display state)
- `recFrameQueue` decouples capture from SD write (3-slot PSRAM pool)
- `recPoolFree` semaphore: backpressure that slows capture when the SD is slow

---

## Troubleshooting

| Symptom | Check |
|---|---|
| "Cam init error" in serial | USB power ≥ 500 mA; OV2640 ribbon cable seated |
| Blank / white screen | Check CS, DC, MOSI, SCK; RESET must go to 3V3; VCC and LED to 3V3 (try the module's J1 jumper if it stays dark) |
| Inverted colours, or red and blue swapped | Flip `pcfg.invert` / `pcfg.rgb_order` in `src/display_config.h` |
| SD not detected or fails when the TFT is connected | FAT32 format; < 32 GB recommended; make sure the TFT **SDO is not connected**; GPIO 21 is the SD CS |
| Touch lands in the wrong place or does nothing | Run the calibration (hold MENU 3 s, or Settings → Touch Calib); check T_CS (D2), T_DO (D9) |
| AVI won't play | Use VLC; some players don't support MJPEG in AVI |
| Green / overexposed viewfinder after long use | Every 30 s in IDLE a watchdog re-applies the sensor settings and restarts AEC/AGC/AWB (no camera re-init). If the tint persists, enter and exit the menu (this re-inits the camera) and report it: the watchdog can go back to a full re-init |

---

## Performance

Measured on the ILI9488 build (details and methodology in [`docs/PERFORMANCE.md`](docs/PERFORMANCE.md)):

| Metric | Typical value |
|---|---|
| Viewfinder FPS | ~14.8 FPS (camera-limited) |
| Photo capture | ~1.2 s (+ ~0.15 s SD write) |
| Video recording FPS | ~9.8 FPS (paced to 10), audio and video in sync |
| Gallery page (12 thumbnails) | ~0.45 s |
| RAM usage | ~22% of 320 KB |

---

## License

MIT License. See `LICENSE` for details.
