// Back bezel for the 3.5" ILI9488 SPI module (MSP3520 / Hosyond style): the
// camera's back, as wide as the whole case (case_common.scad).
//
// A plate the size of the case with the display window in the middle and a
// blind band on each side; a perimeter wall that ends where the display PCB's
// back is (the seam with the camera front), and past it an outer lip that fits
// a rebate on the front's rim. The display PCB sits behind the plate on four
// bosses (one per mounting hole), located by the top and bottom walls and two
// end ribs, and is screwed from the back into M3 heat-set inserts in the
// bosses (M3 x 6). Four M3 countersunk case screws go from the face, through
// tubes in the blind bands, into inserts in the camera front.
//
// Dimensions come from the LCDWiki MSP3520 outline drawing (LCM OUTLINE V1.0,
// 2024-04-17). Clones vary a little: measure your module with calipers and
// adjust the "Module" block before printing.
//
// Coordinates: the case's (case_common.scad): X along the case, Y up, origin
// at the outline corner. Z = 0 is the bezel face; the part prints face down
// (face on the bed), so no supports are needed. The display's own features
// (window, glass, holes) are placed from its PCB corner (tft_x0, tft_y0).

include <case_common.scad>

/* ---------------- Module (MSP3520 drawing) ---------------- */
pcb          = tft_pcb;         // PCB outline (98 x 56.34, in case_common.scad)
pcb_t        = 1.60;            // PCB thickness
hole_off     = tft_hole_off;    // hole centre from the PCB corner (case_common.scad)
hole_pitch   = tft_hole_pitch;  // hole centre to centre
// Glass stack on the PCB front: tape 0.5 + LCD 2.5 + touch 1.2.
glass_stack  = 4.20;
// Glass outline (largest of LCD backlight / touch panel). The long side is
// 84.96 +-0.2 starting 6.54 mm from the non-header edge. The short side is
// cut off in the drawing; 55.0 covers it (it is centred on the PCB).
glass_x0     = 6.54;
glass_size   = [84.96, 55.00];
// Active area (what has pixels and must be touchable).
aa_x0        = 9.95;
aa_size      = [73.44, 48.96];

/* ---------------- Display screws: M3 heat-set inserts ---------------- */
// Typical M3 inserts: 4.6-5.0 mm OD -> 4.0-4.2 mm hole. Check your insert's
// datasheet; the hole is usually ~0.5 mm smaller than the insert OD.
insert_hole_d = 4.0;
insert_len    = 4.0;   // insert length (M3x4x5 -> 4; M3x5.7 -> 5.7)
boss_d        = 7.5;   // boss outer diameter (trimmed where it meets the glass)

/* ---------------- Case screws (M3 countersunk, case_common.scad) ---------------- */
tube_d        = 7.0;   // tube around each case screw, from the plate to the seam
end_rib_t     = 1.2;   // ribs at the display PCB's short ends (locate it along X)

/* ---------------- Bezel ---------------- */
plate_t       = 2.0;   // front plate thickness
wall_t        = case_wall;  // perimeter wall thickness (case_common.scad)
fit           = case_fit;   // clearance around the PCB and the glass
// Extra boss height over the glass stack so the PCB never presses the glass.
boss_gap      = 0.1;
// Window: active area plus this margin on each side.
window_margin = 0.5;
// 45-degree chamfer on the front of the window so a finger reaches the edge
// pixels (the touch area starts right at the active area).
window_chamfer = 1.5;

/* ---------------- Depth behind the display ---------------- */
// With the board wired, the display's header pins (8.4 past its PCB) touched the
// perfboard in the front. The walls and the case screw tubes go on this much
// past the display PCB's back before the seam, so the front stays as it is.
// 18, not 15: with it the case screws are a standard length (M3 x 30 = 12 + 18).
back_extra     = 18.0;
case_screw_len = 30;   // M3 countersunk length that matches back_extra (12 without it)

/* ---------------- Styling ---------------- */
// Knurled panels on the blind bands beside the display, below the smooth top
// band (the same line and knurl as the front: case_common.scad). The right
// one is where the thumb rests.
band_margin  = 4.0;    // panel inset from the outline (and its corner radius)
band_gap     = 6.0;    // smooth face between each panel and the window
screw_island = 5.0;    // smooth face round each case screw

$fn = 64;

/* ---------------- Derived ---------------- */
boss_h   = glass_stack + boss_gap;
pcb_back = plate_t + boss_h + pcb_t;   // display PCB's back
wall_h   = pcb_back + back_extra;      // the wall goes on past it to the seam
outer    = case_outer;
glass_y0 = (pcb[1] - glass_size[1]) / 2;
aa_y0    = (pcb[1] - aa_size[1]) / 2;
holes    = [for (i = [0, 1], j = [0, 1])
              [hole_off[0] + i * hole_pitch[0], hole_off[1] + j * hole_pitch[1]]];

assert(insert_len + 0.5 < boss_h + plate_t - 0.6,
       "Insert too long: raise plate_t or use a shorter insert");
csk_h = (case_csk_d - case_screw_d) / 2;   // 90-degree countersink depth
assert(csk_h < plate_t - 0.3, "countersink deeper than the front plate");
// Case screw tubes stay in the blind bands, clear of the display PCB's end ribs.
for (c = case_screws)
    assert(c[0] + tube_d / 2 < tft_x0 - fit - end_rib_t + 0.5 || c[0] - tube_d / 2 > tft_x0 + pcb[0] + fit + end_rib_t - 0.5,
           "case screw tube runs into the display");
assert(case_fillet <= plate_t, "face fillet deeper than the plate");
assert(tft_x0 - fit - end_rib_t > wall_t && tft_x0 + pcb[0] + fit + end_rib_t < outer[0] - wall_t,
       "display does not fit between the walls");
// Screw tip past the seam, with the head 0.2 under the face: about the insert
// length (4) into the front, whose insert holes are 5 deep.
screw_reach = case_screw_len - (wall_h - 0.2);
echo(str("Case screws: M3 countersunk x ", case_screw_len, " reach ", screw_reach, " mm into the front"));
assert(screw_reach > 3.5 && screw_reach < 5.0, "case_screw_len does not match back_extra");

win_x = [tft_x0 + aa_x0 - window_margin - window_chamfer, tft_x0 + aa_x0 + aa_size[0] + window_margin + window_chamfer];
// The knurl can run over the display bosses: the insert holes stop 1.8 under the face.
assert(plate_t + boss_h - insert_len - 0.5 > knurl_depth + 0.6, "knurl runs into the display inserts");

/* ---------------- Model ---------------- */
module band_panels2d() difference() {
    union() {
        translate([band_margin, band_margin]) offset(r = band_margin) offset(delta = -band_margin)
            square([win_x[0] - band_gap - band_margin, case_band_y1 - band_margin]);
        translate([win_x[1] + band_gap, band_margin]) offset(r = band_margin) offset(delta = -band_margin)
            square([outer[0] - band_margin - win_x[1] - band_gap, case_band_y1 - band_margin]);
    }
    for (c = case_screws) translate(c) circle(r = screw_island, $fn = 64);
}

module window() {
    w0 = aa_size + [2 * window_margin, 2 * window_margin];
    p0 = [tft_x0 + aa_x0 - window_margin, tft_y0 + aa_y0 - window_margin];
    c  = window_chamfer;
    hull() {
        // Front face: opening grown by the chamfer.
        translate([p0[0] - c, p0[1] - c, -0.01]) cube([w0[0] + 2 * c, w0[1] + 2 * c, 0.01]);
        translate([p0[0], p0[1], min(c, plate_t)]) cube([w0[0], w0[1], 0.01]);
    }
    translate([p0[0], p0[1], -0.01]) cube([w0[0], w0[1], plate_t + 0.02]);
}

module glass_keepout() {
    translate([tft_x0 + glass_x0 - fit, tft_y0 + glass_y0 - fit, plate_t - 0.01])
        cube([glass_size[0] + 2 * fit, glass_size[1] + 2 * fit, boss_h + 0.02]);
}

module bezel() {
    w = wall_t;
    intersection() {
    case_body(wall_h + case_lip_h);
    difference() {
        union() {
            // Plate and perimeter wall (rounded outline, face edge filleted).
            difference() {
                case_body(wall_h);
                translate([0, 0, plate_t - 0.01]) linear_extrude(wall_h) case_outline2d(w);
            }
            // Lip past the PCB back, over the front's rebate.
            translate([0, 0, wall_h - 0.01]) linear_extrude(case_lip_h + 0.01)
                difference() { case_outline2d(0); case_outline2d(case_lip_t); }
            // Ribs at the display PCB's short ends, up to its back only (the
            // header's wires run past them in the extra depth).
            for (x = [tft_x0 - fit - end_rib_t, tft_x0 + pcb[0] + fit])
                translate([x, w - 0.01, plate_t - 0.01]) cube([end_rib_t, outer[1] - 2 * w + 0.02, pcb_back - plate_t + 0.01]);
            // Display bosses, trimmed so they never touch the glass.
            difference() {
                for (h = holes) translate([tft_x0 + h[0], tft_y0 + h[1], plate_t - 0.01])
                    cylinder(d = boss_d, h = boss_h + 0.01);
                glass_keepout();
            }
            // Case screw tubes in the blind bands, up to the seam. With back_extra
            // they are tall, so each one is joined to its end wall (and the bottom
            // ones to the bottom wall too) instead of standing free.
            for (c = case_screws) translate([0, 0, plate_t - 0.01]) linear_extrude(wall_h - plate_t + 0.01)
                hull() {
                    translate(c) circle(d = tube_d);
                    tx = c[0] < outer[0] / 2 ? 0 : outer[0] - w - 0.01;
                    translate([tx, c[1] - tube_d / 2]) square([w + 0.01, tube_d]);
                    if (c[1] < outer[1] / 2) translate([c[0] - tube_d / 2, 0]) square([tube_d, w + 0.01]);
                }
        }
        window();
        case_knurled_panel() band_panels2d();
        // Display screw inserts, blind from the back of each boss.
        for (h = holes) translate([tft_x0 + h[0], tft_y0 + h[1], plate_t + boss_h - insert_len - 0.5])
            cylinder(d = insert_hole_d, h = insert_len + 0.5 + 0.01);
        // Case screw holes, countersunk on the face.
        for (c = case_screws) translate([c[0], c[1], -0.01]) {
            cylinder(d = case_screw_d, h = wall_h + 0.02, $fn = 32);
            cylinder(d1 = case_csk_d, d2 = case_screw_d, h = csk_h, $fn = 32);
        }
    }
    }
}

bezel();
