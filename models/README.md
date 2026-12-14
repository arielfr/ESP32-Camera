# Modelos 3D

Registro de las piezas imprimibles del fork y de las medidas de los componentes con las que se diseñaron. Medidas en mm.

Los modelos de la carcasa original (pantalla de 2", ST7789) se quitaron el 2026-11-28; siguen en el repo de origen ([barkinsarikartal/ESP32-Camera](https://github.com/barkinsarikartal/ESP32-Camera)).

## Modelos

| Archivo | Qué es | Estado |
|---|---|---|
| [`tft35_bezel.scad`](tft35_bezel.scad) | Parte de atrás de la cámara: marco de la pantalla de 3,5", del ancho de toda la caja, paramétrico (OpenSCAD). Es la fuente: se edita este. | Sin imprimir |
| [`tft35_bezel.stl`](tft35_bezel.stl) | El mismo marco exportado con los parámetros por defecto. 140 × 60,9 × 27,4 (con la pestaña de encastre; era 9,4 antes de sumarle 18 de fondo, 2026-12-13). | Sin imprimir |
| [`camera_front.scad`](camera_front.scad) | Frente de la cámara, soporte del lente, capuchón del disparador (botón y disco), perilla del encoder y aro del lente (seis piezas). Paramétrico; medidas de la XIAO del modelo 3D de Seeed. | En prueba de impresión (versión anterior); sin verificar con calibre |
| [`camera_front.stl`](camera_front.stl) | El frente exportado con los parámetros por defecto. 140 × 60,9 × 25. Incluye los 3 postes de la placa de soldar, la ranura del interruptor, los tacos de los tornillos de la caja, los soportes de la batería, el TP4056 y el DS3231, el agujero del encoder, el soporte del pulsador del disparador y los detalles de estilo (panel moleteado, visor, nombre grabado, anclajes de correa, anillo del disparador). | Impreso una vez (2026-12-06): la batería, el TP4056 y el DS3231 no entraban; corregido con las medidas de esa prueba, sin reimprimir |
| [`camera_mount.stl`](camera_mount.stl) | Soporte del lente: redondel bajo + bolsillo de la cámara, entra por atrás en el hueco del frente (sale de `camera_front.scad` con `part="mount"`). Ø30,6 × 7,5. | 1ª impresión: bolsillo muy ancho y muy alto (pegaba en el zócalo de la SD), juego del lente de más y placa muy justa a los costados. Ajustado, falta reimprimir |
| [`shutter_cap.stl`](shutter_cap.stl) | Capuchón del disparador: botón redondo de Ø11,5 × 5,4 que sale por la tapa de arriba, con dos pernitos abajo que se pegan al disco (`part="cap"`). Se imprime con la cara de arriba sobre la cama; puede ir en otro color. | Sin imprimir |
| [`shutter_disc.stl`](shutter_disc.stl) | Disco del capuchón (`part="disc"`): Ø15 × 1, con dos agujeros para los pernitos. Va adentro, sobre el pulsador, y no deja que el botón se salga. | Sin imprimir |
| [`lens_trim.stl`](lens_trim.stl) | Aro moleteado alrededor del lente: se pega en la cara del frente, alrededor del redondel del soporte (`part="trim"`). Ø34 × 2,2. | Sin imprimir |
| [`support_bar.scad`](support_bar.scad) / [`support_bar.stl`](support_bar.stl) | Barra que cruza la caja de la pared de abajo a la de arriba, pegada en los dos extremos, para sostener la placa perforada con la XIAO soldada (las esquinas del frente no la sujetan firme). 56,64 × 6 × 2 (largo = alto interior 56,94 − 0,3 de juego), cantos achaflanados 0,6. `bar_w` (≥ 5) y `bar_t` son parámetros. | Sin imprimir |
| [`encoder_knob.stl`](encoder_knob.stl) | Perilla moleteada del encoder, con pollera que tapa la tuerca (`part="knob"`). Ø24 × 10,3: sobresale 11 de la tapa. Se imprime boca abajo (la cara de arriba sobre la cama). | Sin imprimir |
| [`case_common.scad`](case_common.scad) | Contorno y pared compartidos (140 × 60,9, esquinas de R6 y borde redondeado de R2 en las dos caras, pared 2,0), posición de la pantalla y de los tornillos de la caja, y pestaña de encastre. Lo incluyen las dos piezas para que siempre coincidan. No genera STL. | — |

**Forma (2026-12-05):** la caja es más ancha que la pantalla (140 en lugar de 102,6, el mismo alto), como una cámara de rollo con una perilla en cada punta de la tapa de arriba. La pantalla y el lente van centrados; a cada costado de la pantalla queda una franja ciega. Mirando desde atrás (del lado de la pantalla): a la izquierda, el encoder colgado de la tapa con su perilla arriba; a la derecha, el disparador. Se eligió más ancha que más alta porque el KY-040 no entra debajo de la tapa de la caja anterior (cuelga 10,5 y ocupa 26 × 19) y una torre o una tapa elevada quedaban mal.

**Estilo (2026-12-05), todo de un color:** esquinas redondeadas (R6) y el borde de las dos caras redondeado (R2). En el frente: un panel moleteado (rombos) abajo y a los costados del lente, con una franja lisa arriba; una ventanita de visor y el nombre grabados en la franja (`name_text`, por defecto "ESP-CAM"); un aro moleteado alrededor del lente (pieza aparte, pegada); un anclaje de correa a cada costado y un anillo alrededor del disparador. Atrás, las dos franjas ciegas al costado de la pantalla llevan el mismo moleteado, debajo de la misma línea (la de la derecha es donde apoya el pulgar). Se descartaron, por feos o por pedido del usuario: el bicolor, la empuñadura saliente y la caja más fina (que obligaba a desoldar el EC11 del KY-040, sacar la placa perforada y soldar cables a la pantalla). La profundidad quedó en 33; el 2026-12-13 pasó a **51**, porque el marco suma 18 de fondo (ver el marco más abajo).

**Coordenadas** (las dos piezas, `case_common.scad`): X a lo largo de la caja, de izquierda a derecha visto desde atrás; Y hacia arriba; origen en la esquina de abajo a la izquierda del contorno. El frente mide Z desde su cara de adelante hacia adentro; el marco, desde su cara (la de atrás de la cámara) hacia adentro. El marco es el frente espejado solo en Z, así que X e Y son las mismas.

El marco va atrás y el frente adelante. **Unión:** 4 tornillos M3 avellanados (ISO 10642 / DIN 7991) **× 30** (eran × 12 antes de los 18 de fondo del marco) entran por la cara del marco, en sus franjas ciegas (dos por lado), pasan por tubos del marco y se enroscan en insertos M3 de calor en el frente (entran 4,3). Además, la pared del marco sigue 1,5 más allá del plano de la unión como una pestaña exterior (1,0 de espesor) que entra en un rebaje del borde del frente: las piezas se centran solas y la unión no se abre de costado. El rebaje es 0,2 más hondo que la pestaña, así que las piezas apoyan en el plano de la unión, no en la pestaña; por fuera queda una línea de 0,2. La pantalla va atornillada al marco (M3 × 6, insertos en el marco), así que queda en su lugar con la caja abierta.

Regenerar los STL después de cambiar un `.scad` (OpenSCAD en macOS: `brew install --cask openscad@snapshot`; la cask estable está deshabilitada en Homebrew). Si cambiás `case_common.scad`, regenerá los dos:

Con el moleteado, el motor CGAL de OpenSCAD tarda mucho: exportar con `--backend=Manifold` (unos segundos).

```bash
openscad --backend=Manifold -o models/tft35_bezel.stl models/tft35_bezel.scad
```

```bash
openscad --backend=Manifold -o models/camera_front.stl models/camera_front.scad
```

```bash
openscad -D 'part="mount"' -o models/camera_mount.stl models/camera_front.scad
```

```bash
openscad -D 'part="cap"' -o models/shutter_cap.stl models/camera_front.scad
```

```bash
openscad -D 'part="disc"' -o models/shutter_disc.stl models/camera_front.scad
```

```bash
openscad -D 'part="knob"' -o models/encoder_knob.stl models/camera_front.scad
```

```bash
openscad --backend=Manifold -D 'part="trim"' -o models/lens_trim.stl models/camera_front.scad
```

```bash
openscad -o models/support_bar.stl models/support_bar.scad
```

Con `-D 'part="assembly"'` se ve el frente con el soporte, el capuchón, la perilla y el aro puestos (solo para mirar, no para imprimir).

### Marco de la pantalla (`tft35_bezel`): la parte de atrás

- Una placa del tamaño de la caja con la ventana en el medio y una franja ciega a cada lado; una pared perimetral que sigue **18 más allá de la cara trasera del PCB de la pantalla** (`back_extra`) hasta el plano de la unión y, pasado eso, la pestaña de encastre.
- **Fondo extra (2026-12-13):** con la placa y la pantalla cableadas, los pines del header de la pantalla (8,38 detrás de su PCB) tocaban la placa perforada del frente. El marco suma 18 de fondo detrás del PCB, así que el header ya no entra en el frente (termina 9,6 antes de la unión) y el frente no cambia. Se pidieron al menos 15; son 18 para que los tornillos de la caja sean de un largo estándar (M3 × 30 = 12 + 18; uno de 27 no existe). Las costillas de los extremos del PCB llegan solo hasta su cara trasera, para que los cables del header pasen por encima.
- **Pantalla:** el PCB queda detrás de la placa, ubicado por las paredes de arriba y de abajo y por dos costillas en sus extremos cortos. El header de pines queda a la **derecha** (visto desde atrás): la ventana está centrada en la caja y el área activa no está centrada en el PCB, así que la pantalla entra de una sola forma.
- Ventana = área activa + 0,5 por lado, con chaflán de 45° de 1,5 en la cara para que el dedo llegue a los píxeles del borde.
- 4 postes, uno por agujero del PCB, que apoyan sobre la cara de adelante del PCB. Alto = vidrio (4,2) + 0,1, para que el PCB nunca apriete el vidrio. Están recortados donde tocarían el vidrio. Llevan insertos M3 de calor desde atrás; la pantalla se atornilla con M3 × 6 por los agujeros del PCB.
- **Paneles moleteados** en las dos franjas ciegas, como los del frente y hasta la misma altura (y = 41, `case_band_y1`), separados 6 de la ventana y con un círculo liso de R5 alrededor de cada tornillo. Pueden pasar sobre los postes de la pantalla: sus insertos terminan 1,8 debajo de la cara y el moleteado llega a 0,4.
- **Tornillos de la caja:** 4 tubos de Ø7 en las franjas ciegas, de la placa a la unión, con agujero pasante de Ø3,4 y avellanado a 90° (Ø6,4) en la cara; la cabeza queda 0,2 hundida. Con el fondo extra miden 25 de alto, así que cada uno va unido a la pared de su extremo (y los de abajo también a la pared de abajo) en vez de quedar suelto. Un `assert` verifica que `case_screw_len` entre ~4 en el frente.
- Se imprime boca abajo (la cara sobre la cama), sin soportes.

Parámetros por defecto:

| Parámetro | Valor | Nota |
|---|---|---|
| `plate_t` (placa frontal) | 2,0 | |
| `wall_t` (pared) | 2,0 | |
| `fit` (juego alrededor del PCB y del vidrio) | 0,3 | |
| `boss_gap` (alto del poste por encima del vidrio) | 0,1 | |
| `boss_d` (diámetro del poste) | 7,5 | |
| `insert_hole_d` / `insert_len` | 4,0 / 4,0 | Insertos M3 de la pantalla (4,6–5,0 de diámetro exterior: agujero ~0,5 menor). Agujero ciego de `insert_len` + 0,5 |
| `tube_d` / `end_rib_t` | 7,0 / 1,2 | Tubos de los tornillos de la caja; costillas en los extremos del PCB |
| `back_extra` / `case_screw_len` | 18,0 / 30 | Fondo detrás del PCB de la pantalla hasta la unión (para que el header no toque la placa perforada); largo de los tornillos de la caja que le corresponde (12 + `back_extra`) |
| `band_margin` / `band_gap` / `screw_island` | 4 / 6 / 5 | Paneles moleteados de atrás: margen y radio de sus esquinas, separación con la ventana, círculo liso alrededor de cada tornillo |
| `case_band_y1` / `knurl_pitch` / `knurl_depth` (en `case_common.scad`) | 41 / 2,2 / 0,4 | Moleteado de las dos piezas: borde de arriba de los paneles, paso y profundidad de los surcos. Se talla directo en la cara (sin panel hundido) para que los rombos apoyen en la cama desde la primera capa |
| `case_len` (en `case_common.scad`) | 140,0 | Largo de la caja. El alto sale de la pantalla |
| `case_r` / `case_fillet` (en `case_common.scad`) | 6,0 / 2,0 | Radio de las esquinas; borde redondeado de las dos caras (no más que la placa) |
| `case_screws` (en `case_common.scad`) | (6,5; 6,5), (6,5; 40,5), (133,5; 6,5), (133,5; 40,5) | Tornillos de la caja, pegados a las paredes de los extremos; en el frente cuelgan de las paredes. Los de arriba estaban en x = 14 y 126 como postes desde la placa; el de la izquierda no dejaba meter el KY-040 |
| `case_screw_d` / `case_csk_d` (en `case_common.scad`) | 3,4 / 6,4 | Agujero pasante y avellanado para M3 avellanado (cabeza de 6,0) |
| `case_lip_t` / `case_lip_h` / `case_lip_fit` (en `case_common.scad`) | 1,0 / 1,5 / 0,15 | Pestaña de encastre: espesor, alto y juego con el rebaje del frente |
| `window_margin` | 0,5 | |
| `window_chamfer` | 1,5 | |

### Frente de la cámara (`camera_front`): frente + soporte del lente + capuchón (botón y disco) + perilla + aro

Cinco piezas:

- **Frente** (`part="front"`): caja abierta con el mismo contorno y pared que el marco (placa de 2,0, profundidad total 25), con un hueco redondo de Ø26,6 para el lente y dos esquinas en L con gancho que sujetan el extremo de abajo de la XIAO (el del conector de la cámara).
- **Soporte del lente** (`part="mount"`): entra por atrás en el hueco.
  - **Redondel:** Ø26, sobresale 1,0 del frente, con 4 surcos concéntricos en V y el borde biselado (estilo Kodak Charmera). El lente queda hundido 1,34 adentro del agujero central.
  - **Reborde:** detrás del frente, un reborde cónico a 45° (2 de alto) apoya en el borde del hueco y lo centra.
  - **Bolsillo:** en la cara de atrás, un bolsillo de tres paredes ubica el módulo de la cámara, cuyo cuerpo cuadrado apoya contra el soporte. Está abierto abajo, por donde sale el flex. Solo el barril redondo del lente pasa por el agujero.
  - **Clips:** dos paredes con gancho en la cara de atrás, a los costados de la placa, del lado de la cámara (10 de largo). El frente no tiene lugar ahí por el reborde del soporte.
  - **Traba:** una aleta arriba del reborde entra entre dos postes en la cara de atrás del frente (0,2 de juego por lado), así el soporte entra en una sola posición y el bolsillo queda alineado con la XIAO. No se ve desde afuera.
  - **Fijación:** se pega o lo sostiene la caja cerrada.
  - **Color:** se puede imprimir en otro color (negro, como la foto de referencia).
- **Capuchón del disparador** (`part="cap"` y `part="disc"`), **perilla del encoder** (`part="knob"`) y **aro del lente** (`part="trim"`): ver más abajo.
- La XIAO va paralela al frente, con el lado de la cámara hacia adelante y **parada** (lado largo vertical, extremo del USB-C arriba). El módulo de la cámara está apoyado sobre el USB-C, así que el lente queda a 3,53 del borde de ese extremo, no en el centro de la placa. No hay nada en las esquinas del extremo del USB-C: ahí están los botones BOOT y RESET y el módulo sobresale del borde; ese extremo lo ubica el bolsillo del soporte.
- **Sujeción de la XIAO:** se empuja desde atrás y queda enganchada por cuatro ganchos que pasan 0,6 sobre la cara trasera de la placa principal: dos en los brazos laterales de las esquinas del frente y dos en los clips del soporte. Queda apretada entre el módulo de la cámara, que apoya en el soporte, y los ganchos (0,2 de juego). Las esquinas no tienen gancho en el borde de abajo porque ahí la placa de expansión sobresale 0,8 de la principal.
- **Impresión:** todas las piezas se imprimen sin soportes; el frente y el soporte, boca abajo. El soporte va con el redondel sobre la cama: todas sus caras son planas o a 45° (surcos, bisel del agujero, reborde, la cara de abajo de la aleta) y el bolsillo y los clips quedan arriba. Los ganchos tienen la rampa arriba y abajo un voladizo plano de 0,6.
- **Placa de soldar** (perfboard de 70 × 50 × 1,6, donde se cablea todo): va detrás de la XIAO, paralela al frente, con su cara de adelante a z = 16, sobre **3 postes** (Ø4,5, agujero guía de Ø1,8 para tornillo M2 autorroscante; agujerear la placa a 2,2):
  - Uno abajo de la XIAO, entre sus esquinas en L, y dos arriba, a ±7 del lente, al costado de los postes de la traba. Los agujeros de las esquinas de la placa no se usan.
  - Va de x = 36,5 a 106,5: a 3 de los pines del encoder (izquierda) y lejos del header de la pantalla (derecha).
  - **Profundidad:** la cara trasera de la XIAO está a z = 14,3 (queda 1,7 para los cables de sus pads); la batería acostada llega a z ≈ 12,9; la pantalla está a z = 25 con componentes de hasta 3, así que quedan ~4,4 entre la placa y la pantalla para soldaduras y cables. **No suma espesor:** la profundidad sigue en 25.
  - **Header de la pantalla:** con el fondo extra del marco (2026-12-13) sus 14 pines ya no entran en esta pieza: terminan 9,6 antes de la unión, dentro del marco. Antes entraban 8,38 (hasta z = 16,6) y tocaban la placa. Esos 14 pines se cablean a la placa. La vista `layout` todavía dibuja el header en la posición vieja.
  - Vista previa con todo en su lugar (batería, módulos, XIAO, placa y la zona del header): `openscad -D 'part="layout"' models/camera_front.scad`.
- **Interruptor de encendido** (deslizante de panel, tipo SS-12F15): en la pared izquierda, arriba del TP4056 y debajo del encoder, así el puerto de carga y el interruptor quedan del mismo costado. Va por dentro, con la chapa de las orejas apoyada en la pared, atornillado con dos M2 (agujeros de Ø2,4 en la pared, tuerca adentro), y la palanquita sale por una ranura de 7,6 × 4,6 (la ventanita de la chapa del interruptor, 7 × 4, más 0,3 de juego por lado). Centro a 29,5 del borde de abajo y a 9 de profundidad. Corta la batería (ver el README principal).
- **Tacos de los tornillos de la caja:** con un inserto M3 de calor cada uno (agujero de Ø4,0 y 5 de hondo, desde el borde), con la cara de arriba en el plano de la unión (z = 25), donde apoyan los tubos del marco. Ninguno se apoya en la placa del frente: los cuatro cuelgan de las paredes, con la cara de abajo a 45° (empieza en z = 12,5), así que se imprimen sin soportes y dejan libre el piso para meter las piezas. Los de abajo cuelgan de las dos paredes de su esquina (el de la izquierda, sobre el TP4056); los de arriba, de la pared de su extremo: el de la izquierda encima de las orejas y la tuerca de arriba del interruptor y justo debajo del encoder (1,4 de aire), el de la derecha debajo del soporte del disparador. En la primera impresión los de arriba eran postes en x = 14 y 126, y el de la izquierda no dejaba meter el KY-040. Los dos de abajo están a (6,5; 6,5) de su esquina, para que el avellanado del marco no caiga en el borde redondeado.
- **Rebaje del borde:** la parte exterior de la pared (1,15) baja 1,7 desde el borde para la pestaña del marco; la parte interior (0,85) llega hasta z = 25 y apoya sobre la pared del marco.
- **Soportes de los componentes** (todos salen de la placa del frente, no suman espesor; `rib_t` = 1,2). Valores estimados hasta medir (ver "Componentes"):
  - **Batería:** a la derecha del soporte del lente (x = 86,5 a 120,5), centrada en alto. Cuatro esquinas en L de 8 de alto (casi los 10 de la batería, para que la sostengan como las esquinas de la XIAO); en los extremos, unos tacos de 1,17 contra las paredes la ubican. Se fija con cinta doble faz de espuma: nunca apretar una LiPo. Encima quedan ~3 hasta la placa de soldar.
  - **TP4056:** abajo a la izquierda, subido ~3 de la pared de abajo para que su esquina no toque la esquina redondeada por dentro. Bolsillo que aguanta el empuje y el tirón del cable: el USB-C apoya (a 0,2) contra la pared izquierda, con una abertura de 10 × 5,5 de puntas redondas para la ficha; detrás, una pared de tope; la placa va sobre dos rieles de 1,0 (por las patitas de la carcasa del USB-C que salen por abajo) y la sujetan dos ganchos a mitad de sus lados largos, en dos costillas que flexionan. La abertura cubre las dos formas posibles del conector: hundido en la placa (lo que sugiere el alto total de 3 que midió el usuario; centro ~1,5 sobre la cara de abajo) o montado encima (centro 1,6 sobre la cara de arriba), así que entra la ficha en cualquiera de los dos casos.
  - **DS3231:** con el lado largo (34 con los pines) vertical, apoyado en la pared de abajo, entre el bolsillo del TP4056 y el soporte del lente (x = 32 a 54, y = 2,3 a 36,3). Es la única columna tan ancha como la placa a la que no llega el disco de atrás del soporte del lente: en la primera impresión estaba contra la pared de arriba (x = 36,8 a 58,8) y su esquina chocaba con el soporte. Costillas de 7,5 de alto (pasan su placa y llegan casi a su tope, 8): la izquierda es la pared de tope del TP4056 que sigue hacia arriba, otra arriba y otra a la derecha (solo debajo del soporte del lente). Apoya sobre su portapilas y se fija con cinta de espuma.
  - Los `assert` verifican que ninguna costilla toque el soporte del lente, el interruptor, las esquinas de la XIAO, los postes de la traba ni los de la placa de soldar, y que los postes de los tornillos estén libres.
- **Encoder (KY-040):** el mismo módulo del proyecto `flight-radar`. Cuelga de la tapa de arriba, a la izquierda, sostenido solo por la tuerca M7 (como allá): el casquillo pasa por un agujero de Ø7,6 en la tapa (eje a x = 16,5, z = 14,5) y la tuerca va arriba, tapada por la pollera de la perilla. **Para que la perilla sobresalga lo mínimo**, el cuerpo del encoder apoya en un taco de 16 × 16 × 2,5 que engrosa la tapa alrededor del casquillo (sale de la placa del frente, así que se imprime sin voladizos): tapa + taco = 4,5, así que del casquillo de 7 solo quedan 2,5 afuera, lo justo para la tuerca (**sin arandela**). Además hay que **cortar el eje a 6,5 sobre el casquillo** (viene de 12; el plano en D llega a 10 de la punta, así que sigue habiendo D). El PCB queda acostado debajo de la tapa, con el borde de los pines hacia el medio (los cables salen hacia la placa de soldar) y el borde largo de los agujeros hacia el frente. Ocupa x = 4,5 a 33,5 (con los pines), y = 45,9 a 56,4 y z = 3,5 a 22,5. A la izquierda le quedan 2,5 de aire y a la derecha 3 hasta la placa de soldar, por las dos medidas estimadas (eje al borde de los pines, 14; eje al borde largo de los agujeros, 11). En Z le queda solo 1,5 hacia el frente: **medirlo antes de imprimir**. En la primera impresión el usuario lo dejó un poco más abajo, pegado con pistola de silicona.
- **Perilla del encoder** (`part="knob"`): Ø24 moleteada (48 estrías), 10,3 de alto; con los 0,7 de aire sobresale 11 de la tapa. Por dentro, una pollera de Ø13 y 2,3 de alto tapa la tuerca y la punta del casquillo, y queda a 0,7 de la tapa (más que el recorrido del click). Encima, un agujero en D para el eje cortado (Ø6 con 0,4 de juego, plano a 4,5 con 0,2; agarra los 6,5 del eje) y 1,6 de material sobre la punta. Se empuja sobre el eje (si queda floja, cinta o una gota de pegamento).
- **Disparador:** un pulsador de 6 × 6 a 11 del borde derecho (visto desde atrás), a la misma profundidad que el eje del encoder. Va en un soporte que sale de la placa del frente debajo de la tapa: un bolsillo de 6,3 × 6,3 abierto hacia atrás, con piso bajo la base del pulsador (toma la fuerza al apretar) y 4 nervios de apriete en los costados. El pulsador entra desde atrás con el botoncito para arriba y las patitas hacia atrás, sin doblarlas.
- **Detalles de estilo** (todos en el frente):
  - **Panel moleteado:** tallado directo en la cara (sin hundir el panel, para que las puntas de los rombos apoyen en la cama desde la primera capa), de x = 4 a 136 e y = 4 a 41, con las esquinas redondeadas y un círculo liso de R18,5 alrededor del lente. Surcos en V a ±45° (paso 2,2, 0,4 de hondo), así que la placa del frente queda en 1,6 en lo más hondo.
  - **Franja de arriba** (lisa): la ventanita del visor (rebaje redondeado de 15 × 8,5 × 0,4 con una ventana de 11 × 4,6 × 1,0; se le puede pegar un rectángulo negro) y el nombre grabado 0,5 (`name_text`, letra Liberation Sans Bold de 4,2), leído de frente.
  - **Anclajes de correa:** una aleta con agujero de Ø3,2 a cada costado, arriba (y = 50,5), para una argolla. Su cara de abajo es inclinada; igual conviene imprimir el frente con soportes ahí.
  - **Anillo del disparador:** Ø16 × 1,0 sobre la tapa, alrededor del capuchón.
  - Todo lo de la cara está hundido, así que el frente se sigue imprimiendo boca abajo; los anclajes y el anillo son los únicos voladizos.
- **Aro del lente** (`part="trim"`): Ø34 con 72 estrías en el borde (1,6 de alto) y un labio interior de Ø30 × 2,2. Se pega en la cara alrededor del redondel del soporte del lente (su agujero es el del frente, Ø26,6), así que el redondel queda 1,2 hundido adentro, como en un tubo corto. No tapa el campo de la cámara.
- **Capuchón** (`part="cap"` y `part="disc"`): botón redondo de Ø11,5 (con Ø12 no entraba) que sale 3 por un agujero de Ø12,6 en la tapa de arriba, pegado por dentro a un disco de Ø15 × 1 que apoya sobre el botoncito y no deja que se salga. Entre el disco y la tapa hay 0,4 (el recorrido del pulsador es ~0,25). Son dos piezas porque una sola no se puede armar: el reborde no pasa por el agujero y, desde adentro, el soporte del pulsador no deja lugar para meterla (mide 6,4 y debajo de la tapa quedan 2,9). **Armado:** con la caja abierta, poner el pulsador en su bolsillo; deslizar el disco desde atrás entre la punta del pulsador y la tapa (hay 1,4, o 2,9 sobre el soporte); meter el botón desde afuera con una gota de cianoacrilato en sus dos pernitos (Ø2 × 0,9, a 3,8 del centro, lejos del botoncito) y encastrarlos en los agujeros del disco (Ø2,7).
- `lens_pos` se mide **visto desde el frente de la cámara** (el modelo se espeja en X). Por defecto, el lente queda en el centro del frente.
- **Pendiente:**
  - Acceso al USB-C de la XIAO (para flashear).
  - Salida de los cables a la pantalla.
  - Probar el apriete de los nervios del pulsador del disparador.
  - Quedan estimados (se corrigen después de la primera impresión): las dos distancias del eje del KY-040, el alto total del pulsador del disparador y el alto del DS3231 con su portapilas. Después de la primera impresión se corrigieron la batería (34 de ancho), el TP4056 (28 × 18), el DS3231 (34 de largo con los pines, y su lugar) y el juego del pulsador.

Parámetros por defecto:

| Parámetro | Valor | Nota |
|---|---|---|
| `board` (ancho × alto) | 17,78 × 21,755 | Contorno de las dos placas (la de expansión sobresale 0,8 del lado opuesto al USB-C); parada, USB-C arriba |
| `lens_off` (centro del lente desde la esquina de abajo a la izquierda, visto del lado de la cámara) | 8,251 × 18,223 | Modelo 3D de Seeed |
| `barrel` (escalones del barril, de la base a la punta: Ø × alto) | 7,85 × 1,90 / 6,32 × 0,75 / 6,0 × 0,75 / 5,3 × 0,26 | Modelo 3D de Seeed. Agujero para la base: 8,45 |
| `barrel_h` (alto del barril sobre el cuerpo del módulo) | 3,66 | Modelo 3D de Seeed |
| `module_body` | 8,0 × 8,0 | Cuerpo cuadrado del módulo, centrado en el lente |
| `module_pcb` | 12,0 × 8,0 | Placa del módulo debajo del cuerpo (más ancha a los costados; el bolsillo no llega hasta ella) |
| `stack_h` (cara del módulo a la cara trasera de la placa principal) | 10,30 | Modelo 3D de Seeed. Las esquinas en L llegan hasta ahí |
| `depth` (profundidad total) | 25,0 | Atrás tiene que entrar la XIAO y el header de la pantalla (8,38 detrás de su PCB) más los cables |
| `plate_t` | 2,0 | |
| `fit` | 0,3 | Juego general: el redondel en el agujero del frente, los extremos de la placa |
| `side_fit` | 0,6 | Juego a cada costado largo de la placa (esquinas L y clips del soporte). Con 0,3 entraba muy justo |
| `module_fit` | 0,2 | Juego alrededor del cuerpo del módulo en su bolsillo |
| `lens_fit` | 0,15 | Juego alrededor del anillo base del barril (centra el lente) |
| `lens_pos` | centro del frente | Visto desde el frente |
| `corner_t` / `corner_arm` / `corner_side` | 1,6 / 4,0 / 5,0 | Esquinas en L del extremo de abajo: grosor, brazo sobre el borde de abajo, brazo lateral (lleva el gancho; más largo choca con el reborde del soporte) |
| `clip_barb` / `clip_ramp` / `clip_zfit` | 0,6 / 0,9 / 0,2 | Ganchos: cuánto pasan sobre la placa, alto de la rampa, juego con la cara trasera |
| `clip_t` / `clip_v` / `barb_from` | 1,2 / −10…0 / 1,5 | Clips del soporte: grosor y tramo a lo largo del borde (desde el centro del lente); dónde empieza el gancho en las esquinas |
| `ring_d` / `ring_proud` (redondel: diámetro / cuánto sobresale) | 26,0 / 1,0 | El hueco del frente es `ring_d` + 0,6 |
| `ring_chamfer` | 0,6 | Bisel del borde del redondel |
| `collar` | 2,0 | Reborde cónico a 45° detrás del frente |
| `grooves` / `groove_d` | 4 / 0,4 | Surcos concéntricos en V |
| `bore_d` / `bore_chamfer` | 6,7 / 1,0 | Agujero del frente del redondel (deja pasar el barril sobre su base) y su bisel |
| `pocket_t` / `pocket_h` | 1,2 / 1,2 | Paredes del bolsillo del módulo: abrazan solo el cuerpo de 8 × 8 y son bajas para no chocar con la placa del módulo de 12 de ancho ni con el zócalo de la microSD. En la 1ª impresión medían 2,5 y pegaban en el zócalo, así que la placa no asentaba |
| `sd_drop` | 2,27 | Cuánto más atrás que la cara del módulo queda la parte de arriba del zócalo de la microSD (sale del STEP). Las paredes laterales del bolsillo pasan sobre él |
| `key_w` / `key_len` | 3,0 / 4,5 | Aleta de la traba: ancho y largo desde el borde del hueco |
| `key_post` / `key_post_h` | 2,0 × 2,5 / 4,5 | Postes de la traba en el frente |
| `key_fit` | 0,2 | Juego entre la aleta y cada poste |
| `pcb_board` / `pcb_board_t` / `pcb_x0` | 70,0 × 50,0 / 1,6 / 36,5 | Placa perforada, el lado de 70 a lo largo de la caja; su borde izquierdo (a 3 de los pines del encoder) |
| `pcb_z` | 16,0 | Cara de adelante de la placa: 1,7 detrás de la XIAO y 3 sobre la batería |
| `post_d` / `post_edge` / `post_top_dx` | 4,5 / 1,0 / 7,0 | Postes: diámetro; distancia del borde de la placa; separación de los de arriba al centro del lente (con 6 quedaban a 0,05 de los postes de la traba) |
| `screw_d` / `screw_len` | 1,8 / 8,0 | Agujero guía para M2 autorroscante |
| `sw_body` / `sw_depth` | 11,0 × 6,8 / 8,0 | Interruptor: cuerpo (largo en el sentido del recorrido × ancho); hacia adentro de la pared, cuerpo 5 + terminales 3. El 11 y el 5 los midió el usuario; el ancho sale de la foto |
| `sw_ear_pitch` / `sw_ear_len` / `sw_hole_d` | 15,0 / 20,0 / 2,4 | Orejas: distancia entre agujeros (medida por el usuario, ~15), largo total (de la foto); agujero en la pared para M2 |
| `sw_window` / `sw_slot_fit` | 7,0 × 4,0 / 0,3 | Ventanita de la chapa del interruptor por donde se mueve la palanquita (medida por el usuario: largo en el sentido del recorrido × alto); la ranura de la caja es eso más el juego |
| `sw_y` / `sw_z` | 29,5 / 9,0 | Centro del interruptor: a lo largo de la pared, desde el borde de abajo; profundidad desde el frente |
| `hdr_keepout` / `tft_back_parts` | 5,0 / 3,0 | Margen mínimo con la tira de pines de la pantalla; altura de los componentes de atrás de la pantalla |
| `insert_hole_d` / `insert_len` | 4,0 / 4,0 | Inserto M3 de calor de los tacos de la caja (4,6–5,0 de diámetro exterior: agujero ~0,5 menor). Agujero de `insert_len` + 1 |
| `case_boss_d` / `case_boss_z0` | 8,0 / 12,5 | Tacos de la caja: diámetro; altura donde su cara de abajo a 45° llega a las paredes (encima del TP4056 y del interruptor) |
| `rib_t` | 1,2 | Espesor de las costillas de los soportes |
| `bat_size` / `bat_fit` / `bat_x0` / `bat_rib_h` / `bat_rib_len` | 34 × 54 × 10 / 0,3 / 86,5 / 8,0 / 10,0 | Batería (medida por el usuario), su borde izquierdo (justo pasando el reborde del soporte del lente) y sus esquinas en L |
| `tp_size` / `tp_h` / `tp_pcb_t` / `tp_rail_h` / `tp_fit` | 28 × 18 / 3,0 / 1,6 / 1,0 / 0,3 | TP4056: largo con el USB-C × ancho y alto total (medidos por el usuario); espesor de la placa (estimado); rieles |
| `tp_port_w` / `tp_port_play` | 10,0 / 0,6 | Abertura en la pared: ancho (la carcasa metálica de la ficha, 8,4, más juego) y juego arriba y abajo; el alto (z = 2,6 a 8,1) cubre el conector hundido y el montado encima |
| `tp_barb_len` / `tp_stop_t` | 6,0 / 1,2 | Ganchos del TP4056; pared de tope (también es la costilla izquierda del DS3231) |
| `ky_pcb` / `ky_t` / `ky_body_h` / `ky_under` | 26 × 19 / 2,0 / 6,0 / 2,5 | KY-040: PCB (a lo largo × a lo ancho de la caja), espesor, cuerpo del encoder, soldaduras |
| `ky_axis_hdr` / `ky_axis_hole` | 14,0 / 11,0 | Eje al borde de los pines / al borde largo de los agujeros (**estimados**, como en `flight-radar`) |
| `ky_pin_out` / `ky_clear` / `enc_z` | 3,0 / 2,5 / 14,5 | Pines y cables pasado el borde; aire a la izquierda del módulo; profundidad del eje |
| `ec_bush_d` / `ec_bush_l` / `ec_shaft` | 7,6 / 7,0 / Ø6, plano 4,5, 12 | Agujero del casquillo M7; largo del casquillo; eje en D y su largo sobre el casquillo |
| `ky_pad` / `ec_nut_t` / `ec_shaft_cut` | 2,5 / 2,0 / 6,5 | Taco que engrosa la tapa bajo el encoder; tuerca M7 (sin arandela); largo del eje después de cortarlo |
| `knob_d` / `knob_skin` / `knob_skirt_gap` / `knob_skirt_id` | 24 / 1,6 / 0,7 / 13 | Perilla: diámetro, material sobre el eje, aire con la tapa, pollera por dentro |
| `knob_bore_fit` / `knob_flat_fit` / `knob_grooves` | 0,4 / 0,2 / 48 | Juego del agujero y del plano de la D; estrías |
| `sh_body` / `sh_body_h` / `sh_total_h` | 6,0 / 3,5 / 5,0 | Pulsador del disparador: lado del cuerpo, alto sin y con el botoncito (estimados) |
| `sh_from_right` / `sh_z` | 11,0 / 14,5 | Centro del pulsador: desde el borde derecho visto desde atrás; profundidad (la del encoder) |
| `sh_fit` / `sh_rib` / `sh_wall` / `sh_floor` | 0,25 / 0,3 / 1,2 / 1,2 | Juego del cuerpo en el bolsillo (con 0,15 entraba justo); nervios de apriete; paredes y piso del soporte |
| `cap_hole_d` / `cap_d` / `cap_flange` / `cap_proud` / `cap_gap` | 12,6 / 11,5 / 15 × 1 / 3,0 / 0,4 | Capuchón: agujero en la tapa, botón (con Ø12 no entraba), disco, cuánto sobresale de la tapa, juego con la tapa |
| `cap_pin` / `cap_pin_r` / `cap_pin_fit` | 2 × 0,9 / 3,8 / 0,7 | Pernitos del botón que se pegan en el disco: diámetro × largo, distancia al centro, juego de los agujeros del disco (para el pegamento; con 0,4 un pernito no entraba) |
| `name_text` / `name_size` / `name_depth` | "ESP-CAM" / 4,2 / 0,5 | Nombre grabado en la franja de arriba |
| `panel_margin` / `lens_clear` | 4 / 18,5 | Panel moleteado: margen y radio de sus esquinas, círculo liso alrededor del lente (alto y moleteado en `case_common.scad`) |
| `finder_pos` / `finder_size` / `finder_win` | (−30; 50,5) / 15 × 8,5 × 0,4 / 11 × 4,6 × 1,0 | Visor: centro (X desde el lente), rebaje y ventana |
| `lug_y` / `lug` / `lug_hole` | 50,5 / 5 × 3,5 × 8 / 3,2 | Anclajes de correa: altura, tamaño (hacia afuera × espesor × alto), agujero |
| `sh_collar` | Ø16 × 1,0 | Anillo del disparador |
| `trim_d` / `trim_h` / `trim_lip_d` / `trim_notches` | 34 / 1,6 y 2,2 / 30 / 72 | Aro del lente |
| `ds_size` / `ds_fit` / `ds_rib_top` | 22 × 34 × 8 / 0,3 / 7,5 | DS3231: ancho × largo con los pines × alto (estimado con el portapilas); alto de sus costillas sobre la placa. Su borde izquierdo sale de la pared de tope del TP4056 |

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

Fuente: modelo 3D oficial de Seeed, [`seeed-studio-xiao-esp32s3-sense-3d_model.zip`](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/seeed-studio-xiao-esp32s3-sense-3d_model.zip) (STEP del 2023-05-27, con el módulo OV2640, el mismo de esta cámara), enlazado desde la [wiki](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/). Las medidas se sacaron del STEP con [`tools/step_bbox.py`](tools/step_bbox.py) (cajas envolventes por componente y círculos del lente, siguiendo las transformaciones del ensamble):

```bash
python3 models/tools/step_bbox.py "Seeed Studio XIAO-ESP32-S3-Sense.step"
```

```bash
python3 models/tools/step_bbox.py "Seeed Studio XIAO-ESP32-S3-Sense.step" "Camer"
```

(el componente se llama así, "Camer Module", en el STEP). Ejes del STEP: Y es el apilado (hacia la cámara), X el lado largo (USB-C en +X), Z el ancho.

| Qué | Medida | En el STEP |
|---|---|---|
| Placa principal | 20,955 × 17,78, espesor ~1 | X −8,673…12,282; Z −15,001…2,779; Y 0…1 |
| Placa de expansión | 15,18 × 17,78, espesor 1,25; sobresale 0,8 del extremo opuesto al USB-C | X −9,473…5,703; Y 3,93…5,18 |
| USB-C | Sobre la placa principal, en el extremo +X, sobresale ~1,5 del borde; a lo ancho de 4,4 a 13,4 | Y hasta 4,21 |
| Botones BOOT y RESET | En las dos esquinas del extremo del USB-C, 2,6 × 1,6, alto 0,73 sobre la placa | X 9,4…12,0 |
| Conector U.FL (antena) | Extremo opuesto al USB-C, del lado Z− | X −8,45…−5,45; Z −12,4…−9,3 |
| Cuerpo del módulo de cámara | 8,0 × 8,0, alto 2,10; sobresale 0,47 del borde del USB-C | X 4,75…12,75; Z −10,75…−2,75; Y 7,95…10,05 |
| Placa del módulo (debajo del cuerpo) | 12 de ancho (Z) × 8 | Z −12,75…−0,75 |
| Zócalo microSD (en la placa de expansión) | 5,55 × 11,43, arriba en Y 7,78 (2,27 detrás de la cara del módulo) | X 0,108…5,658 (justo debajo del módulo, del lado opuesto al USB-C); Z −12,10…−0,67 |
| Flex del módulo | 6 de ancho, sale del lado del cuerpo opuesto al USB-C | Z −9,75…−3,75 |
| Lente: centro | A 3,53 del borde del USB-C; 0,64 corrido del centro hacia Z− (lado del U.FL) | X 8,75; Z −6,75 |
| Lente: barril (de la base a la punta) | Ø7,85 (1,90 de alto) → Ø6,32 (0,75) → Ø6,0 (0,75) → Ø5,3 (0,26); alto total 3,66 sobre el cuerpo; frente Ø4,0, apertura Ø1,5 | Y 10,05…13,71 |
| Alto total | De la cara trasera de la placa principal (Y −0,25 con lo de abajo) a la punta del lente: ~14 (Seeed publica 15) | |

Ojo: según la wiki, las placas nuevas traen OV5640 u OV3660 con otro módulo; si cambia la cámara, revisar estas medidas. Pendiente: verificar con calibre en la placa real.

### Encoder (KY-040 con un EC11)

El usuario usa el **módulo KY-040**: el EC11 soldado en una plaquita con los pines (CLK, DT, SW, +, GND) en un borde corto. Es el mismo módulo del proyecto `flight-radar` del usuario; las medidas salen de allá (`models/a_atril/README.md` de ese repo): plano de contorno del fabricante (Plaintron Systems KY-040) y ficha de [Alps Alpine EC11B15242AE](https://www.alps.com/prod/info/E/HTML/Encoder/Incremental/EC11/EC11B15242AE.html) para el casquillo, el eje y la tuerca.

| Qué | Medida | Fuente |
|---|---|---|
| PCB | 26 × 19, espesor 2,0 (plano 1,6; calibre ~2) | Plano |
| Cuerpo del encoder | 13,6 × 13,6, **6 de alto** sobre el PCB; soldaduras ~2,5 debajo | Plano |
| Casquillo | M7 × 0,75, 7 de largo; agujero de montaje Ø7,6 | Ficha Alps |
| Eje | Ø6 con plano en D de 4,5, **12 sobre el casquillo** | Plano |
| Tuerca / arandela | M7, 9 × 2 (10,4 entre puntas) / ~Ø12 × 1 (supuesta) | Ficha Alps |
| **Eje al borde de los pines** | **14,0** | **ESTIMADA** (no está en el plano) |
| **Eje al borde largo sin agujeros** | **8,0** (→ 11,0 al borde con agujeros) | **ESTIMADA** |

**Medir con calibre:** las dos distancias estimadas, el espesor del PCB, la tuerca y la arandela.

### Botón de disparo

Pulsador táctil de 6 × 6 con dos patitas que salen por un costado (fotos del usuario), altura 4,3–13 según el modelo. El diseño usa cuerpo de 6,0 × 3,5 y 5,0 con el botoncito (estimados: **medirlo**: lado y alto del cuerpo, alto total, diámetro del botoncito). Su capuchón es `shutter_cap.stl` + `shutter_disc.stl`; otra opción imprimible (tapa de 18 para pulsador de 6): [MakerWorld #628744](https://makerworld.com/tr/models/628744-18mm-button-assembly-for-6mm-push-buttons).

### Otros

| Qué | Medida |
|---|---|
| microSD | 15 × 11 × 1 (en la ranura de la XIAO Sense) |
| RTC DS3231 (módulo HW-084 / ZS-042) | 22 de ancho y 34 de largo con los pines, medido por el usuario después de la primera impresión (antes se había usado 38). Espesor: el usuario midió 5 sin contar el portapilas CR2032 de atrás; con él se estima ~8. Los pines quedan puestos (desoldarlos es muy difícil): los 34 los incluyen. Trae un circuito de carga pensado para una LIR2032 recargable: con una CR2032 común hay que desactivarlo (cortar la resistencia o el diodo de carga) |
| Batería LiPo 103450 (2500 mAh) | 54 × 34 × 10. Primero se usaron 29 de ancho y no entró; el usuario midió 34 (lo nominal de la celda 103450: 50 × 34 × 10, máx. 10,8–10,9; los 54 incluyen la plaquita de protección) |
| Cargador TP4056 USB-C con protección | Medido por el usuario después de la primera impresión: 28 (con el USB-C que sobresale) × 18 × 3 de alto total (con 30 × 17 no entraba de ancho y sobraba de largo). Las fichas dan 28–29 × 17 × 4,3 con el conector; un alto de 3 sugiere un USB-C hundido en la placa. El diseño usa 28 × 18, placa de 1,6 (estimada), y una abertura que sirve para el conector hundido o montado encima |
| Placa perforada | 70 × 50 × 1,6, con 4 agujeros en las esquinas (no se usan) |
| Interruptor deslizante de panel (tipo SS-12F15, 1P2T) | Cuerpo 11 × 5 sin los terminales (medido por el usuario). Orejas con agujeros a ~15 entre centros; ventanita de la chapa 7 × 4 (medidos por el usuario). No se encontró plano oficial |
| Insertos M3 de calor | Típicos: diámetro exterior 4,6–5,0, largo 4 / 5,7; agujero 4,0–4,2 |
