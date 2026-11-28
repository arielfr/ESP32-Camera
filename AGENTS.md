# AGENTS.md

Firmware para una cámara retro basada en **Seeed XIAO ESP32-S3 Sense** (cámara OV2640 + micrófono PDM + microSD), con pantalla TFT SPI, encoder EC11 y botón de disparo. C++ con Arduino sobre ESP-IDF, compilado con PlatformIO (pioarduino).

Fork de `barkinsarikartal/ESP32-Camera`, mantenido en `arielfr/ESP32-Camera`.

Este archivo describe solo la **estructura estable**. Los detalles (valores, pines, timings, layouts) se leen del código. Si un cambio altera lo que se describe acá, actualizalo.

## Estado actual → leer `PLAN.md` primero
`PLAN.md` es el plan de trabajo vivo del fork: qué está hecho, qué falta, decisiones tomadas y la **checklist para probar en el dispositivo**. Es temporal: se borra cuando se completa. Mientras exista:
- Leelo al empezar una sesión.
- Marcá allí lo que completes.
- Cuando el usuario diga que va a probar en la placa, recordale la checklist "🔔".

## Build y pruebas
- Un solo entorno: `ili9488` (3.5" 320×480 con touch XPT2046). El soporte del ST7789 original se quitó (2026-11-28); sigue en el repo de origen. No volver a agregar `#if` por pantalla.
- Compilar: `pio run -e ili9488`. Flashear: `pio run -e ili9488 -t upload`. Monitor serie: `pio device monitor -b 115200`.
- Toolchain: plataforma **pioarduino** fijada en `platformio.ini` (Arduino-ESP32 4.x, IDF 6.x, GCC 15). En VS Code se usa la extensión **pioarduino IDE**; no instalar a la vez la oficial PlatformIO IDE.
- El código C se compila como `-std=gnu17` (y se quita `-std=gnu23`) porque `ricmoo/QRCode` define su propio `bool`. No sacar esos flags.
- Las versiones de las librerías están fijadas a versiones exactas.
- No hay tests automáticos ni CI. Validar = compila sin errores ni warnings nuevos + prueba en hardware. Si no pudiste probar en hardware, decilo explícitamente.
- No se simula la cámara (Wokwi no tiene OV2640 ni ILI9488), así que la prueba real es en la placa.

## Mapa del código (`src/`)
| Archivo | Rol |
|---|---|
| `shared.h` | **Punto de entrada.** Includes, pines (salvo TFT), constantes, `AppState`, `InputEvent`, structs, `extern` y prototipos compartidos. |
| `display_config.h` | **Único lugar con código específico del panel.** Pines TFT y touch, clase `LGFX`, `SCREEN_W/H` (480×320), `UI_W/H` (lienzo viejo de 320×240 = tamaño del preview), `initDisplay()` y `setFullScreen()`. |
| `main.cpp` | `setup()`, tareas FreeRTOS, ISRs del encoder, init de cámara y micrófono, máquina de estados del input, foto HD, timelapse, self-timer, animación de arranque. |
| `settings.cpp` | `CameraSettings` en NVS, `applySettings()`, UI del menú principal y de los settings. |
| `gallery.cpp` | Galería (grilla y detalle), extracción de frames de AVI, reproducción de video, slideshow. |
| `avi_writer.cpp` | Escritura de AVI (MJPEG + PCM): header, chunks, `idx1`, LIST INFO. |
| `exif_writer.cpp` | Bloque EXIF APP1 precalculado en el boot, que se inyecta en cada JPEG. |
| `wifi_server.cpp` | Modo AP (credenciales en NVS) + `AsyncWebServer`: administrador de archivos (HTML/JS en `INDEX_HTML`) y API `/api/*`. Todo parámetro `file=` pasa por `validateFileParam`. |
| `qr_render.cpp` | Pantalla de emparejamiento WiFi (credenciales en texto + QR `WIFI:`). |
| `touch_input.cpp` | Touch XPT2046: tarea de polling, gestos, `translateTouch()` (gesto → eventos del encoder según la pantalla) y calibración en NVS. |

Otros: `models/` (STL de la carcasa del hardware original), `images/` y `connections.fzz` (diagrama Fritzing). No son código.

## Arquitectura
- **Tareas FreeRTOS fijadas a núcleos** (se crean en `setup()`): captura y display en el core 1; recorder, input y monitor de SD en el core 0. Prioridades y stacks: ver `xTaskCreatePinnedToCore` en `main.cpp`.
- **Estado global:** `appState` (`enum AppState`). Todas las tareas actúan según el estado; el que lo cambia es el input.
- **Input:** las ISRs, el polling del shutter y `taskTouch` generan `InputEvent` en `inputEventQueue`; `taskInput` los consume. La lógica de cada pantalla está en `handleNavEvent()` y solo entiende eventos del encoder: el touch se traduce con `translateTouch()` (que replica la geometría de cada layout; si cambiás un layout, actualizá sus zonas). Tocar el viewfinder actúa como el shutter físico (`touchShutterDown`).
- **Video:** `taskCapture` → pool en PSRAM → `recFrameQueue` → `taskRecorder` escribe el AVI en la SD junto con el audio I2S. `recPoolFree` aplica backpressure.
- **Display:** doble buffer ping-pong entre captura y display, coordinado con `std::atomic`.
- **Pantalla (rediseño en curso):** cada estado usa el panel completo de 480×320 o la ventana vieja de 320×240 centrada. `isFullScreenState()` (`main.cpp`) dice cuál; `taskDisplay` llama a `applyLayoutForState()` antes de dibujar, y lo que entra a un estado y dibuja enseguida también lo llama. En modo ventana, `tft.width()/height()` y (0,0) son los de la ventana. Al rediseñar una pantalla: layout con `SCREEN_W/H`, sumarla a `isFullScreenState()`, mover sus zonas táctiles y botones de tamaño dedo (≥ ~60 px). El viewfinder ya está hecho (constantes `VF_*` en `shared.h`).

## Reglas que no hay que romper
1. **TFT, SD y touch comparten el bus SPI.** Todo acceso a `SD.*` o `tft.*` desde una tarea va dentro de `spiMutex`.
2. **Hardware ILI9488:** su pin SDO/MISO **no se conecta**, porque no libera la línea y bloquea la SD. El panel se configura con `readable = false`: nunca leer de la pantalla.
3. **Nada específico del panel fuera de `display_config.h`.** Los layouts usan `SCREEN_*` y constantes compartidas entre dibujo y touch.
4. **Sincronización A/V:** `TARGET_FPS`, `AUDIO_BYTES_PER_FRAME` y la geometría DMA del I2S están acoplados (ver `shared.h` e `initMicrophone()`).
5. **Memoria:** los buffers grandes van en PSRAM (`ps_malloc`) y se reservan una vez en el boot. Nada de allocs grandes en los loops de las tareas.
6. **Estado compartido entre núcleos:** usar `std::atomic` o primitivas FreeRTOS.
7. **Agregar un estado:** sumarlo a `AppState` y manejarlo en `taskInput`, `taskDisplay` y `taskCapture`. El shutter corto siempre tiene que poder volver a IDLE (`emergencyExitToIdle`).
8. **Agregar un setting:** campo en `CameraSettings`, load/save en NVS (`settings.cpp`), su fila en la UI y actualizar `SETTINGS_COUNT`. Las claves NVS tienen 15 caracteres o menos y no se renombran (romperían los settings guardados).
9. **Agregar un ítem al menú principal:** actualizar `MENU_MAIN_ITEMS`.
10. Si cambiás el formato de AVI o EXIF, mantené consistentes los offsets y tamaños, y verificá el archivo resultante (VLC, `exiftool`, MediaInfo).

## Convenciones
- Logs por `Serial.printf` con prefijo de módulo: `[TFT]`, `[REC]`, `[WIFI]`, `[EXIF]`, `[ERR]`…
- Flags de debug en `shared.h` (`DEBUG_INPUT`, `DEBUG_BOOT_DELAY`): dejarlos en 0 al commitear.
- Comentarios del código en inglés, explicando el *por qué*. La documentación del fork (`AGENTS.md`, `PLAN.md`) va en español.
- Al cambiar comportamiento visible para el usuario o el cableado, actualizar `README.md`.
- Commits chicos y descriptivos, en inglés.
