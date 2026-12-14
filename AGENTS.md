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
- Compilar: `pio run -e ili9488`. Flashear: `pio run -e ili9488 -t upload` (por WiFi, con la cámara en WiFi Transfer: `--upload-port camera.local`). Monitor serie: `pio device monitor -b 115200`.
- Toolchain: plataforma **pioarduino** fijada en `platformio.ini` (Arduino-ESP32 4.x, IDF 6.x, GCC 15). En VS Code se usa la extensión **pioarduino IDE**; no instalar a la vez la oficial PlatformIO IDE.
- El código C se compila como `-std=gnu17` (y se quita `-std=gnu23`) porque `ricmoo/QRCode` define su propio `bool`. No sacar esos flags.
- Las versiones de las librerías están fijadas a versiones exactas.
- No hay tests automáticos ni CI. Validar = compila sin errores ni warnings nuevos + prueba en hardware. Si no pudiste probar en hardware, decilo explícitamente.
- No se simula la cámara (Wokwi no tiene OV2640 ni ILI9488), así que la prueba real es en la placa.

## Mapa del código (`src/`)
| Archivo | Rol |
|---|---|
| `shared.h` | **Punto de entrada.** Includes, pines (salvo TFT y touch, que están en `display_config.h`), constantes, rectángulos de layout, `AppState`, `InputEvent`, structs, `extern` y prototipos compartidos. |
| `display_config.h` | **Único lugar con código específico del panel.** Pines TFT y touch, clase `LGFX`, `SCREEN_W/H` (480×320), `UI_W/H` (tamaño del preview, 320×240) e `initDisplay()`. |
| `main.cpp` | `setup()`, tareas FreeRTOS, ISRs del encoder, init de cámara y micrófono, máquina de estados del input (`handleNavEvent`), viewfinder, foto HD, timelapse, self-timer. |
| `settings.cpp` | `CameraSettings` en NVS, `applySettings()`, UI del menú principal y de los settings, y el editor de fecha y hora (`runClockEditor`, bloqueante en `taskInput`, como la calibración). |
| `rtc.cpp` | RTC DS3231 por I²C (`Wire`, sin librería): pone el reloj del sistema al arrancar (`rtcInitAtBoot`, antes de crear las tareas) y lo guarda con `clockSet()` (portal y Settings). La hora es la de pared con TZ en UTC, igual que `/api/time`. |
| `gallery.cpp` | Galería (grilla y detalle), miniaturas guardadas en la SD (`/.thumbs`, se generan al sacar la foto; al borrar un archivo llamar a `thumbRemoveFile`), extracción de frames de AVI, reproducción de video, slideshow. |
| `avi_writer.cpp` | Escritura de AVI (MJPEG + PCM): header, chunks, `idx1`, LIST INFO. |
| `exif_writer.cpp` | Bloque EXIF APP1 precalculado en el boot, que se inyecta en cada JPEG. |
| `wifi_server.cpp` | Modo AP (credenciales en NVS), mDNS (`camera.local`) + `AsyncWebServer`: administrador de archivos (HTML/JS en `INDEX_HTML`) y API `/api/*`. Todo parámetro `file=` pasa por `validateFileParam`; los `path=` de la pestaña Files (`/api/fs/*`), por `validatePathParam`. Contar y borrar carpetas corre en una tarea aparte (`fsJob`), no en la de `async_tcp`. Actualización de firmware por WiFi, solo en ese modo: subida desde el portal (`/api/update`) y ArduinoOTA (espota, tarea `ota`); mientras escribe, `otaActive` impide salir de la pantalla. |
| `qr_render.cpp` | Pantalla WiFi: QR `WIFI:` para unirse a la red + QR de la URL del portal, con los datos en texto. |
| `sw_effects.cpp` | Efectos por software (Vignette, Grain, Pixel, Old, Scanlines, Light Leak, GB Camera) sobre RGB565: por frame en el preview y, en la foto HD, decodificar → efecto → recomprimir (`swEffectPhoto`, buffers reservados en el boot). Los tamaños se escalan con el ancho de la imagen. |
| `date_stamp.cpp` | Fecha estilo cámara de rollo (7 segmentos naranjas, inclinados, con brillo) sobre RGB565 big-endian: la dibuja `taskDisplay` en el preview y `swEffectPhoto` en la foto HD antes de recomprimir. Botón DATE de la barra del viewfinder (`dateStampOn`, NVS `cam`/`dstamp`). |
| `jpeg_view.cpp` | Decodificación JPEG rápida (JPEGDEC) a la escala nativa más cercana + escalado bilineal (`jpegDecodeScaled`), usada por la vista de foto, el slideshow, el reproductor y las miniaturas. No toca el bus SPI. |
| `ui_widgets.cpp` | Componentes de UI para 480×320 (encabezado y botón atrás, tiles, botones, flechas) con fuentes FreeSans. |
| `touch_input.cpp` | Touch XPT2046: tarea de polling, gestos, `translateTouch()` (gesto → eventos del encoder según la pantalla) y calibración en NVS. |

Otros: `docs/PERFORMANCE.md` (mediciones de performance y cómo repetirlas con `DEBUG_PERF`; actualizalo si cambiás algo que afecte esos números), `models/` (piezas imprimibles: hoy la parte de atrás con el marco de la pantalla (`tft35_bezel`) el frente de la cámara (`camera_front`) y la barra que sostiene la placa perforada (`support_bar`), cada uno `.scad` + STL, con el contorno compartido en `case_common.scad`. Las medidas de componentes salen de planos o modelos 3D oficiales (`models/tools/step_bbox.py` lee STEP), no de fotos. **`models/README.md` es el registro** de cada modelo, sus parámetros y las medidas de los componentes con que se diseñó: si agregás o cambiás un modelo, o medís un componente, actualizalo. Si cambiás un `.scad`, regenerá sus STL con los comandos de `models/README.md`: un `.scad` puede generar más de una pieza, como `camera_front.scad`, que también genera el soporte del lente, el capuchón del disparador (botón y disco), la perilla del encoder y el aro del lente), `images/` (`wiring.svg`: diagrama de conexiones del README, generado con `python3 images/gen_wiring.py images/wiring.svg`: si cambiás un pin o una conexión, actualizá el script y regeneralo; el resto son fotos de la carcasa y el diagrama del hardware original, ya no referenciados en el README) y `connections.fzz` (diagrama Fritzing del original). No son código.

## Arquitectura
- **Tareas FreeRTOS fijadas a núcleos** (se crean en `setup()`): captura y display en el core 1; recorder, input, monitor de SD y `taskFx` (efecto por software del preview) en el core 0. Prioridades y stacks: ver `xTaskCreatePinnedToCore` en `main.cpp`.
- **Estado global:** `appState` (`enum AppState`). Todas las tareas actúan según el estado; el que lo cambia es el input.
- **Input:** las ISRs, el polling del shutter y `taskTouch` generan `InputEvent` en `inputEventQueue`; `taskInput` los consume. La lógica de cada pantalla está en `handleNavEvent()` y solo entiende eventos del encoder: el touch se traduce con `translateTouch()` (que replica la geometría de cada layout; si cambiás un layout, actualizá sus zonas). Tocar el botón de disparo en pantalla actúa como el shutter físico (`touchShutterDown`); tocar el preview no hace nada.
- **Foco del encoder:** la perilla mueve un foco por los botones de cada pantalla (girar = siguiente/anterior, click = apretar, largo = atrás); el touch aprieta los botones directo. En `handleNavEvent` los eventos que vienen del touch llevan `navTouch`, así que el mismo evento puede hacer cosas distintas según el origen. En listas (grillas, ajustes, tiles), el botón **<** es una parada más entre el último ítem y el primero (`navBackState` / `navBackFocused()`). Las pantallas que leen la cola por su cuenta (reproductor, slideshow, timelapse, editor de fecha) manejan su propio foco. Si agregás un botón a una pantalla, sumalo al foco y resaltalo al dibujarla.
- **Video:** `taskCapture` → pool en PSRAM → `recFrameQueue` → `taskRecorder` escribe el AVI en la SD junto con el audio I2S. `recPoolFree` aplica backpressure. Un clip cortado (sin energía o sin SD) se repara al montar la SD (`recoverInterruptedVideo()`, con la marca en NVS `rec`/`open` y `flush()` periódico); si cambiás el formato del AVI, mantené la recuperación en línea.
- **Display:** doble buffer ping-pong entre captura y display, coordinado con `std::atomic`. Con un efecto por software, la captura le pasa el frame a `taskFx` (`dispFxBusy`) y esa tarea lo publica al display.
- **Fuentes:** para las FreeSans usar `uiFont()`, no `tft.setFont()`: pone el tamaño de texto en 1 (si no, heredan el `setTextSize` de otra pantalla).
- **Pantalla:** todas las pantallas usan el panel completo de 480×320. La geometría (rectángulos `UiRect`, constantes `VF_*`, `*_BTN`, `*Rect()`) está en `shared.h` y la usan tanto el dibujo como `translateTouch()`, para que no se desincronicen. Los componentes comunes (encabezado con botón atrás, tiles, botones) están en `ui_widgets.cpp`. Botones de tamaño dedo (≥ ~60 px). Las pantallas de cámara tienen el preview de 320×240 a la izquierda (bandas de 40 px arriba: fotos restantes; abajo: GRID / TMR / DATE / FX o el tiempo de grabación) y una columna de botones a la derecha; `taskDisplay` la redibuja al volver a la cámara desde otra pantalla.

## Reglas que no hay que romper
1. **TFT, SD y touch comparten el bus SPI.** Todo acceso a `SD.*`, `tft.*` o al touch desde una tarea va dentro de `spiMutex`. El touch se lee con el driver SPI de **Arduino** (el mismo de la SD), **no** con `Touch_XPT2046` de LovyanGFX: ese reescribe registros del bus y rompía las escrituras de la SD al grabar.
2. **Hardware ILI9488:** su pin SDO/MISO **no se conecta**, porque no libera la línea y bloquea la SD. El panel se configura con `readable = false`: nunca leer de la pantalla.
3. **Nada específico del panel fuera de `display_config.h`.** Los layouts usan `SCREEN_*` y constantes compartidas entre dibujo y touch.
4. **Sincronización A/V:** la grabación se limita a `TARGET_FPS` (en `taskCapture`); cada frame lleva todo el audio capturado desde el anterior (bloques de tamaño variable, sin rellenar con ceros, que suena a "pops") y `endAVI()` deriva la velocidad del video de la duración del audio. El buffer DMA del I2S (`initMicrophone()`) tiene que cubrir las demoras de la SD. Si tocás algo de esto, verificá un AVI real (duraciones de audio y video iguales).
5. **Memoria:** los buffers grandes van en PSRAM (`ps_malloc`) y se reservan una vez en el boot. Nada de allocs grandes en los loops de las tareas.
6. **Estado compartido entre núcleos:** usar `std::atomic` o primitivas FreeRTOS.
7. **Agregar un estado:** sumarlo a `AppState` y manejarlo en `taskInput`, `taskDisplay` y `taskCapture`. El shutter corto siempre tiene que poder volver a IDLE (`emergencyExitToIdle`).
8. **Agregar un setting:** campo en `CameraSettings`, load/save en NVS (`settings.cpp`), su fila en la UI y actualizar `SETTINGS_ID_COUNT` (ids) y `SETTINGS_COUNT` (filas visibles), y `SETTINGS_ORDER` (los ids nuevos van al final; el orden en pantalla lo da esa tabla; un id puede no tener fila, como Effect y Self Timer, que están en la barra del viewfinder). Las claves NVS tienen 15 caracteres o menos y no se renombran (romperían los settings guardados).
9. **Agregar un ítem al menú principal:** actualizar `MENU_MAIN_ITEMS`.
10. Si cambiás el formato de AVI o EXIF, mantené consistentes los offsets y tamaños, y verificá el archivo resultante (VLC, `exiftool`, MediaInfo).
11. **El SCL del DS3231 es el pin del shutter (GPIO 5).** No quedan pines libres. El bus I²C se abre solo unos milisegundos (`busBegin`/`busEnd` en `rtc.cpp`) y después el pin vuelve a `INPUT_PULLUP`; mientras tanto `rtcBusActive` hace que `taskInput` ignore el shutter. No dejar el bus abierto ni leer el RTC periódicamente. El SDA va en GPIO 4 (ex LED flash, que se quitó).

## Convenciones
- Logs por `Serial.printf` con prefijo de módulo: `[TFT]`, `[REC]`, `[WIFI]`, `[EXIF]`, `[ERR]`…
- Flags de debug en `shared.h` (`DEBUG_INPUT`, `DEBUG_BOOT_DELAY`, `DEBUG_TOUCH`, `DEBUG_PERF`): dejarlos en 0 al commitear. `DEBUG_TOUCH` y `DEBUG_PERF` se pueden activar sin editar: `PLATFORMIO_BUILD_FLAGS=-DDEBUG_PERF=1`.
- Comentarios del código en inglés, explicando el *por qué*. La documentación del fork (`AGENTS.md`, `PLAN.md`) va en español.
- Al cambiar comportamiento visible para el usuario o el cableado, actualizar `README.md`.
- Commits chicos y descriptivos, en inglés.
