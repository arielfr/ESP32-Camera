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
// Export each part:
//   openscad -o camera_front.stl camera_front.scad
//   openscad -D 'part="mount"' -o camera_mount.stl camera_front.scad

include <case_common.scad>

part = "front";  // "front", "mount" or "assembly" (preview only)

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
module_pcb   = [12.0, 8.0];    // module board under the body (wider across)
stack_h      = 10.30;          // module top face to the main board's back face

/* ---------------- Front ---------------- */
depth        = 25.0;  // total depth of this part (plate + wall)
plate_t      = 2.0;   // front plate thickness
fit          = 0.3;   // clearance around the board, the module, the lens and the ring
lens_pos     = case_outer / 2;  // lens centre seen from the front (default: centred)
corner_t     = 1.6;   // L wall thickness
corner_arm   = 4.0;   // L arm length along each board edge

/* ---------------- Lens mount ---------------- */
ring_d       = 26.0;  // ring outer diameter (the front hole is this + 2 * fit)
ring_proud   = 1.0;   // how far the ring stands out of the front face
ring_chamfer = 0.6;   // 45-degree chamfer on the ring's outer front edge
collar       = 2.0;   // 45-degree collar behind the plate: radial overhang = height
grooves      = 4;     // concentric V-grooves on the ring face
groove_d     = 0.4;   // groove depth (45-degree walls)
bore_d       = 7.0;   // front bore (clears the barrel above its base ring)
bore_chamfer = 1.0;   // 45-degree chamfer where the bore meets the face
pocket_t     = 1.2;   // module pocket wall thickness
pocket_h     = 2.5;   // module pocket wall height (body + part of its board)

$fn = 96;

/* ---------------- Derived ---------------- */
ring_r   = ring_d / 2;
plug_h   = ring_proud + plate_t;        // the ring part that goes through the plate
mount_z  = plug_h + collar;             // back face of the mount = module top face
lens_tip = mount_z - barrel_h;          // lens tip, behind the ring face
base_top = mount_z - barrel[0][1];      // where the barrel's base ring ends
hole_r   = barrel[0][0] / 2 + fit;      // bore for the base ring
step_z   = base_top - 0.2;              // the bore narrows here
bore_r   = bore_d / 2;
echo(str("Lens tip behind the ring face: ", lens_tip, " mm"));

// Lens centre in model coordinates (X mirrored: the parts are seen from Z-).
lens_c    = [case_outer[0] - lens_pos[0], lens_pos[1]];
// Board outline corner relative to the lens, in model coordinates.
board_rel = [-(board[0] - lens_off[0]), -lens_off[1]];
// The board's back face in front coordinates (the mount's back is the module top).
board_back_z = mount_z - ring_proud + stack_h;
mod_env   = [max(module_body[0], module_pcb[0]), max(module_body[1], module_pcb[1])]
            + [2 * fit, 2 * fit];

assert(lens_tip > 0.3, "the lens would stand out of the ring");
assert(bore_r > barrel[1][0] / 2 + 0.15, "bore_d too small for the lens barrel");
assert(step_z > bore_chamfer + 0.4, "bore chamfer runs into the base ring bore");
assert(board_back_z < depth, "depth too small for the XIAO stack");

/* ---------------- Front ---------------- */
module shell() {
    difference() {
        cube([case_outer[0], case_outer[1], depth]);
        translate([case_wall, case_wall, plate_t])
            cube([case_cavity[0], case_cavity[1], depth]);
    }
}

// L corner for the (-,-) corner of the board outline, from the plate to the
// board's back face.
module corner() {
    h = board_back_z - plate_t;
    translate([0, 0, plate_t - 0.01]) {
        translate([-corner_t, -corner_t, 0]) cube([corner_arm + corner_t, corner_t, h]);
        translate([-corner_t, -corner_t, 0]) cube([corner_t, corner_arm + corner_t, h]);
    }
}

// Only the bottom end: at the USB-C end the module overhangs the board and
// the mount's pocket locates that end instead.
module board_corners() {
    o = lens_c + board_rel - [fit, fit];
    w = board[0] + 2 * fit;
    translate(o) {
        corner();
        translate([w, 0, 0]) mirror([1, 0, 0]) corner();
    }
}

module front() {
    difference() {
        union() { shell(); board_corners(); }
        translate([lens_c[0], lens_c[1], -0.01]) cylinder(r = ring_r + fit, h = plate_t + 0.02);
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

module mount() {
    rotate_extrude($fn = 180) polygon(ring_profile());
    module_pocket();
}

/* ---------------- Output ---------------- */
if (part == "front") front();
else if (part == "mount") mount();
else if (part == "assembly") {
    front();
    // Mount in the hole, its ring standing ring_proud out of the front.
    color("dimgray") translate([lens_c[0], lens_c[1], -ring_proud]) mount();
}
