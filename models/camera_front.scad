// Camera front for the XIAO ESP32-S3 Sense: the counterpart of the display
// bezel (tft35_bezel.scad). Same outline and wall (case_common.scad), so the
// two parts meet rim to rim: bezel at the back, this part at the front.
//
// The XIAO stack lies parallel to the front plate, expansion board (camera
// side) facing forward. Four L-shaped corners locate the board and four
// ledges set how far it sits from the plate, so that only the lens barrel
// goes through the round hole.
//
// Seeed only publishes the overall size (21 x 17.8 x 15 with the expansion
// board). The lens diameter, its position on the board and its height are NOT
// published: measure your board and set the "XIAO Sense" block.
//
// Coordinates: Z = 0 is the front face; the part prints face down. lens_pos
// is given as seen from the front of the camera (from the left/bottom edge);
// the model is mirrored in X accordingly.

include <case_common.scad>

/* ---------------- XIAO Sense (measure!) ---------------- */
board        = [21.0, 17.8];   // XIAO outline (main and expansion board)
lens_d       = 8.0;            // lens barrel diameter
lens_off     = [10.5, 8.9];    // lens centre from the board corner (default: centred)
lens_h       = 4.0;            // lens top above the expansion board face

/* ---------------- Front ---------------- */
depth        = 25.0;  // total depth of this part (plate + wall)
plate_t      = 2.0;   // front plate thickness
fit          = 0.3;   // clearance around the board and the lens
lens_recess  = 0.5;   // lens top this far behind the front face (protects it)
hole_chamfer = 1.0;   // 45-degree chamfer on the front of the hole (no vignetting)
lens_pos     = case_outer / 2;  // lens centre seen from the front (default: centred)

/* ---------------- Board cradle ---------------- */
corner_t     = 1.6;   // L wall thickness
corner_arm   = 5.0;   // L arm length along each board edge
corner_extra = 4.0;   // how far the L walls rise above the board face
ledge        = 3.0;   // ledge (board rest) size under each board corner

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

assert(standoff >= 0, "lens_h too short for plate_t: the lens would stick out");
assert(board_z + corner_extra < depth, "depth too small for the board cradle");

/* ---------------- Model ---------------- */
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

module lens_hole() {
    translate([lens_c[0], lens_c[1], -0.01]) {
        cylinder(d = hole_d, h = plate_t + 0.02);
        cylinder(d1 = hole_d + 2 * hole_chamfer, d2 = hole_d, h = hole_chamfer);
    }
}

difference() {
    union() { shell(); cradle(); }
    lens_hole();
}
