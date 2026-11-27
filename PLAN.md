# Plan de trabajo del fork (temporal)

> Archivo de trabajo. Se borra cuando estén cerrados todos los puntos.
> Estado: puntos 1, 2, 3 (salvo 3c y el rediseño), 4, 5 y 7 implementados y compilando. **Falta la prueba en hardware.**
> Orden de ejecución: 0 → 1 → 2 → … → 8 (el touch va al final).

---

## 🔔 Checklist para la primera prueba en el dispositivo
> Claude: cuando el usuario diga que va a probar en la placa, recordale esta lista completa.

**Antes de cablear**
- [x] Extensión pioarduino IDE instalada en la Mac.
- [x] Haber compilado al menos una vez en la Mac sin errores.
- [ ] Cablear el ILI9488 según la tabla del README:
  - VCC→3.3 V, GND→GND, CS→GPIO 1, RESET→GPIO 3, DC/RS→GPIO 2, SDI(MOSI)→GPIO 9, SCK→GPIO 7, LED→3.3 V.
- [ ] ⚠️ **SDO(MISO) del módulo SIN CONECTAR.** El ILI9488 no libera esa línea y bloquearía la SD.
- [ ] T_* (touch) y SD_* del módulo sin conectar por ahora.
- [ ] Puente **J1** (al lado de U1): si la pantalla no prende o titila con 3.3 V, revisar si hay que soldarlo para saltear el regulador. No está confirmado.

**Al flashear**
- [ ] Elegir el entorno `ili9488` (barra de VS Code, o `pio run -e ili9488 -t upload`).
- [ ] Abrir el monitor serie a 115200. Al arrancar debe aparecer `[TFT] Display: ILI9488 3.5in (480x320 panel, UI 320x240)`.

**Qué verificar**
- [ ] La interfaz se ve centrada, con el borde negro limpio (sin basura en los bordes).
- [ ] Colores: si salen en negativo → `pcfg.invert`; si rojo y azul están cambiados → `pcfg.rgb_order` (`src/display_config.h`).
- [ ] FPS del viewfinder (overlay en pantalla): anotar el valor. Se espera menos que con el ST7789.
- [ ] La SD se detecta (punto verde) con la pantalla conectada.
- [ ] Sacar una foto, grabar un video corto, abrir la galería y reproducir el video.
- [ ] Entrar a WiFi Transfer: la red `ESP32-Camera` aparece **abierta**, el QR conecta sin password y se puede descargar un archivo desde el navegador.
- [ ] Portal → "WiFi settings": poner un password, reconectar con el password nuevo y verificar que la pantalla y el QR muestran los datos nuevos. Después, Settings → **Reset WiFi** → la red vuelve a `ESP32-Camera` abierta.
- [ ] Hora: abrir el portal (el monitor serie muestra `[WIFI] Clock set from browser: …`), salir, sacar una foto y verificar con `exiftool` que `DateTimeOriginal` es la hora actual y que no hay `Artist`. Verificar que la fecha de modificación del archivo también es la actual.
- [ ] El video nuevo abre en VLC/MediaInfo sin el campo Artist (solo Software y Comment).
- [ ] Seguridad: `http://192.168.4.1/api/download?file=../x.jpg` o `?file=sub/x.jpg` → 400.
- [ ] El arranque ya no muestra `github/barkinsarikartal`.
- [ ] Si algo falla en ejecución, probar la plataforma de respaldo `55.03.313` (Arduino 3.3.x; la URL está comentada en `platformio.ini`).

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
- [ ] Probar en la placa con la pantalla original o la nueva (ver punto 1).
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
- Los STL de la carcasa (`models/`) no van a servir para la pantalla de 3.5".

**Decisiones pendientes:**
- [x] Pinera confirmada con la foto. Es un módulo tipo MSP3520 de 14 pines (T_IRQ, T_DO, T_DIN, T_CS, T_CLK, SDO, LED, SCK, SDI, DC/RS, RESET, CS, GND, VCC), con su propia ranura SD (no se usa).

**✅ Implementado (2026-11-27), pendiente de prueba en hardware:**
- `src/display_config.h` (nuevo): pines del TFT, clase `LGFX` por pantalla y constantes `SCREEN_W/H` y `UI_W/H`. Es el único lugar con `#if` de pantalla.
- `platformio.ini`: entornos `ili9488` (por defecto) y `st7789`.
- Estrategia A: en el ILI9488, la UI de 320×240 se dibuja en una **ventana centrada** (un offset del panel en LovyanGFX), con borde negro. No se tocó ninguna coordenada de la UI.
- SPI del ILI9488 a 40 MHz (el ST7789 sigue a 80 MHz).
- README: tabla de cableado del ILI9488.
- Los dos entornos compilan.

**A verificar en la placa:**
- [ ] Que la imagen salga centrada y con el borde negro limpio.
- [ ] Colores: si salen invertidos → `pcfg.invert`; si rojo y azul están cambiados → `pcfg.rgb_order` (en `display_config.h`).
- [ ] FPS del viewfinder (sale en el overlay) y que no se corte la grabación.
- [ ] Que la SD funcione con la pantalla conectada (SDO desconectado).
- [ ] Puente J1 si se alimenta con 3.3 V.
- [x] **Mantener las dos pantallas.** Se elige al compilar:
  - `platformio.ini` con una sección común `[env]` y dos entornos, `[env:st7789]` y `[env:ili9488]`, que solo agregan `-DDISPLAY_ST7789` o `-DDISPLAY_ILI9488`.
  - Uso: `pio run -e ili9488 -t upload`, o elegir el entorno en la barra de VS Code. `default_envs` define cuál se usa si no se indica ninguno.
  - En el código, los `#if` quedan concentrados en **un solo archivo** (p. ej. `src/display_config.h`): la clase LGFX de cada panel, más constantes de layout (`SCREEN_W`, `SCREEN_H`, offsets, tamaños). El resto del código usa esas constantes, sin `#if` desparramados. Solo se agregan `#if` puntuales donde un layout cambie de verdad.
- [x] Estrategia de layout: **A primero** (que funcione) e iterar después.
- [ ] (Iteración B) Elegir la estrategia del viewfinder y rehacer los layouts para 480×320 usando `SCREEN_W/H`.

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
- [ ] (Pospuesto para el rediseño de la UI) Un segundo QR con la URL `http://192.168.4.1`: mostrar los dos a la vez o elegir con un botón.
- **Ya se hace así hoy:** la pantalla de emparejamiento muestra a la izquierda el SSID, el password y la IP en texto, y a la derecha el QR.
- [x] Ajustarla para que lea las credenciales guardadas en NVS. Escapa los caracteres especiales del URI y elige la versión del QR según el largo.
- [ ] Rediseñarla para 480×320 (punto 1).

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
- [x] README: decía `/pic_N.jpg` pero el código usa `/hd_pic_N.jpg`, y faltaba `exif_writer.cpp` en la tabla. Corregido, y ya documenta el WiFi configurable y la hora. Falta actualizarlo con la pantalla nueva y el touch.
- [x] Hora desde el celular: al abrir el portal, el navegador manda su hora local a `POST /api/time` → `settimeofday()` (TZ en UTC = hora local de pared). El EXIF usa esa hora si es válida (posterior a 2024) y, si no, la fecha de compilación. Se pierde al apagar (no hay RTC).

## 8. Interfaz touch, con el rotary encoder opcional (al final)
**Hardware:** el touch de este tipo de módulos es **resistivo, con controlador XPT2046 por SPI**. Usa el mismo bus, más `T_CS` y, opcionalmente, `T_IRQ`. LovyanGFX lo soporta (`Touch_XPT2046`).

**Problema de pines:** la XIAO tiene 11 pines usables y **hoy están los 11 ocupados** (1–9, 43, 44). `T_CS` necesita uno libre:
- Si no hay encoder, se liberan 6, 43 y 44 → alcanza para `T_CS` y `T_IRQ`.
- Si se quieren encoder y touch a la vez, hay que liberar otro pin (por ejemplo, el del LED, GPIO 4) o usar un expansor.
- [ ] Decidir: ¿encoder y touch excluyentes, elegidos al compilar, o los dos a la vez?

**Diseño:**
- [ ] Una capa de input que unifique encoder, touch y shutter. Las pantallas reaccionan a acciones (ir atrás, seleccionar, siguiente…), no al dispositivo concreto.
- [ ] Calibración del touch resistivo, guardada en NVS.
- [ ] El botón de shutter físico se mantiene.
- [ ] Revisar pantalla por pantalla qué botones en pantalla hacen falta:
  - [ ] Viewfinder (idle): botón de menú; ¿botón de disparo en pantalla?
  - [ ] Menú principal: tocar el ítem.
  - [ ] Selector de galería (fotos / videos).
  - [ ] Grilla de galería: tocar la miniatura, flechas o deslizar para cambiar de página, botón atrás.
  - [ ] Detalle de foto: anterior y siguiente, borrar, atrás.
  - [ ] Detalle y reproducción de video: play/pausa, stop, atrás.
  - [ ] Confirmación de borrado (Cancelar / Borrar).
  - [ ] Settings: lista con scroll, botones − / + al editar, guardar y cancelar, atrás.
  - [ ] Confirmación de "Reset Counter".
  - [ ] Timelapse: pausa y stop.
  - [ ] Slideshow: pausa y salir.
  - [ ] Cuenta regresiva del self-timer: cancelar.
  - [ ] Pantalla WiFi / QR: botón salir.
  - [ ] Grabación de video: ¿botón stop en pantalla?
