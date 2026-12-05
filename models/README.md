# Modelos 3D

Registro de las piezas imprimibles del fork y de las medidas de los componentes con las que se diseñaron. Medidas en mm.

Los modelos de la carcasa original (pantalla de 2", ST7789) se quitaron el 2026-11-28; siguen en el repo de origen ([barkinsarikartal/ESP32-Camera](https://github.com/barkinsarikartal/ESP32-Camera)).

## Modelos

| Archivo | Qué es | Estado |
|---|---|---|
| [`tft35_bezel.scad`](tft35_bezel.scad) | Marco frontal de la pantalla de 3,5", paramétrico (OpenSCAD). Es la fuente: se edita este. | Sin imprimir |
| [`tft35_bezel.stl`](tft35_bezel.stl) | El mismo marco exportado con los parámetros por defecto. 102,6 × 60,9 × 9,4 (con la pestaña de encastre). | Sin imprimir |
| [`camera_front.scad`](camera_front.scad) | Frente de la cámara y soporte del lente (dos piezas). Paramétrico; medidas de la XIAO del modelo 3D de Seeed. | En prueba de impresión (versión anterior); sin verificar con calibre |
| [`camera_front.stl`](camera_front.stl) | El frente exportado con los parámetros por defecto. 102,6 × 66,3 (con el lomo del disparador) × 25. Incluye los 3 postes de la placa de soldar, la ranura del interruptor, los 4 tacos de los tornillos de la caja, los soportes de la batería, el TP4056 y el DS3231 y el lomo del disparador. | Sin imprimir |
| [`shutter_cap.stl`](shutter_cap.stl) | Capuchón del disparador: entra en el lomo y apoya sobre el pulsador (sale de `camera_front.scad` con `part="cap"`). 6 × 6 × 3,9. Se imprime con la placa cuadrada sobre la cama; puede ir en otro color. | Sin imprimir |
| [`camera_mount.stl`](camera_mount.stl) | Soporte del lente: redondel bajo + bolsillo de la cámara, entra por atrás en el hueco del frente (sale de `camera_front.scad` con `part="mount"`). Ø30,6 × 7,5. | 1ª impresión: bolsillo muy ancho y muy alto (pegaba en el zócalo de la SD), juego del lente de más y placa muy justa a los costados. Ajustado, falta reimprimir |
| [`case_common.scad`](case_common.scad) | Contorno y pared compartidos (102,6 × 60,9, pared 2,0), posición de los tornillos de la caja y pestaña de encastre. Lo incluyen las dos piezas para que siempre coincidan. No genera STL. | — |

El marco va atrás y el frente adelante. **Unión:** 4 tornillos M3 avellanados (ISO 10642 / DIN 7991) **× 12** entran por la cara del marco, pasan por sus postes y por los agujeros del PCB de la pantalla y se enroscan en insertos M3 de calor puestos en 4 tacos del frente. Los mismos 4 tornillos sujetan el marco, la pantalla y el frente (la pantalla queda apretada entre los postes del marco y los tacos). Además, la pared del marco sigue 1,5 más allá de la cara trasera del PCB como una pestaña exterior (1,0 de espesor) que entra en un rebaje del borde del frente: las piezas se centran solas y la unión no se abre de costado. El rebaje es 0,2 más hondo que la pestaña, así que las piezas apoyan en el plano de la unión (la cara trasera del PCB), no en la pestaña; por fuera queda una línea de 0,2.

Regenerar los STL después de cambiar un `.scad` (OpenSCAD en macOS: `brew install --cask openscad@snapshot`; la cask estable está deshabilitada en Homebrew). Si cambiás `case_common.scad`, regenerá los dos:

```bash
openscad -o models/tft35_bezel.stl models/tft35_bezel.scad
```

```bash
openscad -o models/camera_front.stl models/camera_front.scad
```

```bash
openscad -D 'part="mount"' -o models/camera_mount.stl models/camera_front.scad
```

```bash
openscad -D 'part="cap"' -o models/shutter_cap.stl models/camera_front.scad
```

Con `-D 'part="assembly"'` se ve el frente con el soporte y el capuchón puestos (solo para mirar, no para imprimir).

### Marco frontal de la pantalla (`tft35_bezel`)

- Enmarca el vidrio por delante; el PCB del módulo queda detrás, dentro de una pared perimetral que termina al ras de su cara trasera.
- Ventana = área activa + 0,5 por lado, con chaflán de 45° de 1,5 en la cara frontal para que el dedo llegue a los píxeles del borde. No está centrada en el marco porque el área activa no está centrada en el PCB (el margen ancho queda del lado de los pines).
- 4 postes, uno por agujero del PCB, que apoyan sobre la cara frontal del PCB. Alto = vidrio (4,2) + 0,1, para que el PCB nunca apriete el vidrio. Están recortados donde tocarían el vidrio.
- Los postes tienen un agujero pasante de Ø3,4 con avellanado a 90° (Ø6,4) en la cara del marco, para los tornillos de la caja (ver arriba). La cabeza queda 0,2 hundida y a 0,2 del vidrio. Con la caja abierta, la pantalla no queda sujeta al marco.
- Pestaña de encastre: la pared exterior sigue 1,5 detrás del PCB, con 1,0 de espesor.
- Se imprime boca abajo (el frente sobre la cama), sin soportes.

Parámetros por defecto:

| Parámetro | Valor | Nota |
|---|---|---|
| `plate_t` (placa frontal) | 2,0 | |
| `wall_t` (pared) | 2,0 | |
| `fit` (juego alrededor del PCB y del vidrio) | 0,3 | |
| `boss_gap` (alto del poste por encima del vidrio) | 0,1 | |
| `boss_d` (diámetro del poste) | 7,5 | |
| `case_screw_d` / `case_csk_d` (en `case_common.scad`) | 3,4 / 6,4 | Agujero pasante y avellanado para M3 avellanado (cabeza de 6,0) |
| `case_lip_t` / `case_lip_h` / `case_lip_fit` (en `case_common.scad`) | 1,0 / 1,5 / 0,15 | Pestaña de encastre: espesor, alto y juego con el rebaje del frente |
| `window_margin` | 0,5 | |
| `window_chamfer` | 1,5 | |

### Frente de la cámara (`camera_front`): frente + soporte del lente + capuchón del disparador

Tres piezas:

- **Frente** (`part="front"`): caja abierta con el mismo contorno y pared que el marco (placa de 2,0, profundidad total 25), con un hueco redondo de Ø26,6 para el lente y dos esquinas en L con gancho que sujetan el extremo de abajo de la XIAO (el del conector de la cámara).
- **Soporte del lente** (`part="mount"`): entra por atrás en el hueco.
  - **Redondel:** Ø26, sobresale 1,0 del frente, con 4 surcos concéntricos en V y el borde biselado (estilo Kodak Charmera). El lente queda hundido 1,34 adentro del agujero central.
  - **Reborde:** detrás del frente, un reborde cónico a 45° (2 de alto) apoya en el borde del hueco y lo centra.
  - **Bolsillo:** en la cara de atrás, un bolsillo de tres paredes ubica el módulo de la cámara, cuyo cuerpo cuadrado apoya contra el soporte. Está abierto abajo, por donde sale el flex. Solo el barril redondo del lente pasa por el agujero.
  - **Clips:** dos paredes con gancho en la cara de atrás, a los costados de la placa, del lado de la cámara (10 de largo). El frente no tiene lugar ahí por el reborde del soporte.
  - **Traba:** una aleta arriba del reborde entra entre dos postes en la cara de atrás del frente (0,2 de juego por lado), así el soporte entra en una sola posición y el bolsillo queda alineado con la XIAO. No se ve desde afuera.
  - **Fijación:** se pega o lo sostiene la caja cerrada.
  - **Color:** se puede imprimir en otro color (negro, como la foto de referencia).
- La XIAO va paralela al frente, con el lado de la cámara hacia adelante y **parada** (lado largo vertical, extremo del USB-C arriba). El módulo de la cámara está apoyado sobre el USB-C, así que el lente queda a 3,53 del borde de ese extremo, no en el centro de la placa. No hay nada en las esquinas del extremo del USB-C: ahí están los botones BOOT y RESET y el módulo sobresale del borde; ese extremo lo ubica el bolsillo del soporte.
- **Sujeción de la XIAO:** se empuja desde atrás y queda enganchada por cuatro ganchos que pasan 0,6 sobre la cara trasera de la placa principal: dos en los brazos laterales de las esquinas del frente y dos en los clips del soporte. Queda apretada entre el módulo de la cámara, que apoya en el soporte, y los ganchos (0,2 de juego). Las esquinas no tienen gancho en el borde de abajo porque ahí la placa de expansión sobresale 0,8 de la principal.
- **Impresión:** las dos piezas se imprimen boca abajo y sin soportes. El soporte va con el redondel sobre la cama: todas sus caras son planas o a 45° (surcos, bisel del agujero, reborde, la cara de abajo de la aleta) y el bolsillo y los clips quedan arriba. Los ganchos tienen la rampa arriba y abajo un voladizo plano de 0,6.
- **Placa de soldar** (perfboard de 70 × 50 × 1,6, donde se cablea todo): va detrás de la XIAO, paralela al frente, con su cara de adelante a z = 16, sobre **3 postes** (Ø4,5, agujero guía de Ø1,8 para tornillo M2 autorroscante; agujerear la placa a 2,2):
  - Uno abajo de la XIAO, entre sus esquinas en L, y dos arriba, a ±7 del lente, al costado de los postes de la traba. Es la columna del medio, lo único que dejan libre la batería (a la derecha), el DS3231 y el TP4056 (a la izquierda). Los agujeros de las esquinas de la placa caerían sobre ellos.
  - **Profundidad:** la cara trasera de la XIAO está a z = 14,3 (queda 1,7 para los cables de sus pads); la batería acostada llega a z ≈ 12,9; la pantalla está a z = 25 con componentes de hasta 3, así que quedan ~4,4 entre la placa y la pantalla para soldaduras y cables. **No suma espesor:** la profundidad sigue en 25.
  - **Header de la pantalla:** sus 14 pines entran 8,38 en esta pieza (hasta z = 16,6, justo donde va la placa). Está centrado en un extremo corto; la placa de 70 termina a 16,3 de cada pared corta, así que no lo toca, quede la pantalla para el lado que quede. Esos 14 pines se cablean a la placa.
  - Vista previa con todo en su lugar (batería, módulos, XIAO, placa y la zona del header): `openscad -D 'part="layout"' models/camera_front.scad`.
- **Interruptor de encendido** (deslizante de panel, tipo SS-12F15): en la pared corta del lado del cargador (X = 0 del modelo), entre el TP4056 y el DS3231, así el puerto de carga y el interruptor quedan del mismo costado. Va por dentro, con la chapa de las orejas apoyada en la pared, atornillado con dos M2 (agujeros de Ø2,4 en la pared, tuerca adentro), y la palanquita sale por una ranura de 7,6 × 4,6 (la ventanita de la chapa del interruptor, 7 × 4, más 0,3 de juego por lado). Centro a 29,5 del borde de abajo y a 9 de profundidad: por debajo del nivel de la placa de soldar y lejos del header de la pantalla, así que no suma espesor. Corta la batería (ver el README principal).
- **Tacos de los tornillos de la caja:** 4, en las esquinas, en la misma posición que los agujeros del PCB de la pantalla (que son simétricos, así que el espejado en X no los mueve). Cada uno es un cilindro de Ø8 con un inserto M3 de calor (agujero de Ø4,0 y 5 de hondo, desde el borde), con la cara de arriba en el plano de la unión (z = 25), donde apoya la cara trasera del PCB de la pantalla. Cuelgan de las dos paredes de la esquina: la cara de abajo sube a 45° desde las paredes (empieza en z = 13,5, encima de la batería), así que se imprimen sin soportes. El tornillo M3×12 entra 4,3 en el frente. Verificar que la cara trasera del PCB de la pantalla no tenga componentes en las esquinas (dentro de ~7 del borde corto y ~7,5 del largo): ahí apoyan los tacos.
- **Rebaje del borde:** la parte exterior de la pared (1,15) baja 1,7 desde el borde para la pestaña del marco; la parte interior (0,85) llega hasta z = 25 y apoya sobre la pared del marco.
- **Soportes de los componentes** (todos salen de la placa del frente, no suman espesor; `rib_t` = 1,2). Valores estimados hasta medir (ver "Componentes"):
  - **Batería:** contra la pared del lado opuesto al interruptor, centrada a lo largo. Dos esquinas en L de 3 de alto en sus esquinas de adentro (el lado de la cámara); en los extremos, la pared y unos tacos de 1,17 la ubican. Se fija con cinta doble faz de espuma: nunca apretar una LiPo. Encima quedan ~3 hasta la placa de soldar (un taco de espuma ahí la traba en profundidad). Con el ancho de diseño (34) roza el reborde del soporte del lente (0,3, a 2 del plano); el render avisa con un `WARNING`. Con los 29 que midió el usuario no pasa: falta medirla.
  - **TP4056:** bolsillo que aguanta el empuje y el tirón del cable: el USB-C apoya (a 0,2) contra la pared del interruptor, con una abertura de 10 × 4,6 de puntas redondas para la ficha; detrás, una pared de tope; la placa va sobre dos rieles de 1,0 (por las patitas de la carcasa del USB-C que salen por abajo) y la sujetan dos ganchos a mitad de sus lados largos: uno en la pared de la caja y otro en una costilla que flexiona. Se mete inclinado, primero bajo el gancho de la pared. La altura de la abertura sale de `tp_pcb_t` y `tp_port_z`: medirlos.
  - **DS3231:** en la esquina de arriba, contra la pared de arriba y a 4,5 de la pared del interruptor (las tuercas de sus tornillos llegan a 4,1). Costillas de 6 de alto a la izquierda (solo por encima de la tuerca de arriba), abajo (desde pasado el cuerpo del interruptor hasta antes del soporte del lente) y a la derecha (solo por encima del soporte del lente). Apoya sobre su portapilas y se fija con cinta de espuma.
  - Los `assert` verifican que ninguna costilla toque el soporte del lente, el interruptor, las esquinas de la XIAO ni los postes de la traba.
- **Disparador (lomo):** un pulsador de 6 × 6 en un lomo sobre la pared de arriba, a 12,6 del borde derecho visto desde atrás (del lado de la pantalla), donde cae el índice derecho. Por dentro no hay lugar: la batería llega hasta la pared de arriba y nada podría sostenerlo, así que va afuera.
  - El lomo mide 13 de ancho, sobresale 5,4 del borde de arriba y va de z = 12 a z = 22,75 (no llega al rebaje del borde). Del lado del lente tiene la cara a 45°, así que el frente se sigue imprimiendo boca abajo y sin soportes.
  - **Bolsillo:** de 6,3 × 6,3, atraviesa la pared desde la cara de adentro hasta el techo del lomo. El pulsador entra desde adentro con el botoncito para arriba, y su base queda al ras de la cara de adentro de la pared. Lo sujetan 4 nervios de apriete (0,25) en las paredes de los costados. Si queda flojo, una gota de pegamento en la base.
  - **Patitas:** se doblan 90° hacia la base (hacia adentro de la caja) y salen por una muesca del lado del lente. Adentro quedan a z ≈ 13,6, encima de la batería, y lejos de la placa de soldar y del taco del tornillo.
  - **Capuchón** (`part="cap"`): una placa cuadrada de 6 × 0,8 que corre en el bolsillo y apoya sobre el botoncito, más un vástago de Ø4,5 que sale 1,5 por el agujero del techo (Ø5,0). La placa no pasa por el agujero, así que el capuchón no se sale. Se pone antes que el pulsador, desde adentro. Entre la placa y el techo hay 0,4 (el recorrido del pulsador es ~0,25).
  - Medidas del pulsador estimadas: medirlo (ver "Componentes").
- `lens_pos` se mide **visto desde el frente de la cámara** (el modelo se espeja en X). Por defecto, el lente queda en el centro del frente.
- **Pendiente:**
  - Acceso al USB-C de la XIAO (para flashear).
  - Salida de los cables a la pantalla.
  - Lugar para el encoder.
  - Medir el pulsador del disparador y probar el apriete de sus nervios.
  - Medir y ajustar los soportes: ancho de la batería, alto del DS3231 con su portapilas, espesor del TP4056 y altura de su USB-C.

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
| `pcb_board` / `pcb_board_t` | 70,0 × 50,0 / 1,6 | Placa perforada, el lado de 70 a lo largo de la caja |
| `pcb_z` | 16,0 | Cara de adelante de la placa: 1,7 detrás de la XIAO y 3 sobre la batería |
| `post_d` / `post_edge` / `post_top_dx` | 4,5 / 1,0 / 7,0 | Postes: diámetro; distancia del borde de la placa; separación de los de arriba al centro del lente (con 6 quedaban a 0,05 de los postes de la traba) |
| `screw_d` / `screw_len` | 1,8 / 8,0 | Agujero guía para M2 autorroscante |
| `sw_body` / `sw_depth` | 11,0 × 6,8 / 8,0 | Interruptor: cuerpo (largo en el sentido del recorrido × ancho); hacia adentro de la pared, cuerpo 5 + terminales 3. El 11 y el 5 los midió el usuario; el ancho sale de la foto |
| `sw_ear_pitch` / `sw_ear_len` / `sw_hole_d` | 15,0 / 20,0 / 2,4 | Orejas: distancia entre agujeros (medida por el usuario, ~15), largo total (de la foto); agujero en la pared para M2 |
| `sw_window` / `sw_slot_fit` | 7,0 × 4,0 / 0,3 | Ventanita de la chapa del interruptor por donde se mueve la palanquita (medida por el usuario: largo en el sentido del recorrido × alto); la ranura de la caja es eso más el juego |
| `sw_y` / `sw_z` | 29,5 / 9,0 | Centro del interruptor: a lo largo de la pared, desde el borde de abajo; profundidad desde el frente |
| `hdr_keepout` / `tft_back_parts` | 5,0 / 3,0 | Margen mínimo con la tira de pines de la pantalla; altura de los componentes de atrás de la pantalla |
| `insert_hole_d` / `insert_len` | 4,0 / 4,0 | Inserto M3 de calor de los tacos de la caja (4,6–5,0 de diámetro exterior: agujero ~0,5 menor). Agujero de `insert_len` + 1 |
| `case_boss_d` / `case_boss_z0` | 8,0 / 13,5 | Tacos de la caja: diámetro; altura donde su cara de abajo a 45° llega a las paredes (encima de la batería) |
| `rib_t` | 1,2 | Espesor de las costillas de los soportes |
| `bat_size` / `bat_fit` / `bat_rib_h` / `bat_rib_len` | 34 × 54 × 10,9 / 0,3 / 3,0 / 10,0 | Batería y sus esquinas en L |
| `tp_size` / `tp_pcb_t` / `tp_rail_h` / `tp_fit` | 30 × 17 / 1,6 / 1,0 / 0,3 | TP4056: largo con el USB-C (medido por el usuario) × ancho; espesor de la placa (estimado); rieles |
| `tp_port_z` / `tp_port` | 1,6 / 10,0 × 4,6 | Centro del USB-C sobre la cara de arriba de la placa (estimado: la mitad de un USB-C de 3,2); abertura en la pared (la carcasa metálica de la ficha, 8,4 × 2,6, más juego) |
| `tp_barb_len` / `tp_stop_t` | 6,0 / 1,6 | Ganchos del TP4056; pared de tope |
| `sh_body` / `sh_body_h` / `sh_total_h` | 6,0 / 3,5 / 5,0 | Pulsador del disparador: lado del cuerpo, alto sin y con el botoncito (estimados) |
| `sh_from_right` / `sh_z` | 12,6 / 18,0 | Centro del pulsador: desde el borde derecho visto desde atrás; profundidad desde el frente (encima de la batería) |
| `sh_fit` / `sh_rib` | 0,15 / 0,25 | Juego del cuerpo en el bolsillo; nervios de apriete |
| `sh_leg_notch` / `sh_wall` / `sh_roof` | 5,5 × 1,2 / 3,35 / 1,2 | Muesca de las patitas; paredes del lomo a los costados del bolsillo; techo |
| `cap_flange` / `cap_stem_d` / `cap_proud` / `cap_gap` | 6,0 × 0,8 / 4,5 / 1,5 / 0,4 | Capuchón: placa, vástago, cuánto sobresale del lomo, juego hasta el techo |
| `ds_size` / `ds_fit` / `ds_x0` / `ds_rib_top` | 38 × 22 × 8 / 0,3 / 4,5 / 6,0 | DS3231 (alto estimado con el portapilas); borde izquierdo; alto de sus costillas sobre la placa |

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

El usuario usa el **módulo KY-040**: el EC11 soldado en una plaquita con los pines (CLK, DT, SW, +, GND) en un costado, que deja el encoder más alto que suelto. Medidas típicas (varían según el fabricante; no verificadas, medir con calibre antes de diseñar su soporte: agujeros de la placa, alto total y largo del eje):

| Qué | Medida |
|---|---|
| Cuerpo | ~12 × 12, alto 6,5–7 sin el eje |
| Rosca | M7 × 0,75, 5–7 de largo |
| Eje | Ø6, en D o partido (moleteado), largo 15 / 20 / 25 |
| Módulo KY-040 | PCB ~32 × 19, con agujero de montaje y una tira de 5 pines en un costado |

Perilla imprimible para eje partido: [MakerWorld #2430821](https://makerworld.com/tr/models/2430821-ec11-encoder-knob-split-shaft).

### Botón de disparo

Pulsador táctil de 6 × 6 con dos patitas que salen por un costado (fotos del usuario), altura 4,3–13 según el modelo. El diseño usa cuerpo de 6,0 × 3,5 y 5,0 con el botoncito (estimados: **medirlo**: lado y alto del cuerpo, alto total, diámetro del botoncito). Su capuchón es `shutter_cap.stl`; otra opción imprimible (tapa de 18 para pulsador de 6): [MakerWorld #628744](https://makerworld.com/tr/models/628744-18mm-button-assembly-for-6mm-push-buttons).

### Otros

| Qué | Medida |
|---|---|
| microSD | 15 × 11 × 1 (en la ranura de la XIAO Sense) |
| RTC DS3231 (módulo HW-084 / ZS-042) | 38 × 22 medido por el usuario (coincide con los vendedores: 37–38 × 22). Espesor: el usuario midió 5 sin contar el portapilas CR2032 de atrás; con él se estima ~8 (**medirlo**). Los pines en ángulo se desueldan y se cablea directo |
| Batería LiPo 103450 (2500 mAh) | Medida por el usuario: 54 × 29 × 10. La celda 103450 es nominalmente 50 × **34** × 10 (máx. 10,8–10,9); los 54 incluyen la plaquita de protección. El ancho de 29 no coincide con el nominal: **volver a medirlo**. El diseño usa 54 × 34 × 10,9 |
| Cargador TP4056 USB-C con protección | Medido por el usuario: 30 (con el USB-C que sobresale) × 17 × 3. Las fichas dan 28–29 × 17 × 4,3 con el conector. El diseño usa 30 de largo, placa de 1,6 y USB-C de 3,2 de alto montado arriba (estimados: medir el espesor de la placa y la altura del centro del USB-C) |
| Placa perforada | 70 × 50 × 1,6, con 4 agujeros en las esquinas (no se usan) |
| Interruptor deslizante de panel (tipo SS-12F15, 1P2T) | Cuerpo 11 × 5 sin los terminales (medido por el usuario). Orejas con agujeros a ~15 entre centros; ventanita de la chapa 7 × 4 (medidos por el usuario). No se encontró plano oficial |
| Insertos M3 de calor | Típicos: diámetro exterior 4,6–5,0, largo 4 / 5,7; agujero 4,0–4,2 |
