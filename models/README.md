# Modelos 3D

Registro de las piezas imprimibles del fork y de las medidas de los componentes con las que se diseñaron. Medidas en mm.

Los modelos de la carcasa original (pantalla de 2", ST7789) se quitaron el 2026-11-28; siguen en el repo de origen ([barkinsarikartal/ESP32-Camera](https://github.com/barkinsarikartal/ESP32-Camera)).

## Modelos

| Archivo | Qué es | Estado |
|---|---|---|
| [`tft35_bezel.scad`](tft35_bezel.scad) | Marco frontal de la pantalla de 3,5", paramétrico (OpenSCAD). Es la fuente: se edita este. | Sin imprimir |
| [`tft35_bezel.stl`](tft35_bezel.stl) | El mismo marco exportado con los parámetros por defecto. 102,6 × 60,9 × 7,9. | Sin imprimir |

Regenerar el STL después de cambiar el `.scad` (OpenSCAD en macOS: `brew install --cask openscad@snapshot`; la cask estable está deshabilitada en Homebrew):

```bash
openscad -o models/tft35_bezel.stl models/tft35_bezel.scad
```

### Marco frontal de la pantalla (`tft35_bezel`)

- Enmarca el vidrio por delante; el PCB del módulo queda detrás, dentro de una pared perimetral que termina al ras de su cara trasera.
- Ventana = área activa + 0,5 por lado, con chaflán de 45° de 1,5 en la cara frontal para que el dedo llegue a los píxeles del borde. No está centrada en el marco porque el área activa no está centrada en el PCB (el margen ancho queda del lado de los pines).
- 4 postes, uno por agujero del PCB, que apoyan sobre la cara frontal del PCB. Alto = vidrio (4,2) + 0,1, para que el tornillo nunca apriete el vidrio. Están recortados donde tocarían el vidrio.
- Insertos M3 de calor en los postes, desde atrás; tornillos M3×6 desde atrás, pasando por el PCB.
- Se imprime boca abajo (el frente sobre la cama), sin soportes.

Parámetros por defecto:

| Parámetro | Valor | Nota |
|---|---|---|
| `plate_t` (placa frontal) | 2,0 | |
| `wall_t` (pared) | 2,0 | |
| `fit` (juego alrededor del PCB y del vidrio) | 0,3 | |
| `boss_gap` (alto del poste por encima del vidrio) | 0,1 | |
| `boss_d` (diámetro del poste) | 7,5 | |
| `insert_hole_d` (agujero del inserto) | 4,0 | Insertos M3 de 4,6–5,0 de diámetro exterior: agujero de 4,0–4,2 (~0,5 menos que el inserto) |
| `insert_len` (largo del inserto) | 4,0 | Agujero ciego de `insert_len` + 0,5. Para los M3×5,75 de la carcasa original: `insert_len = 5.75` y `plate_t = 2.6` (si no, el `assert` corta el render) |
| `window_margin` | 0,5 | |
| `window_chamfer` | 1,5 | |

## Componentes

### Pantalla 3,5" ILI9488 SPI con touch (MSP3520 / Hosyond)

Fuente: plano oficial "LCM OUTLINE" MSP3520 V1.0 (2024-04-17), [LCDWiki](https://www.lcdwiki.com/3.5inch_SPI_Module_ILI9488_SKU:MSP3520) → [`MSP3520_Size.pdf`](https://www.lcdwiki.com/res/MSP3520/MSP3520_Size.pdf). Tolerancia sin indicar: ±0,2.

Referencias: X sobre el lado de 98 (los pines en el extremo +X), Y sobre el lado de 56,34, origen en la esquina del PCB opuesta a los pines.

| Qué | Medida |
|---|---|
| PCB | 98,00 × 56,34, espesor 1,60 |
| Agujeros de montaje | 4 × Ø3,20 (pad Ø4,70); centros a 3,00 de los lados cortos y 3,42 de los largos; separación 92,00 × 49,50 |
| Vidrio: contorno del backlight (LCD BL) | 84,96 ±0,2 de largo, desde X = 6,54 (termina en X = 91,50) |
| Vidrio: contorno del touch (RTP OD) | 84,36 ±0,2 de largo, desde X = 6,64 |
| Vidrio: lado corto | **No legible** en el plano (cortado en el PDF). Centrado en el PCB. El diseño usa 55,0; medirlo |
| Área visible del touch (RTP VA) | 77,84 × 50,56, desde X = 9,05 |
| Área activa del touch (RTP AA) | 77,24 × 49,96, desde X = 9,35 |
| Área activa del LCD (píxeles, LCD AA) | 73,44 × 48,96, desde X = 9,95; centrada en Y (a 3,69 de cada lado largo) |
| Capas sobre la cara frontal del PCB | cinta 0,50 + LCD 2,50 ±0,1 + touch 1,20 = **4,20** |
| Componentes en la cara trasera | 3,00 máx. (SMD) |
| Espesor total sin el header | 5,80 (PCB + capas) |
| Header de pines | 14 pines, paso 2,54 (13 × 2,54 = 33,02), a 2,00 del borde +X; el pin 1 a 11,66 del borde. Alto del header 11,17; alto total con el header 14,18 |
| Ranura SD del módulo | En la cara trasera. No se usa (ver el README principal) |
| Peso | 57 g con touch |

### Seeed XIAO ESP32-S3 Sense

| Qué | Medida |
|---|---|
| Placa sola | 21 × 17,8 |
| Con la placa de expansión (cámara, mic, microSD) | ~21 × 17,8 × 15 |

La cámara OV2640 va en un flex: su posición depende de cómo se doble. Medidas nominales de Seeed, no verificadas con calibre.

### Encoder EC11

Medidas típicas (varían según el fabricante; no verificadas):

| Qué | Medida |
|---|---|
| Cuerpo | ~12 × 12, alto 6,5–7 sin el eje |
| Rosca | M7 × 0,75, 5–7 de largo |
| Eje | Ø6, en D o partido (moleteado), largo 15 / 20 / 25 |
| Módulo KY-040 (opcional) | PCB ~32 × 19 |

Perilla imprimible para eje partido: [MakerWorld #2430821](https://makerworld.com/tr/models/2430821-ec11-encoder-knob-split-shaft).

### Botón de disparo

Pulsador táctil de 6 × 6, altura 4,3–13 según el modelo. Botón imprimible (tapa de 18 para pulsador de 6): [MakerWorld #628744](https://makerworld.com/tr/models/628744-18mm-button-assembly-for-6mm-push-buttons).

### Otros

| Qué | Medida |
|---|---|
| microSD | 15 × 11 × 1 (en la ranura de la XIAO Sense) |
| LED | 3 o 5 (sin definir) |
| Batería Li-ion | Sin definir (ej.: una 503035 mide 5 × 30 × 35) |
| Insertos M3 de calor | Típicos: diámetro exterior 4,6–5,0, largo 4 / 5,7; agujero 4,0–4,2 |
