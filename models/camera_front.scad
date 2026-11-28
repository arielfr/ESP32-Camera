// Camera front for the XIAO ESP32-S3 Sense: the counterpart of the display
// bezel (tft35_bezel.scad). Same outline and wall (case_common.scad), so the
// two parts meet rim to rim: bezel at the back, this part at the front.
//
// The XIAO stack lies parallel to the front plate, expansion board (camera
// side) facing forward. Four L-shaped corners locate the board and four
// ledges set how far it sits from the plate, so that only the lens barrel
// goes through the round hole.
//
// A separate lens trim (part = "lens") imitates a retro film-camera lens: a
// knurled outer ring and a stepped black cone that narrows to the camera
// hole. It is separate because it stands out of the front, so the front can
// still print face down; it also lets you print it in another colour. It
// sits in a shallow round seat in the front plate (glue it).
//
// Seeed only publishes the overall size (21 x 17.8 x 15 with the expansion
// board). The lens diameter, its position on the board and its height are NOT
// published: measure your board and set the "XIAO Sense" block.
//
// Coordinates: Z = 0 is the front face; the front prints face down, the lens
// trim prints back down. lens_pos is given as seen from the front of the
// camera (from the left/bottom edge); the model is mirrored in X accordingly.
//
// Export each part:
//   openscad -o camera_front.stl camera_front.scad
//   openscad -D 'part="lens"' -o camera_lens.stl camera_front.scad

include <case_common.scad>

part = "front";  // "front", "lens" or "assembly" (preview only)

/* ---------------- XIAO Sense (measure!) ---------------- */
board        = [21.0, 17.8];   // XIAO outline (main and expansion board)
lens_d       = 8.0;            // lens barrel diameter
lens_off     = [10.5, 8.9];    // lens centre from the board corner (default: centred)
lens_h       = 4.0;            // lens top above the expansion board face

/* ---------------- Front ---------------- */
depth        = 25.0;  // total depth of this part (plate + wall)
plate_t      = 2.0;   // front plate thickness
fit          = 0.3;   // clearance around the board, the lens and the trim
lens_recess  = 0.5;   // lens top this far behind the front face (protects it)
lens_pos     = case_outer / 2;  // lens centre seen from the front (default: centred)

/* ---------------- Board cradle ---------------- */
corner_t     = 1.6;   // L wall thickness
corner_arm   = 5.0;   // L arm length along each board edge
corner_extra = 4.0;   // how far the L walls rise above the board face
ledge        = 3.0;   // ledge (board rest) size under each board corner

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
// Board face (camera side) height so the lens top ends lens_recess behind the front.
standoff = lens_h + lens_recess - plate_t;
board_z  = plate_t + standoff;
hole_d   = lens_d + 2 * fit;
// Lens centre in model coordinates (X mirrored: the part is seen from Z-).
lens_c   = [case_outer[0] - lens_pos[0], lens_pos[1]];
// Board corner in model coordinates. The board is also seen mirrored, so its
// lens offset is mirrored in X too.
board_o  = [lens_c[0] - (board[0] - lens_off[0]), lens_c[1] - lens_off[1]];
pocket   = board + [2 * fit, 2 * fit];
pocket_o = board_o - [fit, fit];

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

assert(standoff >= 0, "lens_h too short for plate_t: the lens would stick out");
assert(board_z + corner_extra < depth, "depth too small for the board cradle");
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

// One L corner plus its ledge, built at the origin for the (-,-) corner of
// the pocket and mirrored into place.
module corner() {
    h = board_z + corner_extra - plate_t;
    translate([0, 0, plate_t - 0.01]) {
        // L walls just outside the pocket.
        translate([-corner_t, -corner_t, 0]) cube([corner_arm + corner_t, corner_t, h]);
        translate([-corner_t, -corner_t, 0]) cube([corner_t, corner_arm + corner_t, h]);
        // Ledge under the board corner.
        if (standoff > 0) cube([ledge, ledge, standoff + 0.01]);
    }
}

module cradle() {
    translate(pocket_o) {
        corner();
        translate([pocket[0], 0, 0]) mirror([1, 0, 0]) corner();
        translate([0, pocket[1], 0]) mirror([0, 1, 0]) corner();
        translate([pocket[0], pocket[1], 0]) mirror([1, 0, 0]) mirror([0, 1, 0]) corner();
    }
}

module front() {
    difference() {
        union() { shell(); cradle(); }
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
