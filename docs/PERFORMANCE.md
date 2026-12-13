# Mediciones de performance

Mediciones en el hardware real del fork: XIAO ESP32-S3 Sense (OV2640), pantalla ILI9488 3.5" por SPI a 40 MHz y SD por SPI a 20 MHz (desde el 2026-12-13, a 10 MHz: ver más abajo). La pantalla, la SD y el touch comparten el bus. Las fechas son las de la medición.

Para repetirlas, compilá con los logs de diagnóstico:

```bash
PLATFORMIO_BUILD_FLAGS=-DDEBUG_PERF=1 pio run -e ili9488 -t upload
```

`DEBUG_PERF` imprime una vez por segundo el desglose del viewfinder (`[PERF] fps … | fb_get … | copy … | push …`) y el tiempo de cada miniatura de la galería. Sin el flag quedan siempre los logs `SUCCESS! capture … ms, SD write … ms` (foto), `[REC] Actual FPS …` / `[REC] Audio … s -> video rate …` (video) y `[GAL] Grid page N: … ms` (galería).

## Resumen

| Qué | Antes | Ahora | Cambio |
|---|---|---|---|
| Viewfinder | 11,1 FPS | **14,8 FPS** | XCLK de la cámara 20 → 24 MHz |
| Grabación de video | ~5 FPS | **~9,8 FPS** (tope 10) | Preview de grabación 1 de cada 3 frames + ritmo fijo a 10 FPS |
| Audio del video | 12,6 % de relleno con ceros ("pops") | **0 %**, A/V iguales al ms | Bloques de audio de tamaño variable; FPS del video derivados del audio |
| Captura de foto | 1,40 s | **~1,2 s** | XCLK 24 MHz |
| Arranque | +3,1 s de `delay` | sin esperas fijas | Se quitaron `delay(2000/1000/100)` |
| Página de galería (fotos) | 4,3 s | **0,43 s** | Miniaturas guardadas en `/.thumbs` |
| Página de galería (videos) | 3,7 s | **0,47 s** | `idx1` + miniaturas guardadas |
| Volver a la cámara tras una foto | 1 s de espera + reinicio | reinicio durante el cartel (mín. 0,8 s) | Se superponen |
| Viewfinder cada 30 s | se congelaba ~0,4 s | sin cortes | Watchdog por SCCB, sin reiniciar la cámara |
| Abrir una foto en la galería | 1,33 s | **~0,71 s** | JPEGDEC en lugar de tjpgd, decodificación fuera del mutex |
| Slideshow (cada foto) | 1,37 s | **~0,66 s** | Ídem |
| Reproducción de video | 3,8 FPS en cámara lenta | **velocidad real** (~4 FPS mostrados) | JPEGDEC + saltar los frames atrasados |
| Miniaturas de video | al verlas por primera vez | al cortar la grabación (~0,27 s) | Copia del frame 12 durante la grabación |
| Miniaturas en el portal | foto entera (30–60 KB) | JPEG de ~3–4 KB | Se codifica la miniatura de `/.thumbs` |

## Viewfinder (2026-11-28)

Desglose por frame (QVGA RGB565 320×240):

| Etapa | XCLK 20 MHz | XCLK 24 MHz |
|---|---|---|
| Espera del frame de la cámara (`fb_get`) | 77 ms | 54 ms |
| Copia al buffer de pantalla | 12 ms | 12 ms |
| Envío por SPI (en otra tarea) | 47 ms | 47 ms |
| **FPS** | **11,1** | **14,8** |

- El límite es la cámara, no el SPI: 230 KB por frame a 40 MHz y 3 bytes/píxel = 47 ms → techo de ~21 FPS por SPI.
- 24 MHz es el máximo del OV2640. No hay más margen fácil en la cámara.
- **Los FPS dependen de la luz** (2026-11-28): con poca luz, la exposición automática alarga los frames. Mismo firmware: luz de interior al anochecer `fb_get` 145 → 190 ms (~5–6 FPS); apuntando a una lámpara, ~15 FPS. El firmware anterior da lo mismo en las mismas condiciones. Subir el tope de ganancia del viewfinder de 2× a 8× **no** ayudó (4,9 FPS), así que quedó en 2×. Para comparar mediciones, hacerlas con buena luz.
- El SPI de la pantalla no puede subir: el ILI9488 no acepta 80 MHz ni 16 bits por SPI.

## Grabación de video (HVGA 480×320 MJPEG + PCM 16 kHz)

Efecto del preview que se dibuja durante la grabación (comparte el bus con la SD):

| Preview | Calidad 12 | Calidad 30 |
|---|---|---|
| Todos los frames | 5,0 FPS | 5,5 FPS |
| 1 de cada 2 | 9,0 FPS | 10,4 FPS |
| 1 de cada 3 | 12,2 FPS (sin límite) | — |

- Quedó en **1 de cada 3** y la captura limitada a **10 FPS** exactos (`TARGET_FPS`). Medido: 9,5–9,8 FPS.
- La calidad JPEG del video casi no influye en los FPS (frames de 9,4 KB con q8 contra 5,3 KB con q30, con preview en todos los frames: 4,6 → 5,5 FPS). Quedó fija en 12.
- Audio: cada frame lleva todo el audio capturado (tamaño variable). Antes se rellenaba con ceros hasta 0,1 s: en un clip de 10,5 s, 46 de 105 bloques tenían relleno (12,6 % del audio). Ahora: `vid_18.avi`, 12,220 s de video = 12,220 s de audio, 0 relleno.
- Buffer DMA del micrófono: 160 → 320 ms, para cubrir las demoras de la SD.
- Flush del AVI cada 10 frames (~1 s, para poder recuperar el clip si se corta la energía): **sin medir todavía**; si `[REC] Actual FPS` baja de ~9,8, subir `AVI_FLUSH_FRAMES`.
- Escrituras en la SD: ~10 KB por frame (~5–8 % del bus). No son el cuello de botella; subir la frecuencia de la SD se descartó (25 MHz es el límite de la especificación).

## Fotos (HD 1280×720)

| Photo Quality | Peso | Escritura en SD |
|---|---|---|
| Best (4) | ~59 KB | ~140 ms |
| High (8) | ~37 KB | ~130 ms |
| Normal (12) | ~30 KB | ~160 ms |

- Captura: 1,40 s con XCLK 20 MHz → ~1,19 s con 24 MHz. Son el reinicio de la cámara en modo HD + 15 frames de calentamiento para la exposición. (Una medición aislada dio 1,68 s; la exposición automática tarda más con poca luz.)
- Después de guardar, la miniatura de la galería se genera en ~0,44 s mientras se muestra "PIC SAVED".

## Galería

Primera carga de una miniatura, antes de guardarlas en la SD:

| | Abrir | Leer | Decodificar |
|---|---|---|---|
| Foto (27–59 KB) | ~7 ms | 35–74 ms | **265–345 ms** |
| Video (frame 12) | ~7 ms | **~178 ms** → ~70 ms con `idx1` | ~155 ms |

- tjpgd recorre todo el JPEG aunque reduzca a 1/8: por eso decodificar es lo que pesa en las fotos. LovyanGFX ya usa el escalado nativo (1/2, 1/4, 1/8).
- Con miniaturas guardadas (`/.thumbs/<archivo>.t`, 12,7 KB): **~25 ms por miniatura**, página de 12 en **0,43 s** (fotos) y **0,47 s** (videos), también después de reiniciar.
- Se probó una caché en RAM (120 miniaturas, 1,5 MB de PSRAM): bajaba una página ya vista a 52 ms. Se quitó porque con las miniaturas en la SD no hacía falta.

## Decodificación JPEG (vista de foto, slideshow, reproducción)

Con tjpgd (`drawJpg` de LovyanGFX): abrir una foto 1,33 s, slideshow 1,37 s, frame de video 239 ms (3,8 FPS: los videos de 10 FPS se veían en cámara lenta).

Con JPEGDEC 1.8.5 (`src/jpeg_view.cpp`: decodifica al tamaño nativo más cercano y escala con bilineal):

| | Decodificar | Escalar | Enviar | Total |
|---|---|---|---|---|
| Foto 1280×720 (a 1/2 → 435×245) | 546 ms | 100 ms | 66 ms | **0,71 s** |
| Frame de video 480×320 (→ 320×213) | 120 ms | 64 ms | 42 ms | **226 ms** |

- El OV2640 genera JPEG **4:2:2** (`subsample 0x21`) y JPEGDEC solo tiene SIMD para 4:2:0 y 4:4:4: por eso la mejora es ~2× y no más.
- El escalado está limitado por la PSRAM (buffers de 300–460 KB): reducir las operaciones a una sexta parte solo lo bajó un 20 %.
- Reproducción: un reloj de reproducción saltea los frames atrasados, así el video dura lo real y conserva el tamaño (medido: 45 frames en 4,7 s, 17 mostrados). Alternativa descartada por el usuario: mostrar a 240×160 sin escalar (~10 FPS, más chico).
- La decodificación ya no retiene el mutex del bus (antes la vista de foto lo tenía 1,3 s).

## Descartado

- SD a más de 20 MHz: ganancia chica, riesgo de corromper la SD.
- **SD a 10 MHz (2026-12-13):** con el cableado soldado, a 20 MHz la SD devolvía respuestas corruptas al escribir (`sdWriteSectors(): Multi-block write failed (token=0xca)`) y fallaban todas las fotos; a 4 y 10 MHz escribe bien. A 10 MHz: foto de ~80 KB en ~130 ms, video a 9,68 FPS con audio sincronizado. Constante `SD_SPI_HZ` en `shared.h`. Las mediciones de arriba son con 20 MHz.
- Cambiar el modo de la cámara sin reiniciarla (RGB565 ↔ JPEG): el driver no lo soporta de forma segura.
- SPI de la pantalla a 80 MHz o a 16 bits: el ILI9488 no lo soporta.
- Agrupar varios frames por cada uso del mutex al grabar: frena el preview y no ahorra bytes.
- Sacar el doble init de la pantalla: hace falta porque el pin de reset no está conectado.

## Efectos por software (2026-11-28)

Benchmark al arrancar (`DEBUG_PERF`, `swEffectBenchmark`, 320×240 en PSRAM, sin otras tareas):

| Efecto | Preview |
|---|---|
| Pixel | 10 ms |
| Scanlines | 25 ms |
| Vignette | 52 ms |
| Light Leak | 54 ms |
| GB Camera | 58 ms |
| Grain | 63 ms |
| Old | 70 ms |

- El costo es el cálculo por píxel: el mismo efecto solo en RAM interna tardó igual, la copia PSRAM→RAM es casi gratis (5 KB en ~20 µs) y un bucle trivial ya cuesta ~10 ms por frame en el core 1. `-O2` + IRAM: −10–15 %.
- Desde el paso 2 el efecto del preview corre en `taskFx` (core 0), en paralelo con el envío SPI (core 1): con buena luz el preview se mantiene cerca de los FPS sin efecto mientras el efecto tarde menos que un frame (prueba visual del usuario, sin números por serie).
- Foto HD (1280×720) con efecto: decodificar ~0,87 s, efecto ~0,7 s, recomprimir 2,2 s (calidad 86) o 4,2 s si hay que repetir a calidad 60; archivo de ~400 KB con grano o dither.

