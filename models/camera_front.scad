// Camera front for the XIAO ESP32-S3 Sense: the counterpart of the display
// bezel (tft35_bezel.scad). Same outline and wall (case_common.scad), so the
// two parts meet rim to rim: bezel at the back, this part at the front.
//
// Two parts, one in front of the other:
//  - front ("front"): the box with a plain round hole for the lens, and two L
//    corners that locate the bottom end of the XIAO.
//  - lens mount ("mount"): a low round lens ring (concentric grooves, the lens
//    slightly sunk in the middle) that goes into the hole from behind. A 45
//    degree conical collar behind the ring seats on the edge of the hole and
//    centres it; behind that, a three-sided pocket holds the camera module,
//    whose square body bears on the back of the mount. Only the round lens
//    barrel goes through. Glue it or let the closed case hold it.
//
// The XIAO stack lies parallel to the front, camera side forward, with its
// long side vertical and the USB-C end up: the camera module rests on top of
// the USB-C connector, so the lens is near that end of the board, not at its
// centre. There is nothing at the USB-C end corners: the BOOT and RESET
// buttons are there, and the module overhangs that edge.
//
// Both parts print face down without supports: the mount prints ring down,
// with the collar at 45 degrees and the pocket on top.
//
// XIAO and camera dimensions come from Seeed's official 3D model
// (seeed-studio-xiao-esp32s3-sense-3d_model.zip, 2023, OV2640 module); see
// models/README.md for every value and how it was taken.
//
// Coordinates: Z = 0 is the front face (of the box, and of the ring for the
// mount); positive Z goes into the camera. lens_pos and lens_off are given as
// seen from the front of the camera; the models are mirrored in X accordingly.
//
// Solder board: a 70 x 50 perfboard behind the XIAO, where every module is
// wired, on three posts in the middle column (one below the XIAO between its L
// corners, two above beside the key posts): the one area the battery, the RTC
// and the charger leave free (the board's own corner holes would land on them).
// It ends far from both short walls, so the display's pin header (centred on
// one short end, 8.38 into this part) never touches it, whichever way the
// display sits.
//
// Power switch: a panel-mount slide switch on the inside of the short wall
// on the charger's side (model X = 0), between the TP4056 and the DS3231, so
// charging port and switch are on one side. Its lever goes through a slot,
// its two ears are screwed to the wall (M2). It lies flat on the wall, below
// the solder board's level and short of its end, so it adds no thickness.
//
// Case screws: four M3 countersunk screws from the display side go through the
// bezel and the display PCB into heat-set inserts in four corner bosses here.
// The bosses hang from the walls just under the seam (above the battery) and
// their undersides rise at 45 degrees from the walls, so they print without
// supports. The rim has a rebate for the bezel's lip (case_common.scad).
//
// Holders: low ribs locate the battery and the DS3231 (fix them with foam
// double-sided tape; never squeeze a LiPo). The TP4056 gets a pocket that
// takes the push and pull of the charging plug: its USB-C against the wall
// opening, a stop wall behind it, and two barbs over its board.
//
// Shutter: a 6 x 6 tactile switch in a hump on the top wall, at the right
// end seen from the back (the display side), where the right index finger
// falls. Inside, the battery reaches the top wall and nothing could hold the
// switch, so it sits outside, in a pocket through the wall into the hump. It
// goes in from inside, plunger up, legs bent 90 degrees towards its base
// (into the case) through a notch on the lens side; crush ribs hold it. A
// printed cap (part "cap") sits in the pocket over the plunger; its stem goes
// through the hump's roof. The hump's lens side is at 45 degrees, so the
// front still prints face down without supports.
//
// Export each part:
//   openscad -o camera_front.stl camera_front.scad
//   openscad -D 'part="mount"' -o camera_mount.stl camera_front.scad
//   openscad -D 'part="cap"' -o shutter_cap.stl camera_front.scad

include <case_common.scad>

part = "front";  // "front", "mount", "cap", "assembly" or "layout" (previews only)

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
// Display pin header: 14 pins on one short end of the display PCB, 2.00 from
// its edge, 8.38 behind the PCB back (MSP3520 drawing). The board has to stay
// clear of that end on both sides.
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
insert_len    = 4.0;   // insert length; the hole is 1 deeper (M3x12 screws reach 4.3 in)
case_boss_d   = 8.0;   // boss diameter around the insert
case_boss_z0  = 13.5;  // where the bosses' 45-degree undersides meet the walls: above the battery

/* ---------------- Holders ---------------- */
rib_t        = 1.2;   // holder rib thickness
// Battery 103450 lying on the plate against the wall opposite the switch,
// centred along it. 54 x 34 x 10.9 until its width is measured (the user got
// 29, the nominal cell is 34).
bat_size     = [34.0, 54.0, 10.9];
bat_fit      = 0.3;
bat_rib_h    = 3.0;
bat_rib_len  = 10.0;  // L ribs at the battery's inner corners
// TP4056 USB-C charger: USB-C end against the switch's wall (model X = 0),
// on two rails that clear the bottom of the board (the connector's shell tabs).
tp_size      = [30.0, 17.0];  // with the USB-C sticking out (measured by the user) x width
tp_pcb_t     = 1.6;           // board thickness (estimated: measure)
tp_rail_h    = 1.0;
tp_fit       = 0.3;
// The USB-C's centre above the board's top face: half of a top-mount
// receptacle (3.2 tall). Estimated: measure.
tp_port_z    = 1.6;
tp_port      = [10.0, 4.6];   // wall opening: the plug's metal shell (8.4 x 2.6) plus play
tp_barb_len  = 6.0;           // barbs at the middle of the long sides
tp_stop_t    = 1.6;           // stop wall behind the board
// DS3231 module (ZS-042) in the corner above the charger, against the top
// wall, clear of the switch's screws and nuts. Its back has the CR2032 holder,
// so it sits on that; 8 total height is an estimate (measure).
ds_size      = [38.0, 22.0, 8.0];
ds_fit       = 0.3;
ds_x0        = 4.5;           // board's left edge (switch nuts reach x = 4.1)
ds_rib_top   = 6.0;           // rib height above the plate (reaches its board edge)

/* ---------------- Shutter ---------------- */
// 6 x 6 tactile switch with two legs out of one side (estimated: measure).
sh_body      = 6.0;    // body side
sh_body_h    = 3.5;    // body height without the plunger
sh_total_h   = 5.0;    // with the plunger
sh_from_right = 12.6;  // switch centre from the right edge, seen from the back
sh_z         = 18.0;   // switch centre depth (from the front face): above the battery
sh_fit       = 0.15;   // play around the body in the pocket
sh_rib       = 0.25;   // crush ribs on the pocket's side walls (hold the switch)
sh_leg_notch = [5.5, 1.2];  // notch for the bent legs: along the wall x depth
sh_wall      = 3.35;   // hump side walls around the pocket
sh_roof      = 1.2;    // hump roof over the cap's flange
cap_flange   = [6.0, 0.8];  // cap flange: square side x thickness (slides in the pocket)
cap_stem_d   = 4.5;    // cap stem through the roof (hole + 0.5)
cap_proud    = 1.5;    // how far the cap stands out of the hump
cap_gap      = 0.4;    // flange to roof: more than the switch's travel (0.25)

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
pcb_x0 = (case_outer[0] - pcb_board[0]) / 2;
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
assert(pcb_z > plate_t + 10.9 + 0.5, "solder board would press on the battery (10.9 max)");
assert(pcb_z + pcb_board_t < depth - tft_back_parts - 2.5, "no room between the solder board and the display back");
assert(case_wall + case_fit + 2.00 + 1.27 + hdr_keepout < pcb_x0, "solder board would reach the display pin header");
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

// Case screw bosses
// The insert hole bottom has to stay above the 45-degree underside under it.
for (h = case_holes) let(d = [min(h[0], case_outer[0] - h[0]), min(h[1], case_outer[1] - h[1])] - [case_wall, case_wall])
    assert(depth - insert_len - 1.0 > case_boss_z0 + min(d) + insert_hole_d / 2 + 0.8,
           "case screw insert hole breaks through the boss's underside");
assert(case_boss_z0 > plate_t + bat_size[2] + 0.5, "case screw bosses come down onto the battery");
assert(case_wall - case_lip_t - case_lip_fit >= 0.8, "rim too thin inside the lip rebate");

// Holders. Nothing on the plate may reach the lens mount (collar and back disk).
collar_keep = mount_back_r + 0.5;
function rect_dist(c, r) = norm([max(r[0][0] - c[0], 0, c[0] - r[1][0]), max(r[0][1] - c[1], 0, c[1] - r[1][1])]);
// Lowest y (above the lens) / highest x (left of it) a rib can reach at a given x / y.
function clear_y(x) = lens_c[1] + sqrt(max(0, collar_keep * collar_keep - pow(lens_c[0] - x, 2)));
function clear_x(y) = lens_c[0] - sqrt(max(0, collar_keep * collar_keep - pow(lens_c[1] - y, 2)));

bat_x0 = case_outer[0] - case_wall - bat_fit - bat_size[0];
bat_y0 = (case_outer[1] - bat_size[1]) / 2;
bat_y1 = bat_y0 + bat_size[1];
bat_end = bat_y0 - bat_fit - case_wall;   // room between a battery end and the wall
bat_ribs = [
    // L ribs at the inner corners: along the inner side, and pads on the walls at the ends
    [[bat_x0 - bat_fit - rib_t, bat_y0 - bat_fit], [bat_x0 - bat_fit, bat_y0 + bat_rib_len], plate_t + bat_rib_h],
    [[bat_x0 - bat_fit - rib_t, bat_y1 - bat_rib_len], [bat_x0 - bat_fit, bat_y1 + bat_fit], plate_t + bat_rib_h],
    if (bat_end >= 0.8) each [
        [[bat_x0 - bat_fit - rib_t, case_wall - 0.01], [bat_x0 + bat_rib_len, bat_y0 - bat_fit], plate_t + bat_rib_h],
        [[bat_x0 - bat_fit - rib_t, bat_y1 + bat_fit], [bat_x0 + bat_rib_len, case_outer[1] - case_wall + 0.01], plate_t + bat_rib_h],
    ],
];
if (bat_x0 < lens_c[0] + collar_keep - 0.5)
    echo(str("WARNING: the battery overlaps the lens mount's collar by ", lens_c[0] + mount_back_r - bat_x0,
             " mm (at its middle, 2 mm off the plate): measure its width"));

tp_x0 = case_wall + 0.2;          // the USB-C's face 0.2 off the wall
tp_y0 = case_wall + tp_fit;
tp_y1 = tp_y0 + tp_size[1];
tp_board_z = plate_t + tp_rail_h;
tp_stop_x = tp_x0 + tp_size[0] + tp_fit;
tp_ribs = [
    // Stop wall behind the board, taking the plug's push
    [[tp_stop_x, case_wall - 0.01], [tp_stop_x + tp_stop_t, tp_y1 + tp_fit + rib_t], tp_board_z + tp_pcb_t + 1.0],
    // Inner side rib, carrying a barb
    [[tp_x0 + 3, tp_y1 + tp_fit], [tp_stop_x + 0.01, tp_y1 + tp_fit + rib_t], tp_board_z + tp_pcb_t + clip_zfit + clip_ramp],
];

ds_y0 = case_outer[1] - case_wall - ds_fit - ds_size[1];
ds_x1 = ds_x0 + ds_size[0];
sw_body_x1 = case_wall + sw_depth;          // the switch body and lugs end here
sw_body_y1 = sw_y + sw_body[0] / 2;
sw_nut_y1  = sw_y + sw_ear_pitch / 2 + 2.5;  // M2 nut on the top ear screw
ds_ribs = [
    // Left: above the switch's top nut
    [[ds_x0 - ds_fit - rib_t, sw_nut_y1], [ds_x0 - ds_fit, case_outer[1] - case_wall + 0.01], plate_t + ds_rib_top],
    // Bottom: past the switch body, short of the lens mount
    [[sw_body_x1 + 1, ds_y0 - ds_fit - rib_t], [min(ds_x1, clear_x(ds_y0 - ds_fit - rib_t)), ds_y0 - ds_fit], plate_t + ds_rib_top],
    // Right: above the lens mount
    [[ds_x1 + ds_fit, max(ds_y0, clear_y(ds_x1 + ds_fit + rib_t))], [ds_x1 + ds_fit + rib_t, case_outer[1] - case_wall + 0.01], plate_t + ds_rib_top],
];

for (r = concat(bat_ribs, tp_ribs, ds_ribs))
    assert(rect_dist(lens_c, r) > mount_back_r + 0.3, str("holder rib hits the lens mount: ", r));
// The board passes the top ear's nut (on the 0.5 ear plate, 1.6 thick); its left rib starts above it.
assert(ds_y0 > sw_nut_y1 || ds_x0 > case_wall + 0.5 + 1.6 + 0.3, "DS3231 hits the switch's nuts");
assert(ds_y0 - ds_fit - rib_t > sw_body_y1, "DS3231 bottom rib hits the switch body");
assert(ds_y0 - ds_fit - rib_t > tp_y1 + tp_fit + rib_t, "DS3231 runs into the charger pocket");
assert(tp_stop_x + tp_stop_t < corner_o - corner_t - 0.5, "charger pocket hits the XIAO's L corners");
assert(sw_y - sw_ear_len / 2 > tp_y1 + tp_fit + rib_t || sw_z - 2.2 > tp_board_z + tp_pcb_t + clip_zfit + clip_ramp,
       "charger pocket hits the switch's ears");
assert(tp_board_z + tp_pcb_t + tp_port_z - tp_port[1] / 2 > plate_t + 0.5, "USB-C opening runs into the front plate");
assert(ds_x1 + ds_fit + rib_t < key_span[0] - 0.5, "DS3231 right rib hits the key posts");

// Shutter: the switch's base on the inner face of the top wall, its body and
// the cap's flange in the pocket, the roof over them.
sh_x        = case_outer[0] - sh_from_right;
sh_pocket   = sh_body + 2 * sh_fit;
sh_base_y   = case_outer[1] - case_wall;
sh_plunger_y = sh_base_y + sh_total_h;               // plunger tip = cap flange bottom
sh_roof_y   = sh_plunger_y + cap_flange[1] + cap_gap;  // underside of the roof
sh_hump_top = sh_roof_y + sh_roof;
sh_hump_w   = sh_pocket + 2 * sh_wall;
sh_hump_z   = [sh_z - sh_pocket / 2 - sh_leg_notch[1] - 1.6, sh_z + sh_pocket / 2 + 1.6];
cap_len     = sh_hump_top + cap_proud - sh_plunger_y;
echo(str("Shutter hump stands ", sh_hump_top - case_outer[1], " mm out of the top; cap ", cap_proud, " more"));
assert(sh_pocket - 2 * sh_rib < sh_body, "shutter crush ribs do not grip the switch");
assert(cap_flange[0] < sh_pocket - 0.2, "cap flange does not slide in the pocket");
assert(cap_flange[0] > cap_stem_d + 0.5 + 0.6, "cap flange does not catch under the roof");
assert(sh_hump_z[1] < depth - case_lip_h - 0.2 - 0.5, "shutter hump runs into the bezel's lip");
// Inside the case only the bent legs come in, on the lens side of the pocket,
// clear of the battery (below), the solder board (left) and the screw boss (right).
sh_leg_z = sh_z - sh_pocket / 2 - sh_leg_notch[1];
assert(sh_leg_z > plate_t + bat_size[2] + 0.5, "shutter legs come down onto the battery");
assert(sh_x - sh_leg_notch[0] / 2 > pcb_x0 + pcb_board[0] + 0.5, "shutter legs hit the solder board");
assert(sh_x + sh_hump_w / 2 < case_outer[0] - 1, "shutter hump hangs past the side");
assert(sh_x + sh_leg_notch[0] / 2 < case_holes[3][0] - case_boss_d / 2 - 0.5, "shutter legs hit the corner screw boss");

/* ---------------- Front ---------------- */
module shell() {
    r = case_lip_t + case_lip_fit;
    difference() {
        cube([case_outer[0], case_outer[1], depth]);
        translate([case_wall, case_wall, plate_t])
            cube([case_cavity[0], case_cavity[1], depth]);
        // Rebate for the bezel's lip: the outer part of the rim.
        translate([0, 0, depth - case_lip_h - 0.2]) difference() {
            translate([-1, -1, 0]) cube([case_outer[0] + 2, case_outer[1] + 2, case_lip_h + 1]);
            translate([r, r, -0.5]) cube([case_outer[0] - 2 * r, case_outer[1] - 2 * r, case_lip_h + 2]);
        }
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

module case_bosses() {
    for (i = [0, 1], j = [0, 1]) {
        c = [i == 0 ? case_wall : case_outer[0] - case_wall, j == 0 ? case_wall : case_outer[1] - case_wall];
        hole = case_holes[i * 2 + j];
        translate([c[0], c[1], 0]) mirror([i, 0, 0]) mirror([0, j, 0])
            case_boss([abs(hole[0] - c[0]), abs(hole[1] - c[1])]);
    }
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
    translate([xm, case_wall, catch_z]) barb_x(tp_barb_len, tp_y0 - case_wall + clip_barb);
    translate([xm, tp_y1 + tp_fit, catch_z]) mirror([0, 1, 0]) barb_x(tp_barb_len);
}

module tp_port_cut() {
    zc = tp_board_z + tp_pcb_t + tp_port_z;
    yc = tp_y0 + tp_size[1] / 2;
    hull() for (s = [-1, 1])
        translate([-0.01, yc + s * (tp_port[0] - tp_port[1]) / 2, zc]) rotate([0, 90, 0])
            cylinder(d = tp_port[1], h = case_wall + 0.02, $fn = 32);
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

// Shutter hump on the outside of the top wall: a block around the pocket,
// with a 45-degree underside towards the front face.
module shutter_hump() {
    hull() {
        translate([sh_x - sh_hump_w / 2, case_outer[1] - 0.01, sh_hump_z[0]])
            cube([sh_hump_w, sh_hump_top - case_outer[1] + 0.01, sh_hump_z[1] - sh_hump_z[0]]);
        translate([sh_x - sh_hump_w / 2, case_outer[1] - 0.01, sh_hump_z[0] - (sh_hump_top - case_outer[1])])
            cube([sh_hump_w, 0.01, 0.01]);
    }
}

// Pocket from the inner face of the top wall up to the roof (switch, then the
// cap's flange), the stem hole through the roof and the notch for the legs.
module shutter_cuts() {
    p = sh_pocket;
    translate([sh_x - p / 2, sh_base_y - 0.01, sh_z - p / 2]) cube([p, sh_roof_y - sh_base_y + 0.01, p]);
    translate([sh_x, sh_roof_y - 0.01, sh_z]) rotate([-90, 0, 0]) cylinder(d = cap_stem_d + 0.5, h = sh_roof + 0.02, $fn = 48);
    translate([sh_x - sh_leg_notch[0] / 2, sh_base_y - 0.01, sh_z - p / 2 - sh_leg_notch[1]])
        cube([sh_leg_notch[0], 1.6, sh_leg_notch[1] + 0.01]);
}

// Crush ribs: two on each side wall (the ones along the wall), over the body only.
module shutter_ribs() {
    for (s = [-1, 1], dz = [-1.5, 1.5])
        translate([sh_x + s * sh_pocket / 2, sh_base_y, sh_z + dz]) rotate([-90, 0, 0])
            cylinder(r = sh_rib, h = sh_body_h, $fn = 12);
}

module front() {
    difference() {
        union() {
            shell(); board_corners(); key_posts(); pcb_posts(); case_bosses();
            ribs(bat_ribs); ribs(ds_ribs); tp_pocket(); shutter_hump();
        }
        translate([lens_c[0], lens_c[1], -0.01]) cylinder(r = ring_r + fit, h = plate_t + 0.02);
        switch_cuts();
        tp_port_cut();
        shutter_cuts();
    }
    intersection() {   // ribs only inside the pocket
        shutter_ribs();
        translate([sh_x - sh_pocket / 2, sh_base_y, sh_z - sh_pocket / 2]) cube([sh_pocket, sh_body_h, sh_pocket]);
    }
}

// Shutter cap, as printed: flange on the bed, stem up. Along +Y it goes
// flange (on the plunger) -> stem through the roof.
module shutter_cap() {
    translate([-cap_flange[0] / 2, -cap_flange[0] / 2, 0]) cube([cap_flange[0], cap_flange[0], cap_flange[1]]);
    cylinder(d = cap_stem_d, h = cap_len, $fn = 48);
}

// The cap in place in the case (previews).
module shutter_cap_placed() {
    translate([sh_x, sh_plunger_y, sh_z]) rotate([-90, 0, 0]) shutter_cap();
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
else if (part == "cap") shutter_cap();
else if (part == "assembly") {
    front();
    color("crimson") shutter_cap_placed();
    // Mount in the hole, its ring standing ring_proud out of the front.
    color("dimgray") translate([lens_c[0], lens_c[1], -ring_proud]) mount();
}
else if (part == "layout") {
    // Where everything goes (preview only): the parts lie on the plate, the
    // solder board sits on its posts above them. Module sizes: models/README.md.
    color("gold") front();
    color("dimgray") translate([lens_c[0], lens_c[1], -ring_proud]) mount();
    color("crimson") shutter_cap_placed();
    // Shutter switch with its legs bent into the case
    color("black") {
        translate([sh_x - sh_body / 2, sh_base_y, sh_z - sh_body / 2]) cube([sh_body, sh_body_h, sh_body]);
        translate([sh_x, sh_base_y + sh_body_h, sh_z]) rotate([-90, 0, 0]) cylinder(d = 3.5, h = sh_total_h - sh_body_h);
        for (s = [-1, 1]) translate([sh_x + s * 2.25 - 0.35, sh_base_y - 3.5, sh_z - sh_body / 2 - 0.8]) cube([0.7, 4.3, 0.5]);
    }
    // XIAO stack (main board back face at board_back_z)
    color("royalblue") translate([lens_c[0] + board_rel[0], lens_c[1] + board_rel[1], mount_z - ring_proud])
        cube([board[0], board[1], board_back_z - (mount_z - ring_proud)]);
    // Battery 103450 (with its protection board), right side
    color("orange") translate([bat_x0, bat_y0, plate_t]) cube(bat_size);
    // DS3231 module (on its coin holder), top left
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
    // Display pin header zone at both short ends (where it may come in)
    for (x = [case_wall + case_fit + 0.73, case_outer[0] - case_wall - case_fit - 3.27])
        color("red", 0.6) translate([x, (case_outer[1] - 33.02) / 2 - 1.27, depth - 8.38]) cube([2.54, 35.56, 8.38]);
}
