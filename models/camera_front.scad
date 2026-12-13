// Camera front for the XIAO ESP32-S3 Sense: the counterpart of the back bezel
// (tft35_bezel.scad). Same outline and wall (case_common.scad), so the two
// parts meet rim to rim: bezel at the back, this part at the front.
//
// The case is wider than the display (case_common.scad): the lens is in the
// middle, the rotary encoder (KY-040) hangs from the top wall at the left end
// (seen from the back) with its knob on top, and the shutter is on top at the
// right end, over the battery's column.
//
// Parts:
//  - front ("front"): the box with a plain round hole for the lens, two L
//    corners that locate the bottom end of the XIAO, and the holders below.
//  - lens mount ("mount"): a low round lens ring (concentric grooves, the lens
//    slightly sunk in the middle) that goes into the hole from behind. A 45
//    degree conical collar behind the ring seats on the edge of the hole and
//    centres it; behind that, a three-sided pocket holds the camera module,
//    whose square body bears on the back of the mount. Only the round lens
//    barrel goes through. Glue it or let the closed case hold it.
//  - shutter cap ("cap") and encoder knob ("knob").
//
// The XIAO stack lies parallel to the front, camera side forward, with its
// long side vertical and the USB-C end up: the camera module rests on top of
// the USB-C connector, so the lens is near that end of the board, not at its
// centre. There is nothing at the USB-C end corners: the BOOT and RESET
// buttons are there, and the module overhangs that edge.
//
// Every part prints without supports: the front and the mount face down (the
// mount ring down, with the collar at 45 degrees and the pocket on top), the
// knob top down and the cap flange down.
//
// XIAO and camera dimensions come from Seeed's official 3D model
// (seeed-studio-xiao-esp32s3-sense-3d_model.zip, 2023, OV2640 module); see
// models/README.md for every value and how it was taken.
//
// Coordinates: case_common.scad (X left to right seen from the back, Y up);
// Z = 0 is the front face (of the box, and of the ring for the mount) and
// positive Z goes into the camera. lens_pos and lens_off are given as seen
// from the front of the camera; the models are mirrored in X accordingly.
//
// Solder board: a 70 x 50 perfboard behind the XIAO, where every module is
// wired, on three posts in the middle (one below the XIAO between its L
// corners, two above beside the key posts). It stays clear of the encoder at
// the left and of the display's pin header (right end, 8.38 into this part).
//
// Power switch: a panel-mount slide switch on the inside of the left wall,
// next to the TP4056 charger, so charging port and switch are on one side.
// Its lever goes through a slot, its two ears are screwed to the wall (M2).
//
// Case screws (case_common.scad): four M3 countersunk screws from the
// bezel's face into heat-set inserts here: posts from the plate where the
// whole depth is free, and a boss hanging from the bottom left corner (its
// underside at 45 degrees from the walls) over the charger. The rim has a
// rebate for the bezel's lip.
//
// Holders: low ribs locate the battery and the DS3231 (fix them with foam
// double-sided tape; never squeeze a LiPo). The TP4056 gets a pocket that
// takes the push and pull of the charging plug: its USB-C against the wall
// opening, a stop wall behind it, and two barbs over its board.
//
// Encoder: the KY-040 hangs from the top wall by its M7 nut alone (as in the
// flight-radar project), shaft up through a hole; nothing else touches it.
// It keeps clear air around it because two of its dimensions are estimates.
//
// Shutter: a 6 x 6 tactile switch, plunger up, in an open-topped pocket on a
// holder that rises from the plate under the top wall, at the right end. It
// drops in from the back (legs towards the back) and crush ribs hold it; the
// pocket's floor takes the press. A round cap (part "cap") goes through a
// hole in the top wall, from outside; inside, it is glued to a disc (part
// "disc", the flange) that rests on the plunger and keeps it from coming out.
// The cap cannot be one piece: its flange does not go through the hole, and
// there is no room under the top wall to bring it in from inside (the holder
// is in the way). The disc slides in from the back over the switch, through
// the gap between the plunger and the top wall, and the cap's two pins go
// into its holes (off the axis, clear of the plunger) with a drop of CA glue.
//
// Styling (all in one colour): rounded corners and a filleted front edge
// (case_common.scad); a knurled panel cut into the front, round the lens and
// below the smooth top band; a recessed viewfinder window and the camera's
// name engraved on the band; a strap lug on each side; a collar round the
// shutter button; and a knurled trim ring round the lens (part "trim", glued
// on), so the eye sits in a short barrel. The front still prints face down:
// everything on the face is sunk into it; the lugs and the collar want
// supports.
//
// Export each part:
//   openscad -o camera_front.stl camera_front.scad
//   openscad -D 'part="mount"' -o camera_mount.stl camera_front.scad
//   openscad -D 'part="cap"' -o shutter_cap.stl camera_front.scad
//   openscad -D 'part="disc"' -o shutter_disc.stl camera_front.scad
//   openscad -D 'part="knob"' -o encoder_knob.stl camera_front.scad
//   openscad -D 'part="trim"' -o lens_trim.stl camera_front.scad

include <case_common.scad>

part = "front";  // "front", "mount", "cap", "knob", "trim", "assembly" or "layout" (previews only)

/* ---------------- XIAO Sense (Seeed 3D model) ---------------- */
// Outline of both boards, W x H. H runs from the expansion board's bottom
// edge (it overhangs the main board by 0.8) to the main board's USB-C end.
board        = [17.78, 21.755];
// Lens centre from the bottom-left corner of that outline, seen from the
// camera side: 3.53 in from the USB-C end, 0.64 left of the centre line
// (towards the U.FL antenna connector side).
lens_off     = [8.251, 18.223];
// Lens barrel steps from the base to the tip: [diameter, height].
barrel       = [[7.85, 1.90], [6.32, 0.75], [6.00, 0.75], [5.30, 0.26]];
barrel_h     = 3.66;           // lens barrel height above the module body
module_body  = [8.0, 8.0];     // square module body, centred on the lens
body_h       = 2.10;           // module body height (the wider module board starts behind it)
// The microSD socket sits right below the module (bottom end), its top this
// far behind the module's top face; the pocket's side walls reach over it.
sd_drop      = 2.27;
module_pcb   = [12.0, 8.0];    // module board under the body (wider across)
stack_h      = 10.30;          // module top face to the main board's back face

/* ---------------- Front ---------------- */
depth        = 25.0;  // total depth of this part (plate + wall)
plate_t      = 2.0;   // front plate thickness
fit          = 0.3;   // general clearance (the ring in the front hole, the board ends)
side_fit     = 0.6;   // clearance on each long side of the board (the first print was too tight)
module_fit   = 0.2;   // clearance around the module body in its pocket
lens_fit     = 0.15;  // clearance around the barrel's base ring (keeps the lens centred)
lens_pos     = case_outer / 2;  // lens centre seen from the front (default: centred)
corner_t     = 1.6;   // L wall thickness
corner_arm   = 4.0;   // L arm length along the bottom edge
// L arm length up the long edges (carries the clip barb). Longer arms run
// into the lens mount's collar (asserted below).
corner_side  = 5.0;

/* ---------------- Solder board ---------------- */
pcb_board    = [70.0, 50.0];  // perfboard outline, long side along the case
pcb_board_t  = 1.6;           // perfboard thickness
// Front (camera side) face of the board: behind the XIAO's back face with room
// for the wires on its pads, and above the battery (10.9 max) lying on the plate.
pcb_z        = 16.0;
post_d       = 4.5;           // post diameter
post_edge    = 1.0;           // post edge to the board edge (bottom) ...
post_top_dx  = 7.0;           // ... top posts this far either side of the lens centre
screw_d      = 1.8;           // pilot hole for an M2 self-tapping screw (drill the board 2.2)
screw_len    = 8.0;           // pilot hole depth from the post top
pcb_x0       = 36.5;          // board's left edge: clear of the encoder's pins
// Display pin header: 14 pins on the right end of the display PCB, 2.00 from
// its edge, 8.38 behind the PCB back (MSP3520 drawing). The board has to stay
// clear of it.
hdr_keepout  = 5.0;
tft_back_parts = 3.0;         // tallest SMD part on the display PCB back

/* ---------------- Power switch ---------------- */
// Panel-mount mini slide switch (SS-12F15 style, no official drawing found).
// Measured by the user: body 11 x 5, ear holes ~15 apart, and the window in
// the switch's metal plate the lever moves in (7 x 4). The case slot copies
// that window plus play, so the lever never rubs whatever its travel.
sw_body      = [11.0, 6.8];   // body: length along the lever travel x width
sw_depth     = 5.0 + 3.0;     // body + solder lugs, inwards from the wall
sw_ear_pitch = 15.0;          // ear hole centre to centre (along the body length)
sw_ear_len   = 20.0;          // ear plate end to end (from the photo)
sw_hole_d    = 2.4;           // through the wall, for M2 screws (nut inside)
sw_window    = [7.0, 4.0];    // window in the switch plate: along the travel x across
sw_slot_fit  = 0.3;           // play on each side of the window
sw_y         = 29.5;          // switch centre along the wall (model Y, from the bottom outer edge)
sw_z         = 9.0;           // switch centre depth (model Z, from the front face)

/* ---------------- Case screws ---------------- */
// M3 heat-set inserts (typical: 4.6-5.0 OD -> 4.0-4.2 hole, ~0.5 under the OD).
insert_hole_d = 4.0;
insert_len    = 4.0;   // insert length; the hole is 1 deeper (the case screws reach 4.3 in)
case_boss_d   = 8.0;   // boss diameter around the insert
case_boss_z0  = 12.5;  // where the hanging boss's 45-degree underside meets the walls: above the charger

/* ---------------- Holders ---------------- */
rib_t        = 1.2;   // holder rib thickness
// Battery 103450 lying on the plate right of the lens mount, centred along
// the case's height. 54 x 34 x 10 (the first print, made for 29 wide, did not
// take it: the user measured 34 then).
bat_size     = [34.0, 54.0, 10.0];
bat_fit      = 0.3;
bat_x0       = 86.5;  // battery's left edge: just clear of the lens mount's collar
bat_rib_h    = 8.0;   // most of the cell's 10, so the ribs hold it like the XIAO's corners
bat_rib_len  = 10.0;  // L ribs at the battery's corners
// TP4056 USB-C charger: USB-C end against the switch's wall (model X = 0),
// on two rails that clear the bottom of the board (the connector's shell tabs).
tp_size      = [28.0, 18.0];  // with the USB-C sticking out x width (measured after the first print)
tp_pcb_t     = 1.6;           // board thickness (estimated)
tp_h         = 3.0;           // total height, measured by the user (data sheets: 4.3)
tp_rail_h    = 1.0;
tp_fit       = 0.3;
// The USB-C's height is not known: the user's 3.0 total suggests a
// mid-mount receptacle (centre ~1.5 above the board's underside); a top-mount
// one would put it 1.6 above the board's top face. The wall opening spans
// both, so either fits.
tp_port_w    = 10.0;          // opening width: the plug's metal shell (8.4) plus play
tp_port_play = 0.6;           // above and below the plug's shell (2.6 tall)
tp_barb_len  = 6.0;           // barbs at the middle of the long sides
tp_stop_t    = 1.2;           // stop wall behind the board (also the DS3231's left rib)
// DS3231 module (ZS-042), long side vertical, on the bottom wall between the
// charger pocket and the lens mount: the only column there as wide as the
// board that the mount's round back does not reach (the first print had it
// under the top wall, where its corner hit the mount). Its back has the
// CR2032 holder, so it sits on that; 8 total height is an estimate (measure).
ds_size      = [22.0, 34.0, 8.0];   // the length includes its pins (they are not unsoldered)
ds_fit       = 0.3;
ds_rib_top   = 7.5;           // rib height above the plate: past its board, near its top (8)

/* ---------------- Rotary encoder (KY-040) ---------------- */
// The same module as the flight-radar project: Plaintron KY-040 drawing (PCB,
// body) and the Alps EC11B15242AE sheet (bushing, shaft, nut). Shaft up; the
// PCB lies flat under the top wall, its header edge towards the middle and
// its long edge with the holes towards the front face.
ky_pcb       = [26.0, 19.0];  // PCB: along the case (X) x across (Z)
ky_t         = 2.0;           // PCB thickness (drawing 1.6, caliper ~2)
ky_body_h    = 6.0;           // encoder body above the PCB (13.6 square)
ky_under     = 2.5;           // solder joints under the PCB
ky_pin_out   = 3.0;           // header pins + wires past the header edge
ky_axis_hdr  = 14.0;          // shaft to the header edge (ESTIMATE: measure)
ky_axis_hole = 11.0;          // shaft to the long edge with the holes (19 - 8; ESTIMATE: measure)
ky_clear     = 2.5;           // air left of the module (covers the estimates)
enc_z        = 14.5;          // shaft depth from the front face
ec_bush_d    = 7.6;           // hole in the top wall for the M7 bushing
ec_bush_l    = 7.0;           // bushing above the body
ec_shaft     = [6.0, 4.5, 12.0];  // D shaft: diameter, across the flat, length above the bushing
// To keep the knob low, the module sits under a pad that thickens the top
// wall around the bushing (only the nut is left above the top), and the shaft
// is cut down (it is 12 long; the D flat runs 10 from its tip).
ky_pad       = 2.5;           // pad under the top wall: wall + pad = bushing - nut - 0.5
ec_nut_t     = 2.0;           // M7 nut thickness (no washer)
ec_shaft_cut = 6.5;           // shaft length above the bushing after cutting it

/* ---------------- Encoder knob ---------------- */
knob_d        = 24.0;
knob_skin     = 1.6;   // material above the shaft tip
knob_bore_fit = 0.4;   // play of the round bore (printed holes shrink)
knob_flat_fit = 0.2;   // play at the D flat
knob_skirt_gap = 0.7;  // knob to the top: more than the push-button travel (~0.5)
knob_skirt_id = 13.0;  // skirt inside: clears the nut corners (10.4) and a washer up to ~12.6
knob_grooves  = 48;    // knurling

/* ---------------- Shutter ---------------- */
// 6 x 6 tactile switch with two legs out of one side (estimated: measure).
sh_body      = 6.0;    // body side
sh_body_h    = 3.5;    // body height without the plunger
sh_total_h   = 5.0;    // with the plunger
sh_from_right = 11.0;  // switch centre from the right edge, seen from the back
sh_z         = enc_z;  // in line with the encoder knob
sh_fit       = 0.25;   // play around the body in the pocket (0.15 was tight in the first print)
sh_rib       = 0.3;    // crush ribs on the pocket's side walls (hold the switch)
sh_wall      = 1.2;    // holder walls around the pocket
sh_floor     = 1.2;    // pocket floor under the switch base
cap_hole_d   = 12.6;   // hole in the top wall for the cap
cap_d        = 11.5;   // cap: 0.55 play a side in its hole (12.0, 0.3 a side, did not go in)
cap_flange   = [15.0, 1.0];  // disc inside the case: diameter x thickness
cap_pin      = [2.0, 0.9];   // the cap's two pins into the disc: diameter x length
cap_pin_r    = 3.8;          // pins off the axis (the plunger is 3.5 across)
cap_pin_fit  = 0.7;          // disc holes = pin + this (glue room; 0.4 was too tight for one pin)
cap_proud    = 3.0;    // how far the cap stands out of the top
cap_gap      = 0.4;    // flange to the top wall: more than the switch's travel (0.25)

/* ---------------- Styling ---------------- */
name_text    = "ESP-CAM";     // engraved on the top band (seen from the front)
name_size    = 4.2;
name_depth   = 0.5;
panel_y1     = case_band_y1;  // top of the knurled panel (case_common.scad: depth and knurl too)
panel_margin = 4.0;    // panel inset from the outline (and its corner radius)
lens_clear   = 18.5;   // smooth face round the lens (the trim ring is 17 in radius)
finder_pos   = [-30.0, 50.5];      // viewfinder window centre from the lens centre (model X)
finder_size  = [15.0, 8.5, 0.4];   // outer recess: size and depth
finder_win   = [11.0, 4.6, 1.0];   // window: size and depth (glue a dark insert in, if you like)
lug_y        = 50.5;   // strap lugs: height on the side walls
lug          = [5.0, 3.5, 8.0];    // out from the wall, thickness (Y), height (Z)
lug_hole     = 3.2;
sh_collar    = [16.0, 1.0];        // shutter collar: diameter, height on the top
trim_d       = 34.0;   // lens trim ring: outer diameter
trim_h       = [1.6, 2.2];         // knurled band height, inner lip height
trim_lip_d   = 30.0;
trim_notches = 72;

/* ---------------- Board clips ---------------- */
// The board is held in depth by barbs that snap over the main board's back
// face: on the side arms of the two L corners (bottom end) and on two clip
// walls on the back of the lens mount (camera end; the front has no room
// there because of the mount's collar). The board ends up clamped between
// the camera module, which bears on the mount, and the barbs.
clip_barb    = 0.6;   // how far a barb reaches over the board's back face
clip_ramp    = 0.9;   // barb lead-in height (45-degree-ish ramp on top)
clip_zfit    = 0.2;   // play between the board's back face and the barbs
clip_t       = 1.2;   // mount clip wall thickness (thin so it flexes)
clip_v       = [-10.0, 0.0];  // mount clip span along the long edge, from the lens centre
barb_from    = 1.5;   // corner barbs start this far up the side arm

/* ---------------- Lens mount ---------------- */
ring_d       = 26.0;  // ring outer diameter (the front hole is this + 2 * fit)
ring_proud   = 1.0;   // how far the ring stands out of the front face
ring_chamfer = 0.6;   // 45-degree chamfer on the ring's outer front edge
collar       = 2.0;   // 45-degree collar behind the plate: radial overhang = height
grooves      = 4;     // concentric V-grooves on the ring face
groove_d     = 0.4;   // groove depth (45-degree walls)
bore_d       = 6.7;   // front bore (clears the barrel above its base ring)
bore_chamfer = 1.0;   // 45-degree chamfer where the bore meets the face
pocket_t     = 1.2;   // module pocket wall thickness
pocket_h     = 1.2;   // module pocket wall height: well short of the module board
                      // and of the microSD socket behind the module (sd_drop)

/* ---------------- Rotation key ---------------- */
// A fin on top of the mount's collar drops between two posts on the back of
// the front plate, so the mount (and the camera pocket) only fits one way.
// Hidden behind the plate; the fin's underside is at 45 degrees so the mount
// still prints ring down without supports.
key_w        = 3.0;          // fin width
key_len      = 4.5;          // fin radial length from the hole edge
key_fit      = 0.2;          // clearance between the fin and each post
key_post     = [2.0, 2.5];   // post size: across x radial
key_post_h   = 4.5;          // post height above the plate back

$fn = 96;

/* ---------------- Derived ---------------- */
ring_r   = ring_d / 2;
plug_h   = ring_proud + plate_t;        // the ring part that goes through the plate
mount_z  = plug_h + collar;             // back face of the mount = module top face
lens_tip = mount_z - barrel_h;          // lens tip, behind the ring face
base_top = mount_z - barrel[0][1];      // where the barrel's base ring ends
hole_r   = barrel[0][0] / 2 + lens_fit;      // bore for the base ring
step_z   = base_top - 0.2;              // the bore narrows here
bore_r   = bore_d / 2;
echo(str("Lens tip behind the ring face: ", lens_tip, " mm"));

// Lens centre in model coordinates (X mirrored: the parts are seen from Z-).
lens_c    = [case_outer[0] - lens_pos[0], lens_pos[1]];
// Board outline corner relative to the lens, in model coordinates.
board_rel = [-(board[0] - lens_off[0]), -lens_off[1]];
// The board's back face in front coordinates (the mount's back is the module top).
board_back_z = mount_z - ring_proud + stack_h;
// The pocket hugs the module body only (the 12-wide module board is deeper).
mod_env   = module_body + [2 * module_fit, 2 * module_fit];

// Key: the fin starts at the hole edge; the posts start just outside the
// collar, so they never touch it.
key_r0   = ring_r + fit;
key_r1   = key_r0 + key_len;
key_top  = plug_h + key_len;            // fin top (its underside rises at 45 degrees)
post_r0  = key_r0 + collar + 0.7;
post_x   = key_w / 2 + key_fit + key_post[0] / 2;  // post centre off the axis

// The mount clip walls have to stand on the mount's back disk.
mount_back_r = ring_r + fit + collar;
clip_corner_r = max([for (x = [board_rel[0] - side_fit - clip_t, board_rel[0] + board[0] + side_fit + clip_t],
                          y = clip_v) norm([x, y])]);

assert(lens_tip > 0.3, "the lens would stand out of the ring");
// The tops of the L corners' side arms have to clear the mount's collar.
corner_top_r = min([for (x = [board_rel[0] - side_fit, board_rel[0] + board[0] + side_fit])
                        norm([x, board_rel[1] - fit + corner_side])]);

assert(clip_corner_r < mount_back_r, "mount clips stick out of the mount's back disk");
assert(corner_top_r > mount_back_r + fit, "L corner side arms run into the lens mount's collar");
assert(clip_v[1] < board[1] - lens_off[1] - 0.5, "mount clips run past the board's USB-C end");
assert(key_r1 > post_r0 + 1, "key fin too short to reach between the posts");
assert(plug_h + key_post_h > plug_h + (post_r0 - key_r0) + 0.5,
       "key posts too short to catch the fin");
assert(bore_r > barrel[1][0] / 2 + 0.15, "bore_d too small for the lens barrel");
assert(step_z > bore_chamfer + 0.4, "bore chamfer runs into the base ring bore");
assert(pocket_h < body_h - 0.3, "module pocket would reach the module board");
assert(pocket_h < sd_drop - 0.8, "module pocket walls would hit the microSD socket");
assert(board_back_z < depth, "depth too small for the XIAO stack");
// Solder board
pcb_y0 = (case_outer[1] - pcb_board[1]) / 2;
pcb_posts_xy = [
    [lens_c[0], pcb_y0 + post_d / 2 + post_edge],                                   // below the XIAO
    for (s = [-1, 1]) [lens_c[0] + s * post_top_dx, pcb_y0 + pcb_board[1] - post_d / 2 - post_edge],
];
// X spans of the things posts must not touch, near the plate: the XIAO's L
// corners (bottom) and the key posts (top).
corner_o = lens_c[0] + board_rel[0] - side_fit;
corner_spans = [[corner_o - corner_t, corner_o + corner_arm],
                [corner_o + board[0] + 2 * side_fit - corner_arm, corner_o + board[0] + 2 * side_fit + corner_t]];
key_span = [lens_c[0] - post_x - key_post[0] / 2, lens_c[0] + post_x + key_post[0] / 2];
function overlaps(a, b) = a[0] < b[1] && b[0] < a[1];
assert(pcb_z > board_back_z + 1.2, "solder board too close to the XIAO's back (no room for its wires)");
assert(bat_rib_h < bat_size[2], "battery ribs taller than the battery");
assert(pcb_z > plate_t + 10.9 + 0.5, "solder board would press on the battery (10.9 max)");
assert(pcb_z + pcb_board_t < depth - tft_back_parts - 2.5, "no room between the solder board and the display back");
assert(pcb_x0 + pcb_board[0] + hdr_keepout < tft_hdr_x - 1.27, "solder board would reach the display pin header");
assert(pcb_y0 >= case_wall + 0.5, "solder board too wide for the cavity");
for (p = pcb_posts_xy) {
    span = [p[0] - post_d / 2 - 0.5, p[0] + post_d / 2 + 0.5];
    assert(norm(p - lens_c) > ring_r + fit + collar + post_d / 2 + 0.5, "solder board post hits the lens mount");
    assert(!overlaps(span, corner_spans[0]) && !overlaps(span, corner_spans[1]) || p[1] - post_d / 2 > lens_c[1] + board_rel[1] + corner_side,
           "solder board post hits the XIAO's L corners");
    assert(!overlaps(span, key_span) || p[1] + post_d / 2 < lens_c[1] + post_r0 - 0.5, "solder board post hits the key posts");
}
assert(pcb_posts_xy[0][1] + post_d / 2 < lens_c[1] + board_rel[1] - fit - 0.5, "bottom post reaches the XIAO's bottom end");
// Power switch
sw_slot = sw_window + [2 * sw_slot_fit, 2 * sw_slot_fit];
assert(sw_slot[0] / 2 < sw_ear_pitch / 2 - sw_hole_d / 2 - 1, "power switch slot runs into its screw holes");
assert(sw_slot[1] < sw_body[1], "power switch slot taller than the switch body");
assert(sw_y - sw_ear_len / 2 > case_wall + 1 && sw_y + sw_ear_len / 2 < case_outer[1] - case_wall - 1,
       "power switch ears run into the corners");
assert(sw_z - sw_body[1] / 2 > plate_t + 0.5, "power switch body runs into the front plate");
// Behind the switch the display pin header may come in (z > depth - 8.38) and
// the solder board starts at pcb_x0: the switch must stay clear of both.
assert(sw_z + sw_body[1] / 2 < depth - 8.38 - 1, "power switch would reach the display pin header");
assert(case_wall + sw_depth < pcb_x0 - 1 || sw_z + sw_body[1] / 2 < pcb_z - 1, "power switch hits the solder board");

// Case screws: none stands on the plate, so the parts under them go in
// freely. The bottom ones hang from the corner walls (the left one over the
// charger); the other two hang from the end walls (the left one over the
// power switch, below the encoder: a post at x = 14 kept the encoder module
// from going in; the right one below the shutter holder). Undersides at 45
// degrees from the walls, from case_boss_z0 up, so they print without supports.
cs_hang = [case_screws[0], case_screws[2]];   // corner bosses
cs_wall = [case_screws[1], case_screws[3]];   // end wall bosses
function wall_off(c) = min(c[0], case_outer[0] - c[0]) - case_wall;   // from its end wall
for (c = cs_hang) let(d = [wall_off(c), c[1] - case_wall])
    assert(depth - insert_len - 1.0 > case_boss_z0 + min(d) + insert_hole_d / 2 + 0.8,
           "case screw insert hole breaks through the corner boss's underside");
for (c = cs_wall)
    assert(depth - insert_len - 1.0 > case_boss_z0 + wall_off(c) + insert_hole_d / 2 + 0.8,
           "case screw insert hole breaks through the wall boss's underside");
// Over the switch's ear plate and the nut on its top screw (the body is lower down the wall).
assert(cs_wall[0][1] - case_boss_d / 2 > sw_y + sw_body[0] / 2 + 0.5 || case_boss_z0 > sw_z + sw_body[1] / 2 + 0.5,
       "wall case screw boss comes down onto the power switch's body");
assert(case_boss_z0 > sw_z + 2.2 + 1.0, "wall case screw boss comes down onto the power switch's ears and nut");
// The right bosses stay clear of the battery and the display's pin header.
for (c = [cs_hang[1], cs_wall[1]])
    assert(c[0] - case_boss_d / 2 > max(bat_x1 + bat_fit + rib_t, tft_hdr_x + 1.27) + 0.5, "right case screw boss hits the battery or the display header");
assert(case_wall - case_lip_t - case_lip_fit >= 0.8, "rim too thin inside the lip rebate");

// Holders. Nothing on the plate may reach the lens mount (collar and back disk).
collar_keep = mount_back_r + 0.5;
function rect_dist(c, r) = norm([max(r[0][0] - c[0], 0, c[0] - r[1][0]), max(r[0][1] - c[1], 0, c[1] - r[1][1])]);
// Lowest y (above the lens) / highest x (left of it) a rib can reach at a given x / y.
function clear_y(x) = lens_c[1] + sqrt(max(0, collar_keep * collar_keep - pow(lens_c[0] - x, 2)));
function clear_x(y) = lens_c[0] - sqrt(max(0, collar_keep * collar_keep - pow(lens_c[1] - y, 2)));

bat_x1 = bat_x0 + bat_size[0];
bat_y0 = (case_outer[1] - bat_size[1]) / 2;
bat_y1 = bat_y0 + bat_size[1];
bat_end = bat_y0 - bat_fit - case_wall;   // room between a battery end and the wall
// L ribs at the four corners: along the sides, and pads on the walls at the ends.
bat_ribs = [
    for (sx = [0, 1]) let(xs = sx == 0 ? [bat_x0 - bat_fit - rib_t, bat_x0 - bat_fit] : [bat_x1 + bat_fit, bat_x1 + bat_fit + rib_t],
                          xe = sx == 0 ? [bat_x0 - bat_fit - rib_t, bat_x0 + bat_rib_len] : [bat_x1 - bat_rib_len, bat_x1 + bat_fit + rib_t]) each [
        [[xs[0], bat_y0 - bat_fit], [xs[1], bat_y0 + bat_rib_len], plate_t + bat_rib_h],
        [[xs[0], bat_y1 - bat_rib_len], [xs[1], bat_y1 + bat_fit], plate_t + bat_rib_h],
        if (bat_end >= 0.8) each [
            [[xe[0], case_wall - 0.01], [xe[1], bat_y0 - bat_fit], plate_t + bat_rib_h],
            [[xe[0], bat_y1 + bat_fit], [xe[1], case_outer[1] - case_wall + 0.01], plate_t + bat_rib_h],
        ],
    ],
];
assert(bat_x0 > lens_c[0] + mount_back_r + 0.3, "the battery runs into the lens mount's collar");

tp_x0 = case_wall + 0.2;          // the USB-C's face 0.2 off the wall
// The board sits in the bottom left corner, which is rounded inside (radius
// case_r - case_wall): its corner has to clear the curve.
in_r  = case_r - case_wall;
tp_y0 = case_wall + in_r - sqrt(in_r * in_r - pow(in_r - (tp_x0 - case_wall), 2)) + tp_fit + rib_t;
tp_y1 = tp_y0 + tp_size[1];
tp_board_z = plate_t + tp_rail_h;
tp_stop_x = tp_x0 + tp_size[0] + tp_fit;
tp_ribs = [
    // Stop wall behind the board, taking the plug's push
    [[tp_stop_x, tp_y0 - tp_fit - rib_t], [tp_stop_x + tp_stop_t, tp_y1 + tp_fit + rib_t], tp_board_z + tp_h],
    // Side ribs, each carrying a barb
    [[tp_x0 + 3, tp_y1 + tp_fit], [tp_stop_x + 0.01, tp_y1 + tp_fit + rib_t], tp_board_z + tp_pcb_t + clip_zfit + clip_ramp],
    [[tp_x0 + 3, tp_y0 - tp_fit - rib_t], [tp_stop_x + 0.01, tp_y0 - tp_fit], tp_board_z + tp_pcb_t + clip_zfit + clip_ramp],
];

ds_x0 = tp_stop_x + tp_stop_t + ds_fit;   // the charger's stop wall is its left rib
ds_y0 = case_wall + ds_fit;
ds_x1 = ds_x0 + ds_size[0];
ds_y1 = ds_y0 + ds_size[1];
sw_body_x1 = case_wall + sw_depth;          // the switch body and lugs end here
sw_body_y1 = sw_y + sw_body[0] / 2;
sw_nut_y1  = sw_y + sw_ear_pitch / 2 + 2.5;  // M2 nut on the top ear screw
xiao_top_y = lens_c[1] + board[1] - lens_off[1] + 1.5;  // the XIAO's USB-C end, with the connector
// Its bottom end bears on the bottom wall.
ds_ribs = [
    // Left: the charger's stop wall, carried on up the board
    [[ds_x0 - ds_fit - tp_stop_t, case_wall - 0.01], [ds_x0 - ds_fit, ds_y1 + ds_fit + rib_t], plate_t + ds_rib_top],
    // Top
    [[ds_x0 - ds_fit, ds_y1 + ds_fit], [ds_x1, ds_y1 + ds_fit + rib_t], plate_t + ds_rib_top],
    // Right: below the lens mount only
    [[ds_x1 + ds_fit, case_wall - 0.01], [ds_x1 + ds_fit + rib_t, min(ds_y1, lens_c[1] - sqrt(max(0, collar_keep * collar_keep - pow(lens_c[0] - ds_x1 - ds_fit - rib_t, 2))))],
     plate_t + ds_rib_top],
];

for (r = concat(bat_ribs, tp_ribs, ds_ribs))
    assert(rect_dist(lens_c, r) > mount_back_r + 0.3, str("holder rib hits the lens mount: ", r));
assert(rect_dist(lens_c, [[ds_x0, ds_y0], [ds_x1, ds_y1]]) > mount_back_r + 0.5, "DS3231 runs into the lens mount");
assert(ds_y1 + ds_fit + rib_t < case_screws[1][1] - case_boss_d / 2 - 0.5 || ds_x0 - ds_fit - tp_stop_t > case_screws[1][0] + case_boss_d / 2 + 0.5,
       "DS3231 runs into the left case screw post");
assert(ds_x1 < lens_c[0] + board_rel[0] - 0.5, "DS3231 runs into the XIAO");
for (p = pcb_posts_xy) assert(rect_dist(p, [[ds_x0 - ds_fit - tp_stop_t, ds_y0], [ds_x1 + ds_fit + rib_t, ds_y1 + ds_fit + rib_t]]) > post_d / 2 + 0.3, "DS3231 hits a solder board post");
assert(tp_stop_x + tp_stop_t < corner_o - corner_t - 0.5, "charger pocket hits the XIAO's L corners");
assert(sw_y - sw_ear_len / 2 > tp_y1 + tp_fit + rib_t || sw_z - 2.2 > tp_board_z + tp_pcb_t + clip_zfit + clip_ramp,
       "charger pocket hits the switch's ears");
// Opening from a mid-mount plug's bottom to a top-mount plug's top.
tp_port_z = [tp_board_z + 1.5 - 1.3 - tp_port_play, tp_board_z + tp_pcb_t + 1.6 + 1.3 + tp_port_play];
assert(tp_port_z[0] > plate_t + 0.5, "USB-C opening runs into the front plate");
assert(ds_x1 + ds_fit + rib_t < key_span[0] - 0.5, "DS3231 right rib hits the key posts");

// Encoder: the module hangs from the inner face of the top wall.
top_in  = case_outer[1] - case_wall;          // inner face of the top wall
ky_x0   = case_wall + ky_clear;               // PCB's left edge (the header edge is on the right)
enc_x   = ky_x0 + ky_pcb[0] - ky_axis_hdr;    // shaft
ky_top  = top_in - ky_pad;                     // the encoder body bears here
ky_y0   = ky_top - (ky_body_h + ky_t + ky_under);
ky_box  = [[ky_x0, ky_y0, enc_z - ky_axis_hole], [ky_x0 + ky_pcb[0] + ky_pin_out, top_in, enc_z - ky_axis_hole + ky_pcb[1]]];
assert(ky_box[0][2] > plate_t + 1, "encoder module too close to the front plate");
assert(ky_box[1][2] < depth - 1, "encoder module too close to the seam");
assert(ky_box[0][1] > sw_nut_y1 + 1, "encoder module hits the power switch");
assert(ky_box[0][1] > ds_y1 + ds_fit + rib_t + 1 || ky_box[1][0] + 1.5 < ds_x0 - ds_fit - tp_stop_t, "encoder module hits the DS3231's ribs");
assert(ky_box[1][0] + 2.0 < pcb_x0, "encoder module hits the solder board");
assert(case_screws[1][1] + case_boss_d / 2 < ky_box[0][1] - 1, "case screw boss hits the encoder module");
bush_top  = ky_top + ec_bush_l;
ky_pad_w  = 16.0;                                // pad side (the body is 13.6 square)
assert(enc_x - ky_pad_w / 2 > case_wall && enc_z + ky_pad_w / 2 < depth - 1, "encoder pad too big");
shaft_tip = bush_top + ec_shaft_cut;
assert(bush_top - case_outer[1] >= ec_nut_t, "bushing too short for the nut over the thickened top");
assert(ec_shaft_cut <= ec_shaft[2] && ec_shaft_cut >= 5, "cut the shaft to between 5 and its full length");
knob_y0   = case_outer[1] + knob_skirt_gap;   // knob underside
knob_h    = shaft_tip + knob_bore_fit + knob_skin - knob_y0;
knob_cav  = bush_top + 0.5 - knob_y0;   // skirt cavity: over the bushing and the nut
assert(knob_cav > case_outer[1] + ec_nut_t - knob_y0 + 0.3, "knob skirt too shallow for the nut");
assert(enc_z + knob_d / 2 < depth + 7.9 + 1 && enc_z - knob_d / 2 > -1, "knob sticks out past the case");

// Shutter: cap flange under the top wall, the plunger under it, the switch
// base on the pocket floor.
sh_x       = case_outer[0] - sh_from_right;
sh_pocket  = sh_body + 2 * sh_fit;
sh_tip_y   = top_in - cap_gap - cap_flange[1];     // plunger tip = flange underside
sh_base_y  = sh_tip_y - sh_total_h;
sh_box     = [[sh_x - sh_pocket / 2 - sh_wall, sh_base_y - sh_floor], [sh_x + sh_pocket / 2 + sh_wall, sh_base_y + sh_body_h]];
cap_len    = case_outer[1] + cap_proud - sh_tip_y;
assert(sh_pocket - 2 * sh_rib < sh_body, "shutter crush ribs do not grip the switch");
assert(cap_flange[0] > cap_hole_d + 1.5, "cap flange does not catch under the top wall");
assert(cap_pin_r - (cap_pin[0] + cap_pin_fit) / 2 > 3.5 / 2 + 0.5, "cap pins over the plunger");
assert(cap_pin_r + (cap_pin[0] + cap_pin_fit) / 2 < cap_d / 2 - 0.5, "cap pins outside the cap");
assert(cap_pin[1] <= cap_flange[1], "cap pins stick out under the disc");
// The disc slides in from the back over the switch: the gap at the plunger and over the holder.
assert(top_in - sh_tip_y > cap_flange[1] + 0.3 && top_in - sh_box[1][1] > cap_flange[1] + 0.3, "no room to slide the cap's disc in");
assert(sh_base_y + sh_body_h < sh_tip_y - 0.3, "shutter holder walls reach the cap flange");
assert(sh_box[0][0] > bat_x1 + bat_fit + rib_t + 0.5, "shutter holder hits the battery's ribs");
assert(sh_x - cap_flange[0] / 2 > bat_x1 + bat_fit + 0.5, "cap flange over the battery");
assert(sh_z + cap_flange[0] / 2 < depth - case_lip_h - 0.2 && sh_z + sh_pocket / 2 < depth - 1, "shutter too close to the seam");
assert(case_screws[3][1] + case_boss_d / 2 < sh_box[0][1] - 0.5, "case screw boss hits the shutter holder");
assert(sh_box[1][0] < case_outer[0] - case_wall, "shutter holder past the right wall");
// Styling
assert(knurl_depth < plate_t - 0.8, "knurl leaves the front plate too thin");
assert(max(name_depth, finder_win[2]) < plate_t - 0.8, "engraving leaves the front plate too thin");
assert(lens_clear > trim_d / 2 + 0.5, "the knurled panel runs under the lens trim");
assert(trim_lip_d < trim_d && 2 * (ring_r + fit) < trim_lip_d - 2, "lens trim too thin");
assert(trim_h[1] - ring_proud > 0.5, "lens trim lower than the lens ring");
assert(lug_y + lug[1] / 2 < case_outer[1] - case_r && lug_y - lug[1] / 2 > case_r, "strap lug on the rounded corner");
assert(lug_y - lug[1] / 2 > sw_y + sw_ear_len / 2 + 0.5, "strap lug over the power switch's ears");
// The case screws' countersinks in the bezel stay off the face fillet.
for (c = case_screws) assert(min(c[0], case_outer[0] - c[0], c[1], case_outer[1] - c[1]) - case_csk_d / 2 > case_fillet,
                             "case screw countersink on the face fillet");

assert(case_boss_z0 > tp_board_z + tp_pcb_t + 3.2 + 0.5, "hanging case screw boss comes down onto the charger");

/* ---------------- Front ---------------- */
module shell() {
    r = case_lip_t + case_lip_fit;
    difference() {
        case_body(depth);
        translate([0, 0, plate_t]) linear_extrude(depth) case_outline2d(case_wall);
        // Rebate for the bezel's lip: the outer part of the rim.
        translate([0, 0, depth - case_lip_h - 0.2]) linear_extrude(case_lip_h + 1)
            difference() { offset(delta = 1) case_outline2d(0); case_outline2d(r); }
    }
}

// Region above a 45-degree plane rising from the wall at x = 0 (z = z0 + x).
module above_slope(z0) {
    translate([0, 0, z0]) rotate([0, -45, 0]) translate([-20, -100, 0]) cube([200, 200, 200]);
}

// Case screw boss for the cavity corner at the origin (walls along x < 0 and
// y < 0): a boss around the insert, its top at the seam, grown into the
// corner and cut from below by 45-degree planes rising from both walls.
module case_boss(h) {
    difference() {
        intersection() {
            hull() {
                translate([h[0], h[1], case_boss_z0]) cylinder(d = case_boss_d, h = depth - case_boss_z0);
                translate([-0.01, -0.01, case_boss_z0]) cube([h[0], h[1], depth - case_boss_z0]);
            }
            union() { above_slope(case_boss_z0); mirror([1, -1, 0]) above_slope(case_boss_z0); }
        }
        translate([h[0], h[1], depth - insert_len - 1.0]) cylinder(d = insert_hole_d, h = insert_len + 1.1, $fn = 32);
    }
}

// Case screw boss on the wall along x < 0: the same, with one wall.
module case_wall_boss(h) {
    difference() {
        intersection() {
            hull() {
                translate([h[0], h[1], case_boss_z0]) cylinder(d = case_boss_d, h = depth - case_boss_z0);
                translate([-0.01, h[1] - case_boss_d / 2, case_boss_z0]) cube([h[0], case_boss_d, depth - case_boss_z0]);
            }
            above_slope(case_boss_z0);
        }
        translate([h[0], h[1], depth - insert_len - 1.0]) cylinder(d = insert_hole_d, h = insert_len + 1.1, $fn = 32);
    }
}

module case_bosses() {
    // Left end: as modelled; right end: mirrored in X.
    translate([case_wall, case_wall, 0]) case_boss(cs_hang[0] - [case_wall, case_wall]);
    translate([case_wall, 0, 0]) case_wall_boss(cs_wall[0] - [case_wall, 0]);
    translate([case_outer[0] - case_wall, case_wall, 0]) mirror([1, 0, 0])
        case_boss([wall_off(cs_hang[1]), cs_hang[1][1] - case_wall]);
    translate([case_outer[0] - case_wall, 0, 0]) mirror([1, 0, 0])
        case_wall_boss([wall_off(cs_wall[1]), cs_wall[1][1]]);
}

// Ribs standing on the plate: [[x0, y0], [x1, y1], top z].
module ribs(list) {
    for (r = list) translate([r[0][0], r[0][1], plate_t - 0.01])
        cube([r[1][0] - r[0][0], r[1][1] - r[0][1], r[2] - plate_t + 0.01]);
}

// TP4056 pocket: rails under the board's long edges, a stop wall behind it,
// a rib along its inner side, and barbs over the board on that rib and on the
// case wall. The USB-C opening is cut in front().
module tp_pocket() {
    catch_z = tp_board_z + tp_pcb_t + clip_zfit;
    xm = tp_x0 + tp_size[0] / 2 - tp_barb_len / 2;
    ribs(tp_ribs);
    // Rails (the stop wall and the rib are already there)
    for (y = [tp_y0, tp_y1 - 1.5])
        translate([tp_x0 + 3, y, plate_t - 0.01]) cube([tp_size[0] - 3, 1.5, tp_rail_h + 0.01]);
    translate([xm, tp_y0 - tp_fit, catch_z]) barb_x(tp_barb_len);
    translate([xm, tp_y1 + tp_fit, catch_z]) mirror([0, 1, 0]) barb_x(tp_barb_len);
}

module tp_port_cut() {
    h  = tp_port_z[1] - tp_port_z[0];
    zc = (tp_port_z[0] + tp_port_z[1]) / 2;
    yc = tp_y0 + tp_size[1] / 2;
    hull() for (s = [-1, 1])
        translate([-0.01, yc + s * (tp_port_w - h) / 2, zc]) rotate([0, 90, 0])
            cylinder(d = h, h = case_wall + 0.02, $fn = 32);
}

// Snap barb along +Y on a wall whose inner face is at x = 0 (board at x > 0):
// flat catching face at z = 0 facing the plate, ramp up to the wall top.
module barb(len, reach = clip_barb) {
    translate([0, len, 0]) rotate([90, 0, 0]) linear_extrude(len)
        polygon([[-0.01, 0], [reach, 0], [-0.01, clip_ramp]]);
}

// The same along +X on a face at y = 0, the board at y > 0.
module barb_x(len, reach = clip_barb) {
    translate([len, 0, 0]) rotate([0, 0, 90]) barb(len, reach);
}

// L corner for the (-,-) corner of the board outline, from the plate to just
// past the board's back face, with a barb on the side arm. The bottom arm has
// none: there the expansion board overhangs the main board by 0.8.
module corner() {
    catch_z = board_back_z + clip_zfit;
    h = catch_z + clip_ramp - plate_t;
    translate([0, 0, plate_t - 0.01]) {
        translate([-corner_t, -corner_t, 0]) cube([corner_arm + corner_t, corner_t, h]);
        translate([-corner_t, -corner_t, 0]) cube([corner_t, corner_side + corner_t, h]);
    }
    translate([0, barb_from, catch_z]) barb(corner_side - barb_from);
}

// Only the bottom end: at the USB-C end the module overhangs the board and
// the mount's pocket locates that end instead.
module board_corners() {
    o = lens_c + board_rel - [side_fit, fit];
    w = board[0] + 2 * side_fit;
    translate(o) {
        corner();
        translate([w, 0, 0]) mirror([1, 0, 0]) corner();
    }
}

// Two posts on the plate back, above the hole, either side of the mount's fin.
module key_posts() {
    for (s = [-1, 1])
        translate([lens_c[0] + s * post_x - key_post[0] / 2, lens_c[1] + post_r0, plate_t - 0.01])
            cube([key_post[0], key_post[1], key_post_h + 0.01]);
}

// Four posts for the solder board, with M2 pilot holes from the top.
module pcb_posts() {
    for (p = pcb_posts_xy)
        translate([p[0], p[1], plate_t - 0.01])
            difference() {
                cylinder(d = post_d, h = pcb_z - plate_t + 0.01);
                translate([0, 0, pcb_z - plate_t - screw_len]) cylinder(d = screw_d, h = screw_len + 0.1, $fn = 24);
            }
}

// Power switch openings in the short wall at x = 0: the lever slot (long side
// along the travel, which runs along the wall) and the two ear screw holes.
module switch_cuts() {
    translate([-0.01, sw_y - sw_slot[0] / 2, sw_z - sw_slot[1] / 2])
        cube([case_wall + 0.02, sw_slot[0], sw_slot[1]]);
    for (s = [-1, 1])
        translate([-0.01, sw_y + s * sw_ear_pitch / 2, sw_z]) rotate([0, 90, 0])
            cylinder(d = sw_hole_d, h = case_wall + 0.02, $fn = 24);
}

// Shutter holder: a block from the plate up to the pocket's top (open
// towards the back, so the switch drops in and its legs come out there), a
// floor under the switch base and crush ribs on the side walls.
module shutter_holder() {
    p = sh_pocket;
    difference() {
        translate([sh_box[0][0], sh_box[0][1], plate_t - 0.01])
            cube([sh_box[1][0] - sh_box[0][0], sh_box[1][1] - sh_box[0][1], sh_z + p / 2 - plate_t + 0.01]);
        translate([sh_x - p / 2, sh_base_y, sh_z - p / 2]) cube([p, sh_body_h + 0.1, p + 1]);
    }
    for (s = [-1, 1], dz = [-1.5, 1.5])
        intersection() {
            translate([sh_x + s * p / 2, sh_base_y, sh_z + dz]) rotate([-90, 0, 0]) cylinder(r = sh_rib, h = sh_body_h, $fn = 12);
            translate([sh_x - p / 2, sh_base_y, sh_z - p / 2]) cube([p, sh_body_h, p]);
        }
}

// Pad under the top wall around the encoder's bushing (the body bears on it),
// standing on the plate so it prints without overhangs.
module encoder_pad() {
    translate([enc_x - ky_pad_w / 2, ky_top, plate_t - 0.01])
        cube([ky_pad_w, ky_pad + 0.01, enc_z + ky_pad_w / 2 - plate_t]);
}

// Holes in the top wall: the encoder's bushing and the shutter cap.
module top_cuts() {
    translate([enc_x, ky_top - 0.01, enc_z]) rotate([-90, 0, 0]) cylinder(d = ec_bush_d, h = case_wall + ky_pad + 0.02, $fn = 48);
    translate([sh_x, top_in - 0.01, sh_z]) rotate([-90, 0, 0]) cylinder(d = cap_hole_d, h = case_wall + 0.02, $fn = 64);
}

module front() {
    difference() {
        union() {
            intersection() {
                union() {
                    shell(); board_corners(); key_posts(); pcb_posts(); case_bosses();
                    ribs(bat_ribs); ribs(ds_ribs); tp_pocket(); shutter_holder(); encoder_pad();
                }
                case_body(depth);
            }
            lugs();
            shutter_collar();
        }
        translate([lens_c[0], lens_c[1], -0.01]) cylinder(r = ring_r + fit, h = plate_t + 0.02);
        switch_cuts();
        tp_port_cut();
        top_cuts();
        face_details();
    }
}

/* ---------------- Styling ---------------- */
// The knurled panel's outline: the lower front, round the lens.
module panel2d() difference() {
    translate([panel_margin, panel_margin]) offset(r = panel_margin) offset(delta = -panel_margin)
        square([case_outer[0] - 2 * panel_margin, panel_y1 - panel_margin]);
    translate([lens_c[0], lens_c[1]]) circle(r = lens_clear, $fn = 128);
}

// Everything cut into the front face: the knurled panel, the
// viewfinder window and the name (mirrored: it is read from the front).
module face_details() {
    case_knurled_panel() panel2d();
    translate([lens_c[0] + finder_pos[0], finder_pos[1], 0]) {
        translate([0, 0, -0.01]) linear_extrude(finder_size[2] + 0.01) offset(r = 2) square([finder_size[0] - 4, finder_size[1] - 4], center = true);
        translate([0, 0, -0.01]) linear_extrude(finder_win[2] + 0.01) offset(r = 1) square([finder_win[0] - 2, finder_win[1] - 2], center = true);
    }
    translate([case_outer[0] - 12, panel_y1 + 6.5, -0.01]) mirror([1, 0, 0])
        linear_extrude(name_depth + 0.01) text(name_text, size = name_size, font = "Liberation Sans:style=Bold", spacing = 1.15);
}

// Strap lug on each side wall: a fin with a hole for a split ring, its
// underside at 45 degrees towards the front.
module lugs() {
    zc = depth / 2;
    r  = lug_hole / 2 + 1.2;          // material round the hole
    hx = lug[0] - r;                  // hole centre, out from the wall
    for (s = [0, 1]) translate([s * case_outer[0], lug_y, 0]) mirror([s, 0, 0]) mirror([1, 0, 0])
        difference() {
            rotate([90, 0, 0]) linear_extrude(lug[1], center = true) hull() {
                translate([-0.5, zc - lug[2] / 2 - hx]) square([0.5, lug[2] + hx]);
                translate([hx, zc]) circle(r = r, $fn = 48);
            }
            translate([hx, 0, zc]) rotate([90, 0, 0]) cylinder(d = lug_hole, h = lug[1] + 1, center = true, $fn = 32);
        }
}

// Collar round the shutter button, on the top.
module shutter_collar() {
    translate([sh_x, case_outer[1] - 0.01, sh_z]) rotate([-90, 0, 0]) difference() {
        cylinder(d = sh_collar[0], h = sh_collar[1] + 0.01, $fn = 64);
        translate([0, 0, -1]) cylinder(d = cap_hole_d + 0.8, h = sh_collar[1] + 2, $fn = 64);
    }
}

// Lens trim ring, as printed (top down) and as glued on: a knurled band and a
// taller inner lip, round the lens mount's ring.
module trim() difference() {
    union() {
        cylinder(d = trim_d, h = trim_h[0], $fn = 128);
        cylinder(d = trim_lip_d, h = trim_h[1], $fn = 128);
    }
    for (i = [0 : trim_notches - 1]) rotate(i * 360 / trim_notches)
        translate([trim_d / 2, 0, -1]) cylinder(d = 1.1, h = trim_h[0] + 2, $fn = 8);
    translate([0, 0, -1]) cylinder(d = 2 * (ring_r + fit), h = trim_h[1] + 2, $fn = 128);
}

module trim_placed() {
    translate([lens_c[0], lens_c[1], 0]) mirror([0, 0, 1]) trim();
}

// Shutter cap, as printed: flange on the bed, then the round button.
// The cap, upright: z = 0 is the disc's top face (its underside bears there).
module shutter_cap() {
    h = cap_len - cap_flange[1];
    cylinder(d = cap_d, h = h - 0.6, $fn = 64);
    translate([0, 0, h - 0.6]) cylinder(d1 = cap_d, d2 = cap_d - 1.2, h = 0.6, $fn = 64);
    for (s = [-1, 1]) translate([s * cap_pin_r, 0, -cap_pin[1]]) cylinder(d = cap_pin[0], h = cap_pin[1] + 0.01, $fn = 24);
}

// The disc (the cap's flange inside), z = 0 its underside, on the plunger.
module shutter_disc() difference() {
    cylinder(d = cap_flange[0], h = cap_flange[1], $fn = 64);
    for (s = [-1, 1]) translate([s * cap_pin_r, 0, -0.01]) cylinder(d = cap_pin[0] + cap_pin_fit, h = cap_flange[1] + 0.02, $fn = 24);
}

module shutter_cap_placed() {
    translate([sh_x, sh_tip_y, sh_z]) rotate([-90, 0, 0]) {
        shutter_disc();
        translate([0, 0, cap_flange[1]]) shutter_cap();
    }
}

// Encoder knob, upright (z = 0 its underside): knurled, a skirt that hides
// the nut and the bushing, and a D bore for the shaft. Prints top down.
module knob() {
    r = knob_d / 2;
    bore_r = (ec_shaft[0] + knob_bore_fit) / 2;
    flat = ec_shaft[1] + knob_flat_fit - bore_r;   // flat's distance from the axis
    difference() {
        union() {
            cylinder(r = r, h = knob_h - 0.8, $fn = 96);
            translate([0, 0, knob_h - 0.8]) cylinder(r1 = r, r2 = r - 0.8, h = 0.8, $fn = 96);
        }
        for (i = [0 : knob_grooves - 1]) rotate(i * 360 / knob_grooves)
            translate([r, 0, 1.5]) cylinder(d = 1.2, h = knob_h, $fn = 12);
        translate([0, 0, -0.01]) cylinder(d = knob_skirt_id, h = knob_cav + 0.01, $fn = 64);
        intersection() {
            translate([0, 0, knob_cav - 0.01]) cylinder(r = bore_r, h = knob_h - knob_skin - knob_cav + 0.01, $fn = 48);
            translate([-bore_r - 1, -bore_r - 1, knob_cav - 0.1]) cube([bore_r + 1 + flat, 2 * bore_r + 2, knob_h]);
        }
    }
}

module knob_placed() {
    translate([enc_x, knob_y0, enc_z]) rotate([-90, 0, 0]) knob();
}

// Solder board with its screw holes (preview only).
module pcb_board_preview() {
    difference() {
        translate([pcb_x0, pcb_y0, pcb_z]) cube([pcb_board[0], pcb_board[1], pcb_board_t]);
        for (p = pcb_posts_xy)
            translate([p[0], p[1], pcb_z - 0.1]) cylinder(d = 2.2, h = pcb_board_t + 0.2, $fn = 24);
    }
}

/* ---------------- Lens mount ---------------- */
// Radial profile (r, z) of the mount, ring face at z = 0: chamfered bore
// (widening at step_z for the barrel's base ring), V-grooves across the face,
// outer chamfer, the plug through the plate and the 45-degree collar. Every
// surface is flat or at 45 degrees, so it prints face down without supports.
function ring_profile() =
    let(r_in  = bore_r + bore_chamfer + 1.0,
        r_out = ring_r - ring_chamfer - 1.2,
        pitch = (r_out - r_in) / grooves,
        g = [for (i = [0 : grooves - 1]) let(rc = r_in + (i + 0.5) * pitch) each
               [[rc - groove_d, 0], [rc, groove_d], [rc + groove_d, 0]]])
    concat(
        [[hole_r, mount_z], [hole_r, step_z], [bore_r, step_z], [bore_r, bore_chamfer],
         [bore_r + bore_chamfer, 0]],
        g,
        // The collar starts at the hole radius so it seats right at the plate
        // back and the ring stands exactly ring_proud out.
        [[ring_r - ring_chamfer, 0], [ring_r, ring_chamfer], [ring_r, plug_h],
         [ring_r + fit, plug_h], [ring_r + fit + collar, mount_z]]);

// Three walls around the module envelope on the back of the mount: sides and
// top (USB-C end); the bottom stays open for the flex cable.
module module_pocket() {
    e = mod_env;
    translate([-e[0] / 2, -e[1] / 2, mount_z - 0.01]) {
        translate([-pocket_t, 0, 0]) cube([pocket_t, e[1] + pocket_t, pocket_h + 0.01]);
        translate([e[0], 0, 0]) cube([pocket_t, e[1] + pocket_t, pocket_h + 0.01]);
        translate([-pocket_t, e[1], 0]) cube([e[0] + 2 * pocket_t, pocket_t, pocket_h + 0.01]);
    }
}

// Key fin on top of the mount (towards +Y, the USB-C end). Its profile in
// the radial plane: underside along the collar's 45-degree line, flat top;
// the inner end is buried in the collar.
module key_fin() {
    rotate([90, 0, 90]) linear_extrude(key_w, center = true)
        polygon([[key_r0, plug_h], [key_r1, key_top], [ring_r - 1, key_top], [ring_r - 1, plug_h + 1]]);
}

// Two clip walls on the back of the mount, along the board's long edges near
// the camera end, with barbs over the main board's back face.
module mount_clips() {
    catch_z = mount_z + stack_h + clip_zfit;
    h = catch_z + clip_ramp - mount_z;
    len = clip_v[1] - clip_v[0];
    xl = board_rel[0] - side_fit;                // left board edge (with play)
    xr = board_rel[0] + board[0] + side_fit;     // right board edge
    translate([0, clip_v[0], 0]) {
        translate([xl - clip_t, 0, mount_z - 0.01]) cube([clip_t, len, h + 0.01]);
        translate([xl, 0, catch_z]) barb(len);
        translate([xr, 0, mount_z - 0.01]) cube([clip_t, len, h + 0.01]);
        translate([xr, 0, catch_z]) mirror([1, 0, 0]) barb(len);
    }
}

module mount() {
    rotate_extrude($fn = 180) polygon(ring_profile());
    module_pocket();
    key_fin();
    mount_clips();
}

/* ---------------- Output ---------------- */
if (part == "front") front();
else if (part == "mount") mount();
else if (part == "cap") translate([0, 0, cap_len - cap_flange[1]]) mirror([0, 0, 1]) shutter_cap();   // top down, as printed
else if (part == "disc") shutter_disc();
else if (part == "knob") translate([0, 0, knob_h]) mirror([0, 0, 1]) knob();   // top down, as printed
else if (part == "trim") translate([0, 0, trim_h[1]]) mirror([0, 0, 1]) trim();   // top down, as printed
else if (part == "assembly") {
    front();
    color("crimson") shutter_cap_placed();
    color("silver") knob_placed();
    color("dimgray") trim_placed();
    // Mount in the hole, its ring standing ring_proud out of the front.
    color("dimgray") translate([lens_c[0], lens_c[1], -ring_proud]) mount();
}
else if (part == "layout") {
    // Where everything goes (preview only): the parts lie on the plate, the
    // solder board sits on its posts above them. Module sizes: models/README.md.
    color("gold") front();
    color("dimgray") translate([lens_c[0], lens_c[1], -ring_proud]) mount();
    color("crimson") shutter_cap_placed();
    color("silver") knob_placed();
    // Shutter switch, legs towards the back
    color("black") {
        translate([sh_x - sh_body / 2, sh_base_y, sh_z - sh_body / 2]) cube([sh_body, sh_body_h, sh_body]);
        translate([sh_x, sh_base_y + sh_body_h, sh_z]) rotate([-90, 0, 0]) cylinder(d = 3.5, h = sh_total_h - sh_body_h);
        for (s = [-1, 1]) translate([sh_x + s * 2.25 - 0.35, sh_base_y + 0.5, sh_z + sh_body / 2]) cube([0.7, 0.5, 4.5]);
    }
    // KY-040: PCB, body, bushing and shaft
    color("purple") {
        translate([ky_box[0][0], ky_y0 + ky_under, ky_box[0][2]]) cube([ky_pcb[0], ky_t, ky_pcb[1]]);
        translate([enc_x - 6.8, ky_y0 + ky_under + ky_t, enc_z - 6.8]) cube([13.6, ky_body_h, 13.6]);
        translate([enc_x, ky_top, enc_z]) rotate([-90, 0, 0]) cylinder(d = 7, h = ec_bush_l);
        translate([enc_x, ky_top, enc_z]) rotate([-90, 0, 0]) cylinder(d = ec_shaft[0], h = ec_bush_l + ec_shaft_cut);
    }
    // XIAO stack (main board back face at board_back_z)
    color("royalblue") translate([lens_c[0] + board_rel[0], lens_c[1] + board_rel[1], mount_z - ring_proud])
        cube([board[0], board[1], board_back_z - (mount_z - ring_proud)]);
    // Battery 103450 (with its protection board), right of the lens
    color("orange") translate([bat_x0, bat_y0, plate_t]) cube(bat_size);
    // DS3231 module (on its coin holder), bottom, between the charger and the lens
    color("steelblue") translate([ds_x0, ds_y0, plate_t]) cube(ds_size);
    // TP4056 charger on its rails, bottom left, USB-C in the switch's wall opening
    color("darkcyan") translate([tp_x0, tp_y0, tp_board_z]) cube([tp_size[0], tp_size[1], tp_pcb_t + 3.2]);
    // Power switch: ear plate on the wall, body and lugs inwards, lever in the slot
    color("black") {
        translate([case_wall, sw_y - sw_ear_len / 2, sw_z - 2.2]) cube([0.5, sw_ear_len, 4.4]);
        translate([case_wall + 0.5, sw_y - sw_body[0] / 2, sw_z - sw_body[1] / 2]) cube([sw_depth - 0.5, sw_body[0], sw_body[1]]);
        translate([-1.5, sw_y - sw_window[0] / 2, sw_z - sw_window[1] / 2]) cube([case_wall + 1.5, 3.0, sw_window[1] - 0.4]);  // lever at one end
    }
    // Solder board
    color("green", 0.55) pcb_board_preview();
    // Display pin header (right end)
    color("red", 0.6) translate([tft_hdr_x - 1.27, (case_outer[1] - 33.02) / 2 - 1.27, depth - 8.38]) cube([2.54, 35.56, 8.38]);
}
