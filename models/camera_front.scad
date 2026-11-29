// Camera front for the XIAO ESP32-S3 Sense: the counterpart of the display
// bezel (tft35_bezel.scad). Same outline and wall (case_common.scad), so the
// two parts meet rim to rim: bezel at the back, this part at the front.
//
// The XIAO stack lies parallel to the front plate, camera side forward, with
// its long side vertical and the USB-C end up. The camera module rests on top
// of the USB-C connector, so the lens is near that end of the board, not at
// its centre. The module's square body bears against the back of the front
// plate, located by a three-sided pocket (open at the bottom, where the flex
// cable leaves); only the round lens barrel goes through the hole. Two L
// corners locate the bottom end of the board. There are no ledges under the
// board: the two corners at the USB-C end hold the BOOT and RESET buttons.
//
// A separate lens trim (part = "lens") imitates a retro film-camera lens: a
// knurled outer ring and a stepped black cone that narrows to the camera
// hole. It is separate because it stands out of the front, so the front can
// still print face down; it also lets you print it in another colour. It
// sits in a shallow round seat in the front plate (glue it).
//
// XIAO and camera dimensions come from Seeed's official 3D model
// (seeed-studio-xiao-esp32s3-sense-3d_model.zip, 2023, OV2640 module); see
// models/README.md for every value and how it was taken.
//
// Coordinates: Z = 0 is the front face; the front prints face down, the lens
// trim prints back down. lens_pos and lens_off are given as seen from the
// front of the camera; the model is mirrored in X accordingly.
//
// Export each part:
//   openscad -o camera_front.stl camera_front.scad
//   openscad -D 'part="lens"' -o camera_lens.stl camera_front.scad

include <case_common.scad>

part = "front";  // "front", "lens" or "assembly" (preview only)

/* ---------------- XIAO Sense (Seeed 3D model) ---------------- */
// Outline of both boards, W x H. H runs from the expansion board's bottom
// edge (it overhangs the main board by 0.8) to the main board's USB-C end.
board        = [17.78, 21.755];
// Lens centre from the bottom-left corner of that outline, seen from the
// camera side: 3.53 in from the USB-C end, 0.64 left of the centre line
// (towards the U.FL antenna connector side).
lens_off     = [8.251, 18.223];
lens_d       = 7.85;           // widest part of the lens barrel (its base ring)
barrel_h     = 3.66;           // lens barrel height above the module body
module_body  = [8.0, 8.0];     // square module body, centred on the lens
body_h       = 2.10;           // module body height
module_pcb   = [12.0, 8.0];    // module board under the body (wider across)
stack_h      = 10.30;          // module top face to the main board's back face

/* ---------------- Front ---------------- */
depth        = 25.0;  // total depth of this part (plate + wall)
plate_t      = 2.0;   // front plate thickness
fit          = 0.3;   // clearance around the board, the module, the lens and the trim
lens_pos     = case_outer / 2;  // lens centre seen from the front (default: centred)

/* ---------------- Module pocket and board corners ---------------- */
pocket_t     = 1.2;   // module pocket wall thickness
pocket_h     = 2.5;   // module pocket wall height (body + part of its board)
corner_t     = 1.6;   // L wall thickness
corner_arm   = 4.0;   // L arm length along each board edge

/* ---------------- Lens trim ---------------- */
trim_d       = 34.0;  // outer diameter
trim_h       = 7.0;   // how far it stands out of the front
trim_ring_w  = 3.5;   // width of the flat top of the knurled outer ring
trim_step    = 1.0;   // drop from the outer ring to the stepped cone
trim_lip     = 1.0;   // flat band between the drop and the first step
trim_steps   = 7;     // concentric steps of the cone
trim_floor   = 1.0;   // straight bore at the bottom of the cone
trim_chamfer = 0.6;   // chamfer on the outer top edge
knurl_n      = 120;   // knurl ridges around the outer ring
knurl_d      = 0.4;   // knurl depth
trim_seat    = 0.8;   // depth of the seat in the front plate

$fn = 96;

/* ---------------- Derived ---------------- */
hole_d   = lens_d + 2 * fit;
// The module top bears on the plate back, so the barrel stands out of the
// front face by this much (inside the lens trim).
lens_protrude = barrel_h - plate_t;
echo(str("Lens stands out of the front face: ", lens_protrude, " mm"));
board_back_z  = plate_t + stack_h;  // the board's back face
// Lens centre in model coordinates (X mirrored: the part is seen from Z-).
lens_c   = [case_outer[0] - lens_pos[0], lens_pos[1]];
// Board outline corner in model coordinates (its X mirrored too).
board_o  = [lens_c[0] - (board[0] - lens_off[0]), lens_c[1] - lens_off[1]];
pocket   = board + [2 * fit, 2 * fit];
pocket_o = board_o - [fit, fit];
// Module envelope (body and its wider board), centred on the lens.
mod_env  = [max(module_body[0], module_pcb[0]), max(module_body[1], module_pcb[1])]
           + [2 * fit, 2 * fit];

// Trim profile radii and the cone it leaves for the camera's field of view.
trim_r   = trim_d / 2;
trim_r1  = trim_r - trim_ring_w;        // inner edge of the outer ring
trim_r2  = trim_r1 - trim_lip;          // top of the stepped cone
trim_r0  = hole_d / 2;                  // bore = the plate hole
cone_z0  = trim_floor;
cone_z1  = trim_h - trim_step;
// Half-angle of the cone; the OV2640 lens sees ~33 deg off axis (66 deg FOV),
// so keep this well above that or the corners of the image go dark.
cone_half_angle = atan((trim_r2 - trim_r0) / (cone_z1 - cone_z0));
echo(str("Lens trim cone half-angle: ", cone_half_angle, " deg"));

assert(board_back_z < depth, "depth too small for the XIAO stack");
assert(lens_protrude < trim_h - trim_floor, "the lens would stand out of the trim");
assert(trim_seat < plate_t - 0.6, "trim_seat leaves the plate too thin");
assert(trim_r2 > trim_r0 + 1, "lens trim too small for the lens hole");
assert(cone_half_angle > 40, "lens trim cone too steep: it would darken the image corners");

/* ---------------- Front ---------------- */
module shell() {
    difference() {
        cube([case_outer[0], case_outer[1], depth]);
        translate([case_wall, case_wall, plate_t])
            cube([case_cavity[0], case_cavity[1], depth]);
    }
}

// Three walls around the module envelope: sides and top (USB-C end). The
// bottom stays open for the flex cable.
module module_pocket() {
    e = mod_env;
    translate([lens_c[0] - e[0] / 2, lens_c[1] - e[1] / 2, plate_t - 0.01]) {
        translate([-pocket_t, 0, 0]) cube([pocket_t, e[1] + pocket_t, pocket_h + 0.01]);
        translate([e[0], 0, 0]) cube([pocket_t, e[1] + pocket_t, pocket_h + 0.01]);
        translate([-pocket_t, e[1], 0]) cube([e[0] + 2 * pocket_t, pocket_t, pocket_h + 0.01]);
    }
}

// L corner for the (-,-) corner of the board outline, as tall as the stack.
module corner() {
    h = board_back_z - plate_t;
    translate([0, 0, plate_t - 0.01]) {
        translate([-corner_t, -corner_t, 0]) cube([corner_arm + corner_t, corner_t, h]);
        translate([-corner_t, -corner_t, 0]) cube([corner_t, corner_arm + corner_t, h]);
    }
}

// Only the bottom end: at the USB-C end the module overhangs the board and
// its pocket locates that end instead.
module board_corners() {
    translate(pocket_o) {
        corner();
        translate([pocket[0], 0, 0]) mirror([1, 0, 0]) corner();
    }
}

module front() {
    difference() {
        union() { shell(); module_pocket(); board_corners(); }
        translate([lens_c[0], lens_c[1], -0.01]) {
            cylinder(d = hole_d, h = plate_t + 0.02);            // lens hole
            cylinder(d = trim_d + 2 * fit, h = trim_seat + 0.01); // trim seat
        }
    }
}

/* ---------------- Lens trim ---------------- */
// Radial profile (r, z), back face at z = 0, front at z = trim_h.
function trim_profile() =
    let(dr = (trim_r2 - trim_r0) / trim_steps,
        dz = (cone_z1 - cone_z0) / trim_steps,
        // Each step: a flat terrace (60 % of dr) then a slope down to the next.
        steps = [for (i = [0 : trim_steps - 1]) each [
                    [trim_r2 - i * dr,             cone_z1 - i * dz],
                    [trim_r2 - i * dr - 0.6 * dr,  cone_z1 - i * dz]]])
    concat(
        [[trim_r0, 0], [trim_r, 0],
         [trim_r, trim_h - trim_chamfer], [trim_r - trim_chamfer, trim_h],
         [trim_r1, trim_h], [trim_r1, cone_z1]],
        steps,
        [[trim_r0, cone_z0]]);

module knurl_outline() {
    pts = [for (i = [0 : 2 * knurl_n - 1])
             let(a = 180 * i / knurl_n, r = (i % 2 == 0) ? trim_r : trim_r - knurl_d)
             [r * cos(a), r * sin(a)]];
    polygon(pts);
}

module lens_trim() {
    intersection() {
        rotate_extrude($fn = 180) polygon(trim_profile());
        linear_extrude(trim_h + 0.01) knurl_outline();
    }
}

/* ---------------- Output ---------------- */
if (part == "front") front();
else if (part == "lens") lens_trim();
else if (part == "assembly") {
    front();
    // Trim in its seat, standing out of the front face (towards Z-).
    color("dimgray") translate([lens_c[0], lens_c[1], trim_seat]) mirror([0, 0, 1]) lens_trim();
}
