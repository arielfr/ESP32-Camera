# XIAO ESP32-S3 Sense Retro Camera

A compact retro-styled digital camera built on the Seeed Studio XIAO ESP32-S3 Sense. Captures high-resolution photos and MJPEG/PCM audio video, with a live viewfinder on a 3.5" ILI9488 touch display (480×320). Features a menu system driven by the rotary encoder and/or the touch screen, with on-device gallery (including video thumbnail previews), camera settings, self-timer countdown, timelapse mode, photo slideshow, and a tabbed wireless file manager. Modular codebase with a multi-task FreeRTOS architecture for robust, concurrent operation.

---

## Demo Video

<div align="center">
  <a href="https://youtu.be/0UTXGptOVkc">
    <img src="https://i.ytimg.com/vi/0UTXGptOVkc/hqdefault.jpg" width="700" alt="XIAO ESP32-S3 Retro Camera — Demo Video">
  </a>
  <br>
  <strong><a href="https://youtu.be/0UTXGptOVkc">Watch the full demo on YouTube</a></strong>
</div>

---

## Features

- **High-Resolution Photo Capture** — HD JPEG images (1280×720) saved to SD card
- **Video Recording with Audio** — MJPEG video at 480×320, 10 FPS, with 16 kHz mono PCM audio via the built-in PDM microphone, saved as `.avi`
- **Live Viewfinder** — Real-time 320×240 RGB565 camera preview on the TFT display
- **Main Menu** — Touch / encoder main menu with Gallery, WiFi Transfer, Camera Settings, Timelapse and Slideshow (the header back button returns to the viewfinder)
- **Camera Settings** — On-device configuration of 17 parameters (brightness, contrast, saturation, AE level, white balance, special effects, mirror, flip, photo quality, timelapse interval, recording duration limit, flashlight toggle, file counter reset, self-timer, slideshow interval, WiFi reset, touch calibration) with NVS persistence
- **Self-Timer** — Configurable countdown (3 / 5 / 10 s) before photo capture; large digit on TFT; LED blinks slowly then rapidly in the last second; cancel anytime with the shutter button
- **Timelapse Mode** — Periodic HD photo capture at configurable intervals (5s–10min); TFT shows countdown, photo count, elapsed time; pause/resume/stop via encoder
- **Slideshow Mode** — Auto-advance full-screen photo slideshow from the main menu; configurable interval (3 / 5 / 10 s); pause/resume (encoder click), exit (encoder long press), emergency exit (shutter)
- **Recording Duration Limit** — Configurable auto-stop for video recording (30s–15min or unlimited)
- **LED Flashlight & Recording Indicator** — General-purpose LED flashlight that also acts as a 1 Hz blinking recording indicator or continuous video light; also blinks as self-timer cue
- **FPS Counter & SD Status** — Live overlay showing frame rate and SD card health
- **WiFi File Server** — AP mode with a tabbed HTML file manager (Photos / Videos tabs with file count badges, sorted newest-first); download with browser progress bar, preview, delete individual files, **bulk-select and delete multiple files**, or **delete all** photos/videos in one tap; video thumbnail support; **QR code pairing screen** on the TFT displays credentials and a scannable WIFI: QR code for instant phone connection
- **On-Device Gallery** — Browse photos and videos in a **4×3 thumbnail grid** (12 items per page); drill into a full-screen detail view with encoder click; video thumbnails show a play icon overlay; page indicator shows current position
- **Silent Video Playback** — Plays AVI recordings on the TFT by parsing MOVI JPEG chunks; frame timing derived from the AVI header's `microSecPerFrame` for accurate real-time speed; pause/resume/stop via encoder
- **File Deletion** — Delete photos and videos directly from the device with a confirmation dialog
- **Reliable AVI Encoding** — Accurate `idx1` index table built from actual chunk write order (written in 8 KB batches); recording stops automatically before the index tables fill up (~15 min); `endAVI()` safely handles SD removal mid-recording
- **A/V Synchronisation** — variable-size audio chunks (no padding) and a video rate derived from the audio duration, so audio and video always last the same
- **Atomic Multi-Core Synchronisation** — `std::atomic<int>` for all inter-core display-buffer state, preventing SMP data races
- **PSRAM Efficiency** — Separate `DISP_BUF_SIZE` (160 KB) and `REC_BUF_SIZE` (80 KB) buffer pools save 240 KB PSRAM; AVI metadata arrays allocated once at boot and `memset` per session

---

## Hardware

| Component | Part |
|---|---|
| Microcontroller | Seeed Studio XIAO ESP32-S3 Sense (OV2640 + SD card expansion) |
| Display | 3.5" TFT LCD — ILI9488, 320×480, SPI, with XPT2046 resistive touch (Hosyond / MSP3520 style) |
| Rotary Encoder | EC11 with push button (CLK: GPIO 6, DT: GPIO 43, SW: GPIO 44) |
| Shutter button | 1× tactile button (GPIO 5 to GND) |
| LED Flashlights | 2× 5mm white LEDs with 100Ω resistor (GPIO 4) |
| Storage | MicroSD card, FAT32 formatted |
| Power | 3.7 V Li-ion battery or USB-C |

---

## Pin Configuration

<div align="center">
  <img src="images/connections.png" width="600" alt="Connection Diagram">
  <br><em>The diagram shows the original 2.0" ST7789 display; for the ILI9488 + touch wiring see the next section.</em>
  <br><br>
  <table>
    <tr>
      <td valign="top" align="center">
        <h3>Buttons & Control</h3>
        <table>
          <tr><th>Function</th><th>GPIO</th></tr>
          <tr><td>Encoder CLK</td><td>GPIO 6 (INPUT_PULLUP)</td></tr>
          <tr><td>Encoder DT</td><td>GPIO 43 (INPUT_PULLUP)</td></tr>
          <tr><td>Encoder SW (Button)</td><td>GPIO 44 (INPUT_PULLUP)</td></tr>
          <tr><td>Shutter</td><td>GPIO 5 (INPUT_PULLUP to GND)</td></tr>
          <tr><td>LED Flashlights with 100Ω Resistor</td><td>GPIO 4 (OUTPUT)</td></tr>
          <tr><td>SD Card CS</td><td>GPIO 21</td></tr>
          <tr><td>Mic CLK (PDM)</td><td>GPIO 42</td></tr>
          <tr><td>Mic DATA (PDM)</td><td>GPIO 41</td></tr>
          <tr><td colspan="2"><em>TFT, touch and SD share SPI2_HOST (MISO: GPIO 8)</em></td></tr>
        </table>
      </td>
    </tr>
  </table>
</div>

---

## Display: 3.5" ILI9488 (320×480, SPI) + touch

This fork targets the common 3.5" ILI9488 SPI module (e.g. Hosyond / MSP3520, with XPT2046 touch and its own SD slot). The original 2.0" ST7789 build is available in the upstream repository ([barkinsarikartal/ESP32-Camera](https://github.com/barkinsarikartal/ESP32-Camera)). All display-specific code lives in `src/display_config.h`.

For now the UI keeps its 320×240 layout, drawn in a window centred on the 480×320 screen (black border).

| ILI9488 module pin | XIAO ESP32-S3 |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| CS | GPIO 1 |
| RESET | **3.3 V** (software reset; GPIO 3 is used by the touch T_CS) |
| DC/RS | GPIO 2 |
| SDI (MOSI) | GPIO 9 |
| SCK | GPIO 7 |
| LED (backlight) | 3.3 V |
| SDO (MISO) | **not connected** — the ILI9488 does not release MISO and would block the SD card |
| T_CS | GPIO 3 |
| T_CLK | GPIO 7 (shared SCK) |
| T_DIN | GPIO 9 (shared MOSI) |
| T_DO | GPIO 8 (shared MISO, together with the SD card) |
| T_IRQ | not connected (the touch is polled) |
| SD_* (module's SD slot) | not used — photos/videos go to the XIAO Sense SD card |

> If the module is powered from 3.3 V, check whether jumper **J1** must be bridged to bypass its on-board regulator.

### Touch
The resistive touch panel works alongside the rotary encoder: every screen accepts both, and every button is finger-sized. Touch gestures are translated into the same actions as the encoder.
- **Viewfinder:** 320×240 preview on the left, button column on the right (FPS, SD status, version, **shutter** and **MENU**). Shutter: tap = photo, hold 1 s = start recording, tap the red square = stop. Touching the preview does nothing. While recording, the elapsed time shows under the preview.
- **Back:** the **<** button at the top-left of every screen, or a **long press anywhere** (same as the encoder long press). In the main menu the back button is also an encoder stop.
- **Gallery:** Photos / Videos tiles; 4×3 thumbnail grid with **Prev / Next** (or swipe); in a photo or video, tap the sides for previous / next, **Delete** in the header, **▶** to play a video.
- **Settings:** tap a row, then **−** / **+** and **OK** (header). ▲ / ▼ or a vertical swipe scroll a page.
- **Video player:** pause/play and **STOP** buttons in the right column. **Slideshow:** tap = pause, swipe = next/previous, **<** = exit. **Timelapse:** **Pause / Stop** buttons. **Self-timer:** tap anywhere to cancel.
- **WiFi:** two QR codes, one to join the camera's network and one to open the portal.
- **Calibration:** run it once: **hold MENU for 3 s** in the viewfinder (or **Settings → Touch Calib**) and tap the centre of each of the four crosses. It is stored in NVS; until then a rough default mapping is used.

---

## 3D Printable Parts

The enclosure is fully 3D-printable. STL files for the camera case are included in the [`models/`](models/) directory; the XIAO case and accessory parts are sourced from the community.

### Camera Case (included in repo)

| File | Description |
|---|---|
| [`box_final.stl`](models/box_final.stl) | Main body / enclosure box |
| [`cam_final.stl`](models/cam_final.stl) | Front camera mount |
| [`2inc_tft_final.stl`](models/2inc_tft_final.stl) | Rear TFT display frame (2.0" ST7789, original hardware; does not fit the 3.5" module) |

**Assembly hardware:** 8× M3×5.75 brass heat-set inserts + 8× M3×5 screws.

<div align="center">
  <img src="images/box1.jpg" width="400" alt="Camera case – view 1">
  <img src="images/box2.jpg" width="400" alt="Camera case – view 2">
</div>

### XIAO ESP32-S3 Sense Case

| File | Source |
|---|---|
| [`xiao_case_right.stl`](models/xiao_case_right.stl) | [XIAO Sense Case – Printables #681623](https://www.printables.com/model/681623-xiao-sense-case-seeed-studio-xiao-esp32s3-sense-ca) |
| [`xiao_case_left.stl`](models/xiao_case_left.stl) | Same source (left half) |

### External Parts (MakerWorld)

| Part | Link |
|---|---|
| Shutter Button Assembly (18 mm cap for 6 mm push button) | [MakerWorld #628744](https://makerworld.com/tr/models/628744-18mm-button-assembly-for-6mm-push-buttons) |
| EC11 Encoder Knob (split shaft) | [MakerWorld #2430821](https://makerworld.com/tr/models/2430821-ec11-encoder-knob-split-shaft) |

---

## Installation & Setup

### PlatformIO (Recommended)

1. Install **Visual Studio Code** with the PlatformIO extension
2. Clone / open this folder in VS Code
3. The only environment is `ili9488` (selected by default)
4. **Build:** `PlatformIO: Build` (CLI: `pio run -e ili9488`)
5. **Upload:** Connect XIAO via USB-C → `PlatformIO: Upload` (CLI: `pio run -e ili9488 -t upload`)
6. **Monitor:** Serial monitor at **115200 baud**

### Arduino IDE

1. Board Manager URL: `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
2. Install **esp32 by Espressif Systems** (v3.x+)
3. Board: **XIAO_ESP32S3** | PSRAM: **OPI PSRAM**
4. Install **LovyanGFX** via Library Manager
5. Open `src/main.cpp` (or the whole project folder), upload

---

## Usage

### Taking a Photo
- **Short press** (< 1 s) the shutter button
- Camera switches to HD mode, captures, saves → `/hd_pic_N.jpg` (with an EXIF block: make, model, software, date)
- Screen shows "HOLD ON…" then "PIC SAVED #N"

### Recording Video
- **Long press** (> 1 s) the shutter button to start
- Records MJPEG + PCM audio → `/vid_N.avi`
- Screen shows blinking red indicator + elapsed time HH:MM:SS, and physical LED blinks at 1 Hz (or acts as continuous video light if flashlight is enabled)
- **Press again** to stop (minimum 2 s of recording)

### WiFi File Manager
- Select **WiFi Transfer** from the main menu (requires SD card)
- The TFT shows a **split-screen pairing display**: text credentials on the left (SSID, password, IP) and a **scannable QR code** on the right
  - **Phone users:** point your camera at the QR code — iOS and Android recognise the `WIFI:` URI format and offer a one-tap "Connect to WiFi" prompt, no password typing needed
  - **PC/laptop users:** connect manually to the network shown on screen. By default it is `ESP32-Camera`, an **open network** (no password)
- Navigate to `http://192.168.4.1` — tabbed interface: **Photos** and **Videos** tabs, each sorted **newest-first** with file count badges
- Both photos and videos display thumbnail previews; video thumbnails are extracted from frame ~1.2 s into the clip
- The camera keeps decoded gallery thumbnails in a hidden `/.thumbs` folder on the SD card (~13 KB per file) so the gallery opens fast; it is rebuilt automatically and can be deleted safely
- Downloads include a `Content-Length` header so the browser shows a progress bar with percentage
- **Bulk delete:** tap **☑ Select** to enter selection mode, check individual files, then **Delete Selected (N)** — a single confirmation before deleting
- **Delete all:** tap **⚠ Delete All** to remove every file in the current tab (Photos or Videos) with one confirmation
- **WiFi settings** (collapsible section at the bottom of the page): change the network name (1–32 characters) and set a password (8–63 characters, or empty for an open network). They are saved in NVS; after saving, the network restarts and you have to reconnect. **Settings → Reset WiFi** on the camera restores the defaults (`ESP32-Camera`, open)
- **Clock sync:** opening the page sends the phone/PC time to the camera. From then on, until it is powered off (there is no RTC), photos get that date in EXIF and files get it as their modification time. Before syncing, EXIF uses the firmware build date
- The API only accepts root-level `.jpg` / `.avi` file names (no paths)
- Press the encoder click/long to exit WiFi mode and resume camera

### SD Card Status
- **Green dot** (bottom-right) = SD ready
- **Red dot** = card missing, full, or error
- Recording auto-stops if card is removed or full

### Menu System
- **Encoder click** from Idle → Main Menu
- **Turn** (CW / CCW) to highlight an option, **click** to select
- **Long press** at any level = go back (universal)
- Menu items: **Gallery**, **WiFi Transfer**, **Settings**, **Timelapse**, **Slideshow**; the header back button (also reachable by turning the encoder past Slideshow) returns to the viewfinder

### Gallery (Photos & Videos)
- Select "Gallery" from the main menu → Gallery type selector (Photos / Videos)
- **CW / CCW** to switch between types, **click** to enter
- **Grid View (4×3 thumbnails):**
  - CW/CCW to move cursor between cells; wraps to next/previous page automatically
  - Page indicator in header shows "Photos 2/5" or "Videos 1/3"
  - **Click** to drill down to the full-screen detail view
  - **Long press** to go back to gallery type selector
- **Photo Detail View:** shows full-size photo (1280×720 scaled), filename, file size; CW/CCW to browse photos; click → delete dialog; long press → back to grid
- **Video Detail View:** shows thumbnail + play icon + filename + file size; CW/CCW to browse; click → play video; long press → back to grid
- **During Video Playback:** plays at accurate real-time speed (frame timing from AVI header); click to pause/resume, long press to stop → delete dialog
- **File Deletion:** Confirmation dialog with Cancel/Delete before removing from SD; after deletion returns to grid view
- **Shutter button** exits any menu/gallery state immediately (emergency exit)

### Taking a Photo — Self-Timer
- Open **Settings → Self Timer** and choose 3s, 5s, or 10s (default: Off)
- Press the shutter button — the screen shows a large digit countdown with LED blink cues
- LED blinks slowly for the first N-1 seconds, then rapidly in the final second (classic camera cue)
- **Press shutter again at any time** to cancel the countdown
- At 0 the photo is taken automatically via the normal HD capture path

### Camera Settings
- Select "Settings" from the main menu
- **CW / CCW** to browse the 17 parameters (scrollable list)
- **Click** to enter edit mode (highlighted row turns yellow)
- **CW / CCW** to adjust the value within its valid range
- **Click** to confirm and save to NVS
- **Long press** in edit mode cancels the change
- **Long press** in browse mode returns to the main menu
- Available settings: Brightness, Contrast, Saturation, AE Level, White Balance, Effect, H Mirror, V Flip, Photo Quality, TL Interval, Rec Limit, Flashlight, Reset Counter, Self Timer, Slide Interval, Reset WiFi, Touch Calib (ILI9488 only)
- **Photo Quality:** Normal / High / Best (default Best). Applies to every photo (shutter and timelapse). Measured HD photo sizes: Normal ~30 KB, High ~37 KB, Best ~59 KB, all saved in ~0.15 s. Video uses a fixed JPEG quality and records at a steady 10 FPS (the preview while recording shows 1 of every 3 frames so the SD card gets the shared SPI bus).
- **Reset Counter:** Resets the photo and video file counters in NVS to 0. Uses a two-step confirm (No / YES) to prevent accidental resets. After confirming, a warning screen reminds you to back up your files via WiFi and delete them from the SD card before capturing new ones (the camera will skip over existing filenames automatically, but gallery display will be out of order until the SD is clean)

### Slideshow Mode
- Select **Slideshow** from the main menu (requires SD card with at least one photo)
- Photos cycle full-screen automatically at the configured interval (Settings → Slide Interval: 3s / 5s / 10s)
- Header bar shows current position (e.g. "Slideshow 2 / 8") and filename
- **Encoder click** — pause / resume (two-bar indicator appears top-left when paused)
- **Encoder long press** — exit to main menu
- **Shutter short press** — emergency exit to idle viewfinder
- **Shutter long press** — exit slideshow and immediately start video recording

### Timelapse Mode
- Select "Timelapse" from the main menu (requires SD card)
- Camera switches to HD mode; captures photos at the configured interval
- TFT shows countdown to next capture, photo count, and elapsed time
- **Click** the encoder to pause/resume
- **Long press** the encoder or **press shutter** to stop → returns to idle

---
### Source Code Structure

| File | Responsibility |
|---|---|
| `shared.h` | Common includes, defines, structs, enums, extern declarations, prototypes |
| `display_config.h` | ILI9488 + XPT2046: TFT and touch pins, LGFX class, screen geometry, full-screen / legacy-window switch |
| `touch_input.cpp` | Touch (XPT2046): polling task, gestures, mapping to encoder events per screen, calibration |
| `main.cpp` | setup/loop, FreeRTOS tasks (capture, display, recorder, input, SD monitor), ISRs, camera/mic init |
| `avi_writer.cpp` | AVI file creation: startAVI, writeAVIFrameFromBuf, writeAVIAudioChunk, endAVI |
| `wifi_server.cpp` | WiFi AP (credentials in NVS) + async web server with tabbed HTML file manager, WiFi settings and clock sync |
| `gallery.cpp` | On-device gallery: photo/video browsing, AVI frame extraction, video playback |
| `settings.cpp` | Camera settings: NVS load/save, applySettings, settings & main menu UI |
| `qr_render.cpp` | WiFi pairing screen: QR code generation (WIFI: URI) + split-screen TFT layout |
| `exif_writer.cpp` | EXIF APP1 block built at boot and injected into every JPEG (date patched from the system clock when set) |


## Technical Details

### Recording Configuration

| Setting | Live Preview | Photo | Video |
|---|---|---|---|
| Format | RGB565 | JPEG | JPEG |
| Resolution | QVGA 320×240 | HD 1280×720 | HVGA 480×320 |
| Target FPS | ~15 (camera-limited) | — | 10 (paced) |
| JPEG Quality | — | Settings → Photo Quality (Best 4 / High 8 / Normal 12) | 12 |
| Camera XCLK | 24 MHz | 24 MHz | 24 MHz |

### A/V Synchronisation

- Video frames are paced to exactly `TARGET_FPS` (10) in the capture task.
- Each video frame is followed by **all** the audio captured since the previous one (variable-size chunk, no zero padding — padding caused audible pops).
- At the end, the video rate in the AVI header (`rate/scale` with 1/1000 fps resolution, and `microSecPerFrame`) is derived from the audio duration, so both streams last exactly the same.
- I2S DMA ring: 32 × 320 bytes = 320 ms, enough to ride out SD write stalls.
- While recording, the on-screen preview shows 1 of every 3 frames (`REC_PREVIEW_EVERY`) so the SD card gets the shared SPI bus; this took recording from ~5 to ~10 FPS.

### File Storage

| File | Path pattern | Counter storage |
|---|---|---|
| Photo | `/hd_pic_N.jpg` | NVS (`cnt` namespace) |
| Video | `/vid_N.avi` | NVS (`cnt` namespace) |

### FreeRTOS Task Architecture

| Task | Core | Priority | Stack | Responsibility |
|---|---|---|---|---|
| taskSDMonitor | 0 | 1 | 4 KB | SD health, free space, removal detection (skips SPI polling during recording) |
| taskInput | 0 | 2 | 6 KB | Button/encoder debounce, menu state machine (touch gestures are translated here), touch calibration |
| taskTouch | 0 | 5 | 4 KB | XPT2046 polling (Arduino SPI driver), gestures, virtual shutter |
| taskRecorder | 0 | 4 | 8 KB | SD write, I2S audio read, AVI chunk output |
| taskDisplay | 1 | 3 | 16 KB | TFT frame rendering, menus, gallery UI, video playback |
| taskCapture | 1 | 6 | 8 KB | Camera capture, state transitions, display/recorder buffer copy |

**Synchronisation primitives:**
- `spiMutex` — serialises all SPI bus access (TFT, SD and touch share `SPI2_HOST`)
- `std::atomic<int>` — dispWriteSlot, dispReadSlot, dispRendering (inter-core display state)
- `recFrameQueue` — decouples capture from SD write (3-slot PSRAM pool)
- `recPoolFree` semaphore — backpressure: slows capture when SD is slow

---

## Assembly & Power Notes

Components are soldered on perfboard, powered by a 3.7 V 18650 Li-ion cell.

> **Important:** When powered via the battery connector, the XIAO's 5 V pin is disabled. Connect the **TFT VCC and LED to 3.3 V** to ensure correct operation on battery power.

---

## Troubleshooting

| Symptom | Check |
|---|---|
| "Cam init error" in serial | USB power ≥ 500 mA; OV2640 ribbon cable seated |
| Inverted colours on TFT | Toggle `pcfg.invert` in `initCamera()` |
| SD not detected | FAT32 format; < 32 GB recommended; check GPIO 21 CS |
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

MIT License — see `LICENSE` for details.
