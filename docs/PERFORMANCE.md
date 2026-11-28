# Mediciones de performance

Mediciones en el hardware real del fork: XIAO ESP32-S3 Sense (OV2640), pantalla ILI9488 3.5" por SPI a 40 MHz y SD por SPI a 20 MHz. La pantalla, la SD y el touch comparten el bus. Las fechas son las de la medición.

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

## Descartado

- SD a más de 20 MHz: ganancia chica, riesgo de corromper la SD.
- Cambiar el modo de la cámara sin reiniciarla (RGB565 ↔ JPEG): el driver no lo soporta de forma segura.
- SPI de la pantalla a 80 MHz o a 16 bits: el ILI9488 no lo soporta.
- Agrupar varios frames por cada uso del mutex al grabar: frena el preview y no ahorra bytes.
- Sacar el doble init de la pantalla: hace falta porque el pin de reset no está conectado.
