# Plan de trabajo del fork (temporal)

> Archivo de trabajo. Se borra cuando estén cerrados todos los puntos.
> Estado (2026-11-28): todo implementado y probado en la placa salvo lo que sigue sin marcar.
> Orden de ejecución: 0 → 1 → 2 → … → 8 (el touch va al final).

---

## 🔔 Checklist para la primera prueba en el dispositivo
> Claude: cuando el usuario diga que va a probar en la placa, recordale esta lista completa.

**Antes de cablear**
- [x] Extensión pioarduino IDE instalada en la Mac.
- [x] Haber compilado al menos una vez en la Mac sin errores.
- [x] Cablear el ILI9488 según la tabla del README:
  - VCC→3.3 V, GND→GND, CS→GPIO 1, RESET→3.3 V, DC/RS→GPIO 2, SDI(MOSI)→GPIO 9, SCK→GPIO 7, LED→3.3 V.
- [x] ⚠️ **SDO(MISO) del módulo SIN CONECTAR.** El ILI9488 no libera esa línea y bloquearía la SD.
- [x] ⚠️ **Cambio de cableado (touch):** RESET de la pantalla → **3.3 V** (ya no a GPIO 3). T_CS→GPIO 3, T_CLK→GPIO 7, T_DIN→GPIO 9, T_DO→GPIO 8, T_IRQ sin conectar.
- [x] SD_* del módulo sin conectar.
- [x] Puente **J1**: no hizo falta, la pantalla funciona con 3.3 V.

**Al flashear**
- [x] Elegir el entorno `ili9488` (barra de VS Code, o `pio run -e ili9488 -t upload`).
- [x] Abrir el monitor serie a 115200. Al arrancar debe aparecer `[TFT] Display: ILI9488 3.5in (480x320 panel, drawing 480x320)`.

**Qué verificar**
- [x] La interfaz se ve centrada, con el borde negro limpio (sin basura en los bordes). (2026-11-28)
- [x] Colores OK (2026-11-28). Pendiente opcional: bajar un poco el contraste. Si salen en negativo → `pcfg.invert`; si rojo y azul están cambiados → `pcfg.rgb_order` (`src/display_config.h`).
- [x] FPS del viewfinder: **11,1 estable** con SD (2026-11-28). Sin SD oscila 5–10 porque el monitor de SD reintenta montar cada ~3 s y retiene el bus SPI ~600 ms. El negro tiene light bleeding: es del panel TN, no del firmware.
- [x] La SD se detecta (punto verde) con la pantalla conectada.
- [x] Sacar una foto, grabar un video corto, abrir la galería y reproducir el video.
- [x] Touch: Settings → Touch Calib, después probar cada pantalla con el dedo (ver punto 8).
- [x] Entrar a WiFi Transfer: la red `ESP32-Camera` aparece **abierta**, el QR conecta sin password y se puede descargar un archivo desde el navegador.
- [ ] Portal → "WiFi settings": poner un password, reconectar con el password nuevo y verificar que la pantalla y el QR muestran los datos nuevos. Después, Settings → **Reset WiFi** → la red vuelve a `ESP32-Camera` abierta.
- [ ] Hora: abrir el portal (el monitor serie muestra `[WIFI] Clock set from browser: …`), salir, sacar una foto y verificar con `exiftool` que `DateTimeOriginal` es la hora actual y que no hay `Artist`. Verificar que la fecha de modificación del archivo también es la actual.
- [x] El video nuevo abre en VLC/MediaInfo sin el campo Artist (solo Software y Comment).
- [ ] `camera.local` (punto 11): ver su lista "A verificar en la placa".
- [ ] Seguridad: `http://192.168.4.1/api/download?file=../x.jpg` o `?file=sub/x.jpg` → 400.
- [x] El arranque ya no muestra `github/barkinsarikartal`.
- [ ] Mejoras del punto 9 (2026-11-28): ver su lista "A verificar en la placa".
- [ ] **DS3231 y LED flash quitado (punto 11, 2026-11-29):** cablear el módulo y seguir su lista "A verificar en la placa".
- [ ] Arreglos de la revisión del punto 10 (2026-11-28): ver su lista "A verificar en la placa".
- [ ] **Actualización de firmware por WiFi (2026-12-13):** con la cámara en WiFi Transfer, (1) subir `.pio/build/ili9488/firmware.bin` desde el portal → barra de progreso en la pantalla, se reinicia sola y arranca en el visor; (2) `pio run -e ili9488 -t upload --upload-port camera.local` con la Mac en la red de la cámara (si el firewall pregunta, permitir Python); (3) subir un archivo que no sea firmware (p. ej. una foto renombrada a `.bin`) → "UPDATE FAILED" y la cámara sigue con el firmware anterior; (4) cortar el WiFi a mitad de una subida → falla y vuelve a la pantalla del QR; (5) durante la subida, el botón atrás y el encoder no salen de la pantalla.
- [ ] **Pestaña Files del portal (2026-12-13):** navegar carpetas (incluida `/.thumbs`), descargar un archivo cualquiera, borrar un archivo suelto, varios seleccionados y una carpeta entera (la confirmación dice cuántos archivos tiene); con `/.thumbs` grande, verificar que no se reinicia la cámara ni se traba la pantalla. Después, Photos/Videos y la galería de la cámara siguen bien (las miniaturas se regeneran).
- [ ] **Foco del encoder (2026-12-13):** en cada pantalla, girar recorre todos los botones (resaltados en cian) y se llega a **<**; click los aprieta y la pulsación larga sigue volviendo. Visor: GRID/TMR/DATE/FX/MENU (el foco arranca en MENU); en FX, click → amarillo, girar cambia el efecto, click sale. Grillas y ajustes: **<** entre el último ítem y el primero. Vista de foto/video: girar pasa fotos y antes de la primera va a **<**. Reproductor (pausa/STOP), slideshow (girar pasa fotos, antes de la primera aparece **<**), timelapse (Pause/Stop/<), editor de fecha (campos, OK, <; click en un campo para editarlo). Verificar que el touch sigue igual en todas.
- [ ] **Screen Flip (2026-12-13):** la pantalla arranca girada 180° (por defecto On). Settings → Screen Flip → Off y OK: la pantalla vuelve a la orientación anterior y el touch sigue acertando en cada botón; volver a On. Con la pantalla girada, Touch Calib y después verificar los toques (la calibración se guarda en la orientación normal). Revisar que el visor, la galería, el reproductor y la pantalla WiFi se vean derechos.
- [ ] **Batería (2026-12-13):** cablear según la sección "Battery" del README (masa desde `OUT−` del TP4056, no `B−`; polaridad de las pads `BAT+`/`BAT−` de la XIAO). Verificar: arranca con la batería sola y la pantalla prende (VCC y LED a 3V3); el interruptor apagado la apaga; con el interruptor apagado el TP4056 carga (LED rojo → azul/verde); grabar un video de un par de minutos a batería sin reinicios (el monitor serie muestra `[BOOT] Reset reason` si hubo un brownout).
- [x] (No hizo falta) Si algo falla en ejecución, probar la plataforma de respaldo `55.03.313` (Arduino 3.3.x; la URL está comentada en `platformio.ini`).

---

## 0. Entorno de compilación y pruebas (prerrequisito)
**PlatformIO no es un simulador.** Es el sistema de build: descarga el compilador, el framework (Arduino-ESP32) y las librerías; compila el firmware; lo flashea por USB, y abre el monitor serie. Nada de eso emula la placa.

Formas de probar:
| Opción | Qué cubre | Qué no cubre |
|---|---|---|
| **Hardware real** (principal) | Todo: cámara, mic, SD, pantalla, WiFi | — |
| **Wokwi** (simulador, extensión de VS Code + `wokwi-cli`) | Simula XIAO ESP32-S3, SD, botones, encoder y WiFi | **No simula la cámara OV2640**, y no tiene ILI9488 (sí ILI9341). Sirve solo para probar menús y lógica sin cámara |
| **Tests unitarios `pio test -e native`** | Lógica pura en la PC: AVI writer, EXIF, validación de nombres y de credenciales | Nada de hardware |
| Navegador en la PC/celular | El portal web contra la placa real | — |

- [x] PlatformIO instalado en la VM Linux de Claude (solo para compilar; no tiene acceso al USB de la placa). El proyecto **compila sin cambios de código** con las versiones más nuevas (ver punto 2).
  - Detalle del entorno: el registro de PlatformIO está bloqueado ahí, así que plataforma, herramientas y librerías se bajan desde GitHub. `tool-scons` se armó a mano desde PyPI.
- [x] Extensión **pioarduino IDE** instalada en VS Code en la Mac (2026-11-27). Se eligió porque la plataforma fijada en `platformio.ini` es la de pioarduino: misma gente, combinación probada. `.vscode/extensions.json` ahora recomienda solo pioarduino y marca `platformio.platformio-ide` como no deseada (las dos juntas chocan).
- [x] Primera compilación en la Mac (`ili9488`): OK (2026-11-27).
- [x] Primer arranque en la placa (2026-11-28), solo XIAO + cámara, sin pantalla ni SD: flashea, arranca con Arduino 4.0/IDF 6.1, la cámara inicializa, se arma el EXIF (164 bytes), PSRAM libre ~7,2 MB, sin reinicios en 20 s. Los `nvs_open failed: NOT_FOUND` del primer boot son normales (namespaces todavía vacíos).
- [x] Probar en la placa con la pantalla original o la nueva (ver punto 1).
- [ ] (Más adelante) Sumar tests `native` para la lógica pura y, opcionalmente, un GitHub Action que compile.

## 1. ⭐ Adaptar a la pantalla Hosyond 3.5" ILI9488 (320×480, SPI, touch) — PRIORIDAD
Primero solo la pantalla; el touch va en el punto 8.

**Datos y riesgos conocidos:**
- LovyanGFX soporta el ILI9488 (`Panel_ILI9488`). Hay que cambiar la clase `LGFX` de `shared.h`: panel, resolución y rotación.
- **MISO / SDO:** el ILI9488 **no libera la línea MISO** cuando no está seleccionado. Como la SD comparte el bus, **no hay que conectar el SDO/MISO de la pantalla**. Solo se necesita para leer de la pantalla, cosa que la app no hace. El `T_DO` del touch sí va a MISO (punto 8).
- **Ancho de banda:** por SPI, el ILI9488 trabaja a 18 bits por píxel (3 bytes en vez de 2) y la pantalla tiene el doble de píxeles. Mandar un frame completo es ~3 veces más caro que hoy → **el viewfinder va a bajar de FPS**. Hay que medirlo.
- **Layout:** toda la UI está pensada en coordenadas fijas para 320×240 apaisado. Opciones:
  - A) Rápida: dibujar en 320×240 centrado, con bordes. Sirve para validar el hardware.
  - B) Correcta: rehacer los layouts para 480×320 (menús, galería con más miniaturas, ajustes, QR).
- **Viewfinder:** la cámara entrega 320×240 (QVGA). Opciones: mostrarlo 1:1 con bordes, escalarlo (cuesta CPU) o pedir HVGA 480×320. Esta última obliga a agrandar `DISP_BUF_SIZE` (300 KB por frame RGB565) y usa más PSRAM.
- **Alimentación:** VCC a 3.3 V, porque con batería el pin de 5 V de la XIAO se apaga. Backlight (`LED`) a 3.3 V o a un GPIO.
- **Pines:** se reutilizan los de la pantalla actual (CS 1, DC 2, RST 3, SCK 7, MOSI 9). La ranura SD del módulo no se usa; sigue la de la XIAO.
- Los STL de la carcasa original se quitaron de `models/` (2026-11-28); hay un marco frontal nuevo para la de 3.5" (ver `models/README.md`).

**Decisiones pendientes:**
- [x] Pinera confirmada con la foto. Es un módulo tipo MSP3520 de 14 pines (T_IRQ, T_DO, T_DIN, T_CS, T_CLK, SDO, LED, SCK, SDI, DC/RS, RESET, CS, GND, VCC), con su propia ranura SD (no se usa).

**✅ Implementado (2026-11-27), pendiente de prueba en hardware:**
- `src/display_config.h` (nuevo): pines del TFT, clase `LGFX` por pantalla y constantes `SCREEN_W/H` y `UI_W/H`. Es el único lugar con `#if` de pantalla.
- `platformio.ini`: entornos `ili9488` (por defecto) y `st7789` (el `st7789` se quitó después; ver más abajo).
- Estrategia A (primera versión, ya reemplazada por el rediseño B): en el ILI9488, la UI de 320×240 se dibujaba en una **ventana centrada** (un offset del panel en LovyanGFX), con borde negro.
- SPI del ILI9488 a 40 MHz.
- README: tablas de cableado del ILI9488 (hoy en la sección "Wiring").
- Los dos entornos compilan.

**A verificar en la placa:**
- [x] Que la imagen salga centrada y con el borde negro limpio.
- [x] Colores: si salen invertidos → `pcfg.invert`; si rojo y azul están cambiados → `pcfg.rgb_order` (en `display_config.h`).
- [x] FPS del viewfinder (~11) y que no se corte la grabación (arreglado; ver punto B).
- [x] Que la SD funcione con la pantalla conectada (SDO desconectado).
- [x] Puente J1 si se alimenta con 3.3 V (no hizo falta).
- [x] **Mantener las dos pantallas.** Se elige al compilar:
  - `platformio.ini` con una sección común `[env]` y dos entornos, `[env:st7789]` y `[env:ili9488]`, que solo agregan `-DDISPLAY_ST7789` o `-DDISPLAY_ILI9488`.
  - Uso: `pio run -e ili9488 -t upload`, o elegir el entorno en la barra de VS Code. `default_envs` define cuál se usa si no se indica ninguno.
  - En el código, los `#if` quedan concentrados en **un solo archivo** (p. ej. `src/display_config.h`): la clase LGFX de cada panel, más constantes de layout (`SCREEN_W`, `SCREEN_H`, offsets, tamaños). El resto del código usa esas constantes, sin `#if` desparramados. Solo se agregan `#if` puntuales donde un layout cambie de verdad.
- [x] Estrategia de layout: **A primero** (que funcione) e iterar después.
- [x] **Solo ILI9488** (2026-11-28): se quitó el entorno `st7789` y su código; el hardware original queda en el repo de origen.
- [x] (Iteración B) Rediseño a 480×320, pantalla por pantalla, con botones de tamaño dedo (terminado 2026-11-28, probado en la placa salvo lo marcado):
  - [x] Viewfinder (2026-11-28): preview 320×240 1:1 a la izquierda + columna de 160 px con estado (FPS / REC, SD, versión), disparo grande y MENU. Tocar el preview no hace nada. Sigue en ~11 FPS. Probado en la placa.
  - [x] Menú principal: 5 tiles; se quitó Exit, el botón atrás es una parada más del encoder.
  - [x] Galería: selector, grilla 4×3, detalle de foto y video (Delete en el encabezado; ahora se pueden borrar videos), confirmación de borrado.
  - [x] Settings (y la advertencia de Reset Counter).
  - [x] WiFi con dos QR (punto 3c). Salir vuelve al menú.
  - [x] Timelapse (vuelve al menú), self-timer, calibración, mensajes. Se quitó el splash de arranque (~1,7 s menos).
  - [ ] Probar en la placa: reproducción de video, slideshow y self-timer (el resto ya se probó).
  - [x] Se quitó la ventana de 320×240. La calibración vieja del touch se convierte sola (`cal` → `calp`).
- [x] Grabación: preview a 1/2 (240×160) en vez de 1/4; el tiempo va debajo del preview y la columna sigue mostrando FPS.
- [x] Bug del STOP al grabar: el touch (driver SPI de LovyanGFX) dejaba el bus mal configurado y la SD fallaba; ahora se lee con el driver SPI de Arduino, con prioridad 5 y espera de 40 ms por el bus.
- [x] Setting **Photo Quality** (ex JPEG Quality): ahora aplica a todas las fotos (antes las normales usaban 12 fijo) y tiene 3 opciones con nombre: Normal (12), High (8), Best (4, por defecto). El video quedó fijo en 12 (`VIDEO_JPEG_QUALITY`): se probó un setting Video Quality y la calidad casi no cambiaba los FPS, así que se quitó. Fotos HD medidas: q4 59 KB, q8 37 KB, q12 30 KB; captura 1,4 s (reinicio de la cámara + exposición) y escritura en SD ~0,15 s en todos los casos.
- [x] STOP al grabar: un toque se medía ~0,6 s más largo (el touch lee ~5 veces/s con el bus ocupado) y contaba como pulsación larga. Ahora cualquier pulsación que empieza durante la grabación la corta.
- [x] **FPS de grabación (2026-11-28):** el límite era el preview, que ocupaba el bus SPI que necesita la SD. Dibujándolo 1 de cada 2 frames (`REC_PREVIEW_EVERY`): q12 5,0 → **9,0 FPS**, q30 5,5 → **10,4 FPS** (el techo es `TARGET_FPS` = 10). El peso del frame casi no influía (q8 4,6 / q30 5,5 FPS antes del cambio). Quedó en **1 de cada 3** (preview ~3 FPS, elegido por el usuario) y la grabación **limitada a exactamente 10 FPS** (`TARGET_FPS`): con 1 de cada 3 la cámara llegaba a 12 FPS, y como el header del AVI declara 10 y cada frame lleva 0,1 s de audio, eso daba video en cámara lenta con huecos de silencio. Medido: 9,8 FPS.
- [x] AVI nuevo verificado (`vid_17.avi`, 2026-11-28, con un script propio porque no hay ffprobe/MediaInfo): tamaño RIFF correcto, 105 frames de video y 105 bloques de audio, video 10,500 s = audio 10,500 s, `idx1` consistente, INFO solo con ISFT/ICMT (sin IART). Solo 1 de 105 bloques de audio es silencio (el arranque del micrófono). Falta escucharlo en VLC.
- [x] **Audio dinámico** (2026-11-28): el usuario escuchaba "pops". Causa: cada frame llevaba exactamente 0,1 s de audio y el faltante se rellenaba con ceros (46 de 105 bloques en `vid_17.avi`, 12,6 % del audio), y el buffer DMA (160 ms) se desbordaba con las demoras de la SD. Ahora cada frame lleva todo el audio capturado (tamaño variable, sin relleno), el DMA guarda 320 ms y `endAVI()` calcula la velocidad del video a partir de la duración del audio (rate/scale con resolución de 1/1000 fps). Verificado en `vid_18.avi`: video 12,220 s = audio 12,220 s, 0 muestras de relleno, sin saltos entre bloques; el usuario confirma que se escucha bien.
- [x] **Revisión de performance con sub-agentes (2026-11-28)**, lote 1 aplicado:
  - Arranque: se quitaron `delay(2000)` (sin motivo), `delay(1000)` (esperaba el monitor serie) y `delay(100)` → ~3 s menos hasta el viewfinder.
  - Bug: la grabación se corta sola antes de llenar el índice del AVI (`MAX_AVI_FRAMES` = 9000, ~15 min); antes seguía grabando con el índice incompleto.
  - Galería ordenada con `qsort` (el insertion sort caía en su peor caso con el orden de FAT).
  - `idx1` del AVI escrito en bloques de 8 KB (antes 4 escrituras por entrada → segundos al cortar un video largo). **Falta verificar un AVI nuevo con el script/VLC (regla 10).**
  - Se quitó el `vTaskDelay(20)` del calentamiento de la foto, pero la medición no cambió (sigue en 1,4 s): `fb_get` ya esperaba cada frame, así que no sumaba tiempo. Lo que manda son los 15 frames de calentamiento en HD (~80 ms cada uno). Para bajarlo habría que usar menos frames (riesgo: exposición sin estabilizar).
- [x] Lote 2 aplicado (2026-11-28, el usuario lo probó en la placa): el "PIC SAVED" queda en pantalla mientras se reinicia la cámara (mínimo 800 ms) en vez de esperar 1 s y recién después reiniciarla; el watchdog de la cámara (cada 30 s en el viewfinder) re-aplica los ajustes y reinicia AEC/AGC/AWB por SCCB en vez de reiniciar la cámara (ya no congela ~0,4 s; si vuelve el tinte verde, restaurar `initCamera()` ahí); `/api/preview` lee cada foto de una sola vez a PSRAM. Después:
  - [x] Medición del viewfinder (`DEBUG_PERF`): `fb_get` 77 ms, copia 12 ms, envío SPI 47 ms → el límite era la cámara. **XCLK 20 → 24 MHz: 11,1 → 14,8 FPS** en el viewfinder y foto 1,40 → 1,19 s; el video sigue en ~9,8 FPS. Probado en la placa.
  - [x] SD a más de 20 MHz: descartado (decisión del usuario; ganancia chica, riesgo de corromper la SD).
  - [x] Caché de miniaturas en PSRAM (página ya vista 4,45 s → 52 ms). **Se quitó después** (decisión del usuario): con las miniaturas guardadas en la SD ya no hacía falta y liberó ~1,5 MB de PSRAM. Ahora la miniatura de una foto se genera al sacarla (~0,44 s, durante el cartel) y las del timelapse al guardarlas. Mediciones completas en `docs/PERFORMANCE.md`.
  - [x] Primera carga medida (`DEBUG_PERF`): fotos ~300 ms de decodificación por miniatura (tjpgd recorre todo el JPEG aunque reduzca a 1/8), videos ~178 ms de lectura (recorrer los chunks hasta el frame 12). Arreglos: `extractAVIFrame` usa el índice `idx1` (lectura 178 → ~70 ms, con fallback al recorrido) y las miniaturas se guardan en `/.thumbs/<archivo>.t` (12,7 KB, se valida con el tamaño del original, se borran con el archivo). Resultado tras reiniciar: página de fotos 4,3 s → **0,43 s**, de videos 3,7 s → **0,47 s**; la primera vez que se ve un archivo cuesta ~70 ms más (se guarda la miniatura).
  - [x] Decodificador JPEGDEC (2026-11-28): foto 1,33 → 0,71 s, video a velocidad real saltando frames, miniaturas de video al cortar la grabación y miniaturas livianas en el portal. Detalle en `docs/PERFORMANCE.md`.
  - [ ] Menos frames de calentamiento de la foto (hoy 15 ≈ 1,2 s): riesgo de exposición sin estabilizar.
- [ ] Hubo **un reinicio inesperado** en modo WiFi (no se repitió). Ahora el arranque loguea `[BOOT] Reset reason`; si vuelve a pasar, ver si fue brownout.

## 2. Versiones (`platformio.ini`)
Estrategia acordada: **arrancar con las versiones más nuevas** y bajar solo si algo no compila o no funciona. Fijar la combinación que funcione.

| Paquete | A probar primero | Respaldo (época del autor) |
|---|---|---|
| Plataforma | pioarduino última (`61.04.00` / `55.03.313`) | pioarduino `55.03.38` |
| LovyanGFX | 1.3.0 | 1.2.21 |
| esp32-camera | 2.2.0 | 2.1.6 |
| ESPAsyncWebServer (ESP32Async) | 3.12.1 | 3.11.0 |
| AsyncTCP (ESP32Async) | 3.6.1 | 3.4.10 |
| QRCode (ricmoo) | 0.0.1 | 0.0.1 |

- El código necesita **Arduino-ESP32 3.x (IDF 5)**: usa `driver/i2s_pdm.h`. La plataforma oficial `espressif32` de esa época traía Arduino 2.x. Por eso conviene pioarduino, que además es lo que recomienda `.vscode/extensions.json`.
**Resultado de la primera prueba (2026-11-27), compilación OK:**
- Plataforma pioarduino `61.04.00` → Arduino-ESP32 **4.0.0** (IDF 6.1), GCC 15.2.
- LovyanGFX 1.3.0, esp32-camera 2.2.0, ESPAsyncWebServer 3.12.1, AsyncTCP 3.6.1 y QRCode 0.0.1. **Sin warnings.**
- RAM 19.2 %, Flash 38.1 %.
- ⚠️ **Único ajuste necesario:** GCC 15 compila C en modo C23 (`-std=gnu23`), y `ricmoo/QRCode` define su propio `bool` → error. Se arregla con `build_unflags = -std=gnu23` + `build_flags = -std=gnu17`. Solo afecta a los archivos C, no al C++.
- ⚠️ En el registro, `ESPAsyncWebServer` depende de `ESP32Async/AsyncTCP`, así que hay que usar los nombres `ESP32Async/*`.
- Falta: **probar en la placa** (compila ≠ funciona). Si algo falla en ejecución, bajar a pioarduino `55.03.313` (Arduino 3.3.x).

- Pasar las librerías del servidor web de `me-no-dev/*` a `ESP32Async/*`, que es donde se mantienen hoy.
- Revisar si `esp32-camera` como librería choca con la que ya trae el core de Arduino 3.x.
- [x] Versiones fijadas en `platformio.ini` (las de la tabla, columna "A probar primero"). Lo que falta para cerrar este punto es la prueba en hardware.

## 3. Credenciales WiFi
**Qué son:** el SSID y el password de la **red propia que crea la cámara** (modo Access Point). Es la red a la que se conecta el celular o la PC para entrar al portal en `http://192.168.4.1`. Solo existe mientras estás en el menú "WiFi Transfer".

### 3a. Nuevos valores por defecto ✅ (2026-11-27)
- [x] SSID: `ESP32-Camera`.
- [x] Password: se cambió la decisión. La red **arranca abierta** (sin password) y el password se configura desde el portal. El QR usa `T:nopass` cuando es abierta.
- [x] Quitar el password del comentario de `qr_render.cpp`.

### 3b. Cambiar nombre y password desde el portal web ✅ (2026-11-27)
- NVS: namespace `wifi`, claves `ssid` y `pass`. Endpoints `GET/POST /api/wifi` (el GET nunca devuelve el password). El AP se reinicia unos 1,5 s después de responder, desde una tarea propia.
- [x] Guardar el SSID y el password en NVS (memoria persistente). Los `#define` quedan solo como valores por defecto.
- [x] Nueva sección "Configuración WiFi" en el portal, más un endpoint (p. ej. `POST /api/wifi`) que valide: SSID de 1 a 32 caracteres, password de 8 a 63 (o vacío si se permite red abierta).
- [x] Al guardar, avisar que la red se reinicia con los datos nuevos: el celular se desconecta y hay que reconectarse.
- [x] Opción **"Reset WiFi"** en Settings del dispositivo, que vuelve al SSID y password por defecto.

### 3c. QR con nombre y password visibles
- **Qué hace el QR:** codifica `WIFI:S:<ssid>;T:WPA;P:<password>;;`, el formato estándar que reconocen las cámaras de iOS y Android. Al escanearlo, el celular ofrece "Conectarse a la red" sin tipear nada. **Solo conecta a la red; no abre el portal.** Después hay que entrar a `http://192.168.4.1` a mano.
- [x] (Pospuesto para el rediseño de la UI) Un segundo QR con la URL `http://192.168.4.1`: mostrar los dos a la vez o elegir con un botón.
- **Ya se hace así hoy:** la pantalla de emparejamiento muestra a la izquierda el SSID, el password y la IP en texto, y a la derecha el QR.
- [x] Ajustarla para que lea las credenciales guardadas en NVS. Escapa los caracteres especiales del URI y elige la versión del QR según el largo.
- [x] Rediseñarla para 480×320 (punto 1).

## 4. Quitar los metadatos de autor ✅ (2026-11-27)
- [x] EXIF de las fotos: quitar el tag `Artist` (`exif_writer.cpp`). Hay que ajustar la cantidad de entradas de IFD0 (de 5 a 4) y los offsets.
- [x] AVI: quitar el chunk `IART` (`avi_writer.cpp`) y ajustar `infoPayload`.
- [x] Pantalla de arranque: se quitó la línea `github/barkinsarikartal`.
- Nota: el copyright de `LICENSE` se mantiene, porque lo exige la licencia MIT.

## 5. Servidor web (`src/wifi_server.cpp`)
Puerto 80. No tiene autenticación aparte del password de la red.
| Ruta | Método | Qué hace |
|---|---|---|
| `/` | GET | Página web del administrador de archivos (HTML/JS en `INDEX_HTML`) |
| `/api/info` | GET | Espacio total, usado y libre de la SD |
| `/api/files` | GET | Lista los `.jpg` y `.avi` |
| `/api/download?file=` | GET | Descarga el archivo, con barra de progreso |
| `/api/preview?file=` | GET | Miniatura: la foto, o un cuadro del video a ~1.2 s |
| `/api/delete?file=` | DELETE | Borra un archivo. El borrado múltiple y "borrar todo" llaman a esta ruta varias veces |
- [x] Validar `file` (`validateFileParam`, responde 400): solo archivos de la raíz con extensión `.jpg`/`.avi`, sin `..`. Antes se podía leer o borrar cualquier archivo de la SD.
- [x] Endpoint de configuración WiFi (punto 3b). También `POST /api/time` (punto 7).

## 6. AGENTS.md — ✅ hecho
- [x] `AGENTS.md` escrito: build y pruebas, mapa de archivos, arquitectura, reglas que no hay que romper y convenciones. Remite a este `PLAN.md` para ver el estado.
- No hace falta `CLAUDE.md`: Claude Code lee `AGENTS.md` solo cuando no existe un `CLAUDE.md`. Si alguna vez se agrega uno, tiene que empezar con `@AGENTS.md`.

## 7. Otros temas detectados
- [x] README: decía `/pic_N.jpg` pero el código usa `/hd_pic_N.jpg`, y faltaba `exif_writer.cpp` en la tabla. Corregido, y ya documenta el WiFi configurable y la hora. El 2026-11-28 se reescribió con la pantalla nueva, el touch y el cableado en tablas (sección "Wiring").
- [x] Hora desde el celular: al abrir el portal, el navegador manda su hora local a `POST /api/time` → `settimeofday()` (TZ en UTC = hora local de pared). El EXIF usa esa hora si es válida (posterior a 2024) y, si no, la fecha de compilación. Se pierde al apagar (no hay RTC).
- [x] (Mejora) **Mantener la fecha y hora al apagar** → implementado con un DS3231 (punto 11). Opciones que se evaluaron:
  - **Módulo RTC con pila (DS3231 o PCF8563 + CR2032) por I²C: la solución real.** Mantiene la hora años sin batería; se setea al sincronizar desde el portal. Necesita 2 GPIO (SDA/SCL) y hoy están los 11 ocupados: hay que decidir cuáles liberar (candidato: el LED flash en GPIO 4 + otro). El I²C de la cámara (SCCB) no sale a pines accesibles.
  - Complemento barato: guardar la última hora conocida en NVS y restaurarla al arrancar (no avanza mientras está apagada, pero evita fechas de 1970 / de compilación).
  - Alternativas descartadas por ahora: "apagado" por software con deep sleep (el reloj interno deriva minutos por día y gasta batería); NTP conectándose al WiFi de casa (solo funciona donde haya red conocida).

## 8. Interfaz touch + rotary encoder — ✅ implementado y probado el touch (2026-11-28); el encoder y el shutter físico siguen sin probar
**Decisiones:**
- [x] Encoder y touch **a la vez**. Para tener `T_CS` se liberó **GPIO 3**: el RESET del ILI9488 va a 3.3 V y la pantalla se resetea por software (SWRESET + init de nuevo en `initDisplay()`). `T_IRQ` no se conecta: el touch se lee por polling cada 20 ms.
- [x] Se hizo primero sobre la UI de 320×240; con el rediseño B (480×320) las zonas de `translateTouch()` se movieron junto con cada layout (usa los mismos rectángulos de `shared.h`).
- (Al principio era solo para `ili9488`; el 2026-11-28 se quitó el soporte del ST7789.)

**Diseño (`src/touch_input.cpp`):**
- [x] Capa única: `taskTouch` convierte el touch en gestos y los pone en `inputEventQueue`. `taskInput` traduce cada tap/swipe a los eventos del encoder de esa pantalla (`translateTouch()`) y los procesa con la misma máquina de estados (`handleNavEvent()`, extraída de `taskInput` sin cambios de lógica).
- [x] Mantener presionado (>600 ms) = long press del encoder = "atrás" universal. Botón **<** arriba a la izquierda en los menús.
- [x] Tocar el **botón de disparo en pantalla** = shutter físico (tap = foto, 1 s = grabar; durante la grabación, tocar el cuadrado rojo = parar; durante el self-timer, tocar en cualquier lado = cancelar). Tocar el preview no hace nada. La columna derecha tiene también **MENU**.
- [x] Calibración de 4 puntos con ajuste afín por mínimos cuadrados (resuelve ejes invertidos/cambiados), en NVS (`touch`/`calp`, en coordenadas del panel; la vieja `cal` de la ventana 320×240 se convierte sola). Settings → **Touch Calib** (id 16, última fila).
- [x] Shutter físico sin cambios.
- Pantallas (zonas en `translateTouch()` y los rectángulos de `shared.h`): menú (tocar tile), selector de galería (dos tiles), grilla (miniatura, botones Prev/Next o swipe para paginar), detalle de foto/video (zonas laterales: anterior / siguiente; botón Delete en el encabezado; centro = reproducir en video), confirmación de borrado (botones Cancel / Delete), settings (tocar fila; al editar: botones − / + y OK en el encabezado; ▲/▼ o swipe vertical para scroll), WiFi (solo el botón atrás), reproducción (botones pausa y STOP en la columna derecha; tocar en otro lado = pausa), slideshow (tap = pausa, swipe = anterior/siguiente, atrás = salir), timelapse (botones Pause / Stop), self-timer (tocar en cualquier lado = cancelar).

**A verificar en la placa:**
- [x] Cablear: T_CS→GPIO 3, T_CLK→GPIO 7, T_DIN→GPIO 9, T_DO→GPIO 8, T_IRQ sin conectar, **RESET de la pantalla→3.3 V**.
- [x] La pantalla inicializa bien sin pin de reset, también tras flashear sin cortar la alimentación. (2026-11-28)
- [x] El monitor serie muestra `[TOUCH] XPT2046 polling started`. Sin calibrar, `[TOUCH] No calibration stored…`. (2026-11-28)
- [x] Calibración OK (2026-11-28). El mapeo por defecto venía con los dos ejes invertidos; se corrigió con lecturas reales (raw ~900–3400). Se agregó el atajo **mantener MENU 3 s** en el viewfinder, porque llegar a la fila con el touch sin calibrar era difícil. Log de debug: `PLATFORMIO_BUILD_FLAGS=-DDEBUG_TOUCH=1`.
- [ ] Recorrer cada pantalla con touch (hecho) y con **encoder** (pendiente: el encoder y el shutter físico todavía no se cablearon). La SD sigue funcionando con el touch en el bus (TFT + SD + touch).
- [x] FPS del viewfinder con el polling del touch activo (debería bajar muy poco).
- [x] (No hizo falta) Ajustar umbrales en `touch_input.cpp` (`TOUCH_LONG_MS`, `TOUCH_SWIPE_MIN`, `TOUCH_MOVE_TOL`).

## 9. Mejoras de robustez y del viewfinder — ✅ implementado (2026-11-28), sin probar en la placa
Elegidas por el usuario de una lista de ideas.
- [x] **Recuperar videos cortados.** Al empezar a grabar, la ruta del clip queda en NVS (`rec`/`open`); `endAVI()` la borra solo si el archivo quedó completo (`RIFF` + tamaño correcto). El recorder hace `flush()` cada `AVI_FLUSH_FRAMES` (10 ≈ 1 s) para que el tamaño llegue al directorio de la FAT. Al montar la SD (o después de un `endAVI()` incompleto), `recoverInterruptedVideo()` recorre los chunks `00dc`/`01wb`, corta el archivo después del último chunk entero (`truncate()` de la VFS) y lo cierra con `endAVI()`. Suelta el bus cada 128 chunks; mientras corre no se puede grabar ("FIXING LAST VIDEO"). Si no tiene frames, lo borra.
- [x] **Monitor de SD sin tarjeta:** reintenta a los 3, 6, 12 y después cada 15 s (antes cada ~3 s, con el bus tomado ~600 ms). `sdRequestCheck()` fuerza un intento inmediato cuando se intenta sacar una foto, grabar o entrar a algo que necesita la SD.
- [x] **Barra inferior del viewfinder** (banda negra de 40 px bajo el preview): **GRID** (grilla de tercios dibujada dentro del frame, NVS `cam`/`vfgrid`) y **FX: <efecto>** (recorre `special_effect`, el mismo setting que Settings → Effect). Las zonas de toque suben 24 px dentro del preview para llegar a 64 px. Girar el encoder en el viewfinder también cambia el efecto. Solo en idle; grabando, la banda sigue mostrando el tiempo.
- [x] **Fotos restantes** arriba a la izquierda: espacio libre − 10 MB de reserva, dividido por (foto + miniatura), cada una redondeada al tamaño de cluster de la SD (leído con `f_getfree`). Usa el tamaño real de la última foto con esa calidad, si no la tabla medida (30/37/59 KB). Naranja con menos de 20.

**A verificar en la placa:**
- [ ] Grabar y cortar la energía a mitad de la grabación → al arrancar, el log muestra `[REC] Recovered …` y el video se reproduce (galería y VLC; duraciones de audio y video iguales, regla 10).
- [ ] Grabar y sacar la SD a mitad → `REC STOPPED / SD WRITE ERROR` (desde el punto 10 ya no se distingue "sacada" de "falló la escritura"); al volver a ponerla, se recupera el clip.
- [ ] FPS de grabación con el flush cada 1 s (`[REC] Actual FPS`, antes ~9,8).
- [ ] Sin SD: el viewfinder queda en ~14,8 FPS salvo un tirón cada ~15 s. Al poner la SD y apretar el disparador, se monta enseguida (puede hacer falta un segundo toque).
- [ ] GRID y FX con el dedo y con el encoder; que se recuerden tras reiniciar. Que el efecto se vea también en la foto HD.
- [ ] Contador de fotos: valor razonable y que baje al sacar una foto. Log `[SD] Cluster size: …`.
- [x] **Efectos** (2026-11-28): se probaron tonos propios (Vintage, Cyano, Cold, Noir, Faded) escribiendo los registros SDE del OV2640, pero en el panel no se distinguían de Gray, así que se quitaron. Quedan **None, Neg, Gray y Sepia**. NVS `fx` ahora guarda la posición en `FX_NAMES` (migración única `fxmig`: Sepia 6 → 3, los tintes Red/Green/Blue → None). Lección: `set_reg()` no sirve para el SDE (lee antes de escribir y la escritura no llega); hay que escribir con la secuencia del driver. Los efectos aplican al preview y a las fotos, **no al video** (`applySettings(s, false)`). El realce de saturación de "None" usa `set_reg()`: puede que nunca haya funcionado (sin verificar).
- [ ] Probar en la placa: Neg, Gray y Sepia en el preview y en la foto HD, y que el video se grabe sin efecto.
- [x] **Efectos por software** (2026-11-28, `sw_effects.cpp`): Vignette, Grain, Pixel (bloques 4×4, 6 niveles), Old (Sepia + viñeta + grano), Scanlines, Light Leak y GB Camera (dither 1-bit Bayer 4×4). Preview: por frame sobre el buffer RGB565. Foto HD: decodificar (JPEGDEC 1:1, ~0,87 s) → efecto (~0,7 s) → recomprimir con `fmt2jpg_cb` (2,2–4,2 s) → 400+ KB; si no entra en 512 KB se recomprime a calidad 60. `DISP_BUF_SIZE` pasó a 512 KB para que la galería abra esas fotos. Los tamaños (bloques, dither, grano, scanlines) se escalan ×4 en la foto para que se parezca al preview. El estimado de fotos restantes ignora las fotos con efecto.
  - Medido (benchmark al boot con `DEBUG_PERF`, 320×240): Pixel 10, Scanlines 25, Vignette 52, Light Leak 54, GB Camera 58, Grain 63, Old 70 ms. El costo es el cálculo (un bucle trivial ya cuesta ~10 ms en el core 1); RAM interna, `-O2` e IRAM ganaron poco. Con buena luz bajan el preview de ~15 a ~8–10 FPS.
  - [x] **Paso 2:** el efecto del preview corre en `taskFx` (core 0), en paralelo con el envío SPI del core 1 (antes estaba en `taskDisplay`, con el bus tomado). Sin tercer buffer: mientras `taskFx` trabaja, la captura descarta frames. Los buffers de `sw_effects.cpp` tienen mutex (preview y foto). El usuario lo probó con luz: OK (sin medición por serie). Pendiente opcional: abaratar el cálculo (tabla de ruido, sin bswap por píxel).
- [x] Encabezados FreeSans gigantes al entrar desde el viewfinder (heredaban `setTextSize(2/3)`): todas las fuentes FreeSans pasan por `uiFont()`, que pone el tamaño en 1.
  - [ ] Probar en la placa los 7 efectos en foto (tiempo, tamaño, que abran en galería, portal y slideshow).
- [x] **Tiempo de video restante** (2026-11-28): a la derecha de la banda superior (punto rojo + `9h12m` / `45 min`), con el bitrate de la última grabación (tamaño / duración, clips de 5 s o más) o ~135 KB/s hasta la primera. El contador de fotos ahora dice `80.081 photos` (sin "left", por espacio). Sin verificar en la placa.
- [x] **Tamaño de la SD** junto al estado en la columna (`SD 64GB`: GB decimales desde `SD.cardSize()`, como lo dice la tarjeta). Sin verificar en la placa.
- [x] **Botón TMR** en la barra del viewfinder (Off → 3 → 5 → 10 s) y el botón de efecto muestra solo el nombre. Effect y Self Timer salieron de Settings (15 filas; ids 5 y 13 y sus claves NVS sin cambios, `SETTINGS_ID_COUNT` = 17). Sin verificar en la placa.

## 10. Revisión de código: arreglos de bugs — ✅ implementado (2026-11-28), compila sin warnings, sin probar en la placa
Salieron de una revisión de todo `src/`.
- [x] **Lista de la galería entre núcleos:** la arman y la liberan `taskInput` y la lee `taskDisplay`. Ahora la protege `galleryListMutex` (solo para operaciones cortas de memoria). Las vistas, el reproductor y el slideshow copian la ruta con `galleryCopyPath()`, y el borrado usa `galleryRemoveEntry()`. Antes el shutter, o "atrás" durante una grilla lenta, podían liberar la lista mientras se usaba: uso de memoria liberada, o un puntero nulo y una división por cero en el slideshow (reinicio).
- [x] **Reproductor y slideshow:** al salir no pisan el estado si otra tarea ya lo cambió (`appStateTransition`, un compare-and-swap). El shutter durante la reproducción ahora vuelve a IDLE de verdad (regla 7).
- [x] **Inicio de grabación fallido** (no se pudo crear el AVI): se vuelve a poner la cámara en modo preview y aparece "SD WRITE ERROR". Antes el viewfinder mostraba basura.
- [x] **AVI corrupto:** saltar un chunk ya no puede dar la vuelta en 32 bits y repetir el mismo chunk para siempre con `spiMutex` tomado (`aviSkipChunk`).
- [x] **Settings con touch:** las flechas y el swipe cambian de página directamente. Antes mandaban 4 pasos del encoder: se perdía uno y daban la vuelta al llegar a los extremos.
- [x] **Modo WiFi:** un toque largo ya no sale del modo (cortaba a los clientes del portal). Se sale con el botón atrás.
- [x] **Shutter:** el chequeo de la SD ya no toma `spiMutex` con timeout. Con el bus ocupado, la foto o el video se descartaban sin mensaje.
- [x] **Grabación con la SD casi llena:** el recorder corta solo cuando quedan `SD_RESERVE_BYTES` libres (contados desde el espacio libre al empezar), para que `endAVI()` tenga lugar para INFO/idx1. El cartel dice "SD FULL!" o "SD WRITE ERROR", según el motivo real.
- [x] **Timelapse:** se detiene con "SD FULL!" o "NO SD CARD!" al llegar a la reserva, y descuenta el espacio de cada foto.
- [x] **Miniaturas:** se vuelve a crear `/.thumbs` si falta (antes quedaba un flag estático en `true` después de cambiar la tarjeta).
- [x] **Portal:** las filas de archivos se arman con el DOM (`textContent` y `addEventListener`), sin HTML con el nombre del archivo, para evitar XSS. `/api/files` suelta `spiMutex` cada 16 archivos y lista solo los nombres que acepta `validateFileParam`.
- [x] **Galería:** se ignoran los nombres que no entran en `GALLERY_NAME_LEN`. Antes se truncaban y no se podían abrir ni borrar.
- [x] **Slideshow** (encontrado al probar por serie): si el shutter libera la lista mientras carga una foto, el slideshow espera a que `emergencyExitToIdle()` ponga IDLE. Antes salía un instante a MENU_MAIN.

La prueba por serie usó una entrada de comandos temporal (shutter, encoder, toques), que ya se sacó del código.

**A verificar en la placa**
- [x] Reproducir un video y apretar el shutter (corto): tiene que volver al viewfinder. Mantenerlo apretado: tiene que empezar a grabar y frenar bien. ✅ por serie (2026-11-28): estados y logs correctos, sin reinicios; falta mirarlo en pantalla.
- [x] Slideshow: apretar el shutter varias veces justo cuando cambia la foto. No debe reiniciarse la placa. ✅ por serie (2026-11-28): estados y logs correctos, sin reinicios; falta mirarlo en pantalla. (11 intentos con distintos tiempos.)
- [x] Grilla de fotos sin miniaturas guardadas (borrar `/.thumbs`): apretar "atrás" mientras se dibujan. No debe colgarse ni reiniciarse. ✅ por serie (2026-11-28): estados y logs correctos, sin reinicios; falta mirarlo en pantalla. ("Atrás" y shutter en 7 momentos distintos.)
- [x] Borrar una foto y un video desde la galería: tienen que volver a la grilla correcta. ✅ por serie (2026-11-28): estados y logs correctos, sin reinicios; falta mirarlo en pantalla. (Se borraron solo archivos de prueba.)
- [x] Settings con el dedo: las flechas y el swipe avanzan de a una página y se frenan en el principio y en el final. ✅ por serie (2026-11-28): estados y logs correctos, sin reinicios; falta mirarlo en pantalla. (Índices 0→7→11→14 y 14→10→6→0.)
- [ ] Modo WiFi: dejar el dedo apoyado 1 s no tiene que salir. El botón atrás sí sale.
- [ ] Sacar la SD, volver a ponerla (o poner otra recién formateada) sin reiniciar y abrir la galería: se vuelve a crear `/.thumbs` y la segunda vez carga rápido.
- [ ] Portal: la lista, la descarga, el borrado individual, la selección múltiple y el borrado por lotes siguen funcionando.
- [ ] (Opcional) Con una SD casi llena: grabar hasta que corte solo con "SD FULL!", y verificar que el clip abre en VLC.
- [ ] (Opcional) SD protegida contra escritura: al intentar grabar aparece "SD WRITE ERROR" y el viewfinder sigue bien.

**Pendientes de la revisión (no se arreglaron)**
- Shutter y encoder a la vez en IDLE (una foto pendiente, o un deinit de la cámara desde otro núcleo).
- La salida del timelapse puede hacer un deinit de la cámara después de que otra tarea la reinició.
- El shutter no hace nada en modo WiFi (regla 7).
- El atajo de calibración puede dibujar Settings encima de la cruz.
- `/api/download` manda `Content-Length` y `chunked` a la vez.
- Una foto con efecto cerca de 512 KB se guarda, pero no se muestra (el EXIF la pasa del tope).
- Los videos de 1,2 s o menos no tienen miniatura (se pide el frame 12).
- `deinitMicrophone()` no está sincronizado con el recorder.
- Si el stop tarda, quedan frames viejos en `recFrameQueue`.

## 11. RTC DS3231 y fecha/hora desde Settings — ✅ implementado (2026-11-29), compila sin warnings, sin probar en la placa
Rama `feat/ds3231-rtc`.

**Decisiones (con el usuario):**
- No quedan GPIO libres. **SDA → GPIO 4** (se quitó el LED flash: no le interesaba) y **SCL → GPIO 5, compartido con el shutter.** Se descartó GPIO 0 (pad del botón BOOT): el usuario no quiere soldar sobre la placa.
- Por qué el shutter sirve como SCL: un botón solo baja SCL, y sin una condición START (SDA bajando con SCL alto) el DS3231 lo ignora. No se puede compartir con el SPI (los pull-ups de 4,7 kΩ degradan los 40 MHz), con los CS (generan START) ni con el encoder A/B (en cuadratura podrían armar una escritura).
- El bus se abre solo al arrancar (antes de crear las tareas) y al poner la hora (portal o Settings). `rtcBusActive` hace que `taskInput` ignore el shutter mientras tanto.
- Sin librería: `Wire` directo (7 registros BCD). Si el flag OSF está en 1 (pila agotada o nunca seteado), la hora se descarta.
- Módulo previsto: ZS-042 (38 × 22 × 14 mm). A 3,3 V su circuito de carga casi no carga la pila, pero conviene sacar la resistencia `201` (200 Ω) si se usa una CR2032.
- La batería LiPo (TP4056 + interruptor, sin GPIO) no entra en esta rama.
- El encoder del usuario es un **KY-040** (2026-11-30): el firmware no cambia (cuenta un paso por detent, en reposo con CLK y DT en alto). Su `+` va a **3V3**, nunca a 5 V. README, diagrama y `models/README.md` lo muestran así.

**Implementado:**
- `src/rtc.cpp` (nuevo): `rtcInitAtBoot()`, `clockSet()` (reloj del sistema + DS3231), `clockIsValid()`, `clockMakeTime()`.
- `/api/time` del portal ahora también escribe el DS3231.
- Settings → **Date & Time** (id 17, en la fila que era Flashlight): muestra la fecha y abre un editor (día / mes / año, hora : minuto) con − / + y OK. Encoder: girar = cambiar, click = siguiente campo, click en Minute = guardar. El shutter vuelve al viewfinder.
- Se quitó todo el código del LED flash (id 11 retirado; la clave NVS `flash` queda sin uso). El self-timer mantiene su segundo por dígito, sin el parpadeo.
- README: tabla de pines, cableado del DS3231 y diagrama `images/wiring.svg`.

**A verificar en la placa:**
- [ ] Sin el módulo: arranca normal, el log dice `[RTC] No DS3231 found…` y Settings → Date & Time avisa "No RTC module found".
- [ ] Con el módulo nuevo (OSF en 1): log `[RTC] DS3231 found, but its time is not set…`; la fila dice "Not set".
- [ ] Poner la hora desde Settings (touch y encoder), apagar, esperar un rato, prender: log `[RTC] DS3231 found, clock set to …` con la hora correcta.
- [ ] Abrir el portal: el log muestra `[WIFI] Clock set from browser` y `[RTC] DS3231 set to …`.
- [ ] Sacar una foto y verificar `DateTimeOriginal` con `exiftool`.
- [ ] **Shutter compartido:** foto, grabar (mantener) y salida de emergencia desde menús funcionan igual que antes. Apretar el shutter muchas veces no cambia la hora del RTC.
- [ ] Prender con el shutter apretado: arranca (puede quedar sin hora en ese arranque, sin colgarse).
- [ ] Self-timer: la cuenta sigue durando 1 s por dígito.

## 12. Fecha estampada en la foto — ✅ implementado (2026-11-29), compila sin warnings, sin probar en la placa
Pedido del usuario: la fecha "pegada" como en las fotos de rollo (ejemplo: `8 22 '94` naranja).
- **Decisiones:** abajo a la derecha; formato mes, día y año corto (`11 29 '26`, sin ceros a la izquierda); botón **DATE** en la barra del viewfinder (GRID / TMR / DATE / FX, zonas de toque de ≥ 60 px), NVS `cam`/`dstamp`. Sin hora válida no se estampa (el preview muestra `-- -- '--`). El timelapse no se estampa (3–5 s por foto no entran en intervalos de 5 s).
- **Costo:** la foto se decodifica, se le dibuja la fecha y se recomprime (el mismo camino que los efectos por software, `swEffectPhoto`): ~3–5 s más y un archivo más grande. Con un efecto por software se hace en la misma pasada.
- **Settings → Date Format** (id 18, NVS `datefmt`, debajo de Date & Time): **MM DD** (por defecto) o **DD MM**. El año siempre va al final. `SETTINGS_COUNT` pasó a 16.
- `src/date_stamp.cpp` (nuevo): dígitos de 7 segmentos, inclinados 18 %, núcleo naranja claro y dos capas de halo; el tamaño se escala con el ancho (preview 320 px, foto 1280 px). Se verificó el dibujo con una simulación en la PC.

**A verificar en la placa:**
- [ ] DATE prende y apaga, se recuerda tras reiniciar y los 4 botones de la barra responden bien al dedo.
- [ ] Preview: la fecha se ve abajo a la derecha; sin hora, `-- -- '--`.
- [ ] Foto con DATE: la fecha queda en el mismo lugar que en el preview; tiempo de guardado y tamaño (log `[FX] Photo …`). Que abra en la galería, el portal y el slideshow.
- [ ] Foto con DATE + un efecto por software (por ejemplo Old): la fecha queda naranja, sin el efecto encima.
- [ ] Settings → Date Format: cambiar a DD MM y ver que el preview y la foto pasan a `29 11 '26`; que se recuerde tras reiniciar.
- [ ] Con un JPEG que no entra en 512 KB se recomprime a calidad 60 (log), y la foto se guarda igual.

## 13. Portal en `http://camera.local` — ✅ implementado (2026-11-30), compila sin warnings (junto con los puntos 11 y 12), sin probar en la placa
- [x] Responder mDNS (`ESPmDNS`, incluido en Arduino-ESP32) con el nombre `WIFI_MDNS_HOST` (`shared.h`) y el servicio `_http._tcp` en el puerto 80. Arranca con el AP, se reinicia cuando el portal reinicia la red y se apaga al salir del modo WiFi (`startMdns()` en `wifi_server.cpp`).
- [x] La pantalla de emparejamiento muestra `camera.local` en vez de la IP. **El QR del portal sigue llevando la IP**: funciona en cualquier celular, resuelva `.local` o no.
- Decisión: no se agregó un `DNSServer` (portal cautivo) para los dispositivos sin mDNS; queda como opción si `camera.local` falla en Android.

**A verificar en la placa**
- [x] Compila sin errores ni warnings nuevos (`pio run -e ili9488`), 2026-12-01, al integrar `main` en `feat/ds3231-rtc`.
- [ ] El monitor serie muestra `[WIFI] mDNS: http://camera.local` al entrar a WiFi Transfer.
- [ ] `http://camera.local` abre el portal desde la Mac, el iPhone y un Android (Android viejo puede no resolver `.local`; ahí usar el QR o la IP).
- [ ] Cambiar el password desde el portal, reconectar y verificar que `camera.local` sigue funcionando (el mDNS se reinicia con el AP).
- [ ] Salir y volver a entrar a WiFi Transfer: `camera.local` sigue funcionando.
