// Front bezel for the 3.5" ILI9488 SPI module (MSP3520 / Hosyond style).
//
// The bezel frames the glass from the front; the module PCB sits behind it,
// inside the perimeter wall, on four bosses (one per PCB mounting hole). Four
// M3 countersunk screws go from the bezel face through the bosses and the PCB
// into heat-set inserts in the camera front (camera_front.scad), so they hold
// bezel, display and front together. Past the PCB back the wall goes on as an
// outer lip that fits a rebate on the front's rim (case_common.scad).
//
// Dimensions come from the LCDWiki MSP3520 outline drawing (LCM OUTLINE V1.0,
// 2024-04-17). Clones vary a little: measure your module with calipers and
// adjust the "Module" block before printing.
//
// Coordinates: X along the 98 mm side (pin header on the +X end), Y along the
// 56.34 mm side, origin at the PCB corner. Z = 0 is the bezel front face; the
// part prints face down (front on the bed), so no supports are needed.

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

/* ---------------- Case screws (M3 countersunk, case_common.scad) ---------------- */
boss_d        = 7.5;   // boss outer diameter (trimmed where it meets the glass)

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

$fn = 64;

/* ---------------- Derived ---------------- */
boss_h   = glass_stack + boss_gap;
wall_h   = plate_t + boss_h + pcb_t;   // wall ends flush with the PCB back
cavity   = pcb + [2 * fit, 2 * fit];
outer    = cavity + [2 * wall_t, 2 * wall_t];
o        = [-fit - wall_t, -fit - wall_t];  // outer corner in PCB coordinates
glass_y0 = (pcb[1] - glass_size[1]) / 2;
aa_y0    = (pcb[1] - aa_size[1]) / 2;
holes    = [for (i = [0, 1], j = [0, 1])
              [hole_off[0] + i * hole_pitch[0], hole_off[1] + j * hole_pitch[1]]];

csk_h = (case_csk_d - case_screw_d) / 2;   // 90-degree countersink depth
assert(csk_h < plate_t - 0.3, "countersink deeper than the front plate");
assert(hole_off[0] + case_csk_d / 2 < glass_x0 - fit, "screw head reaches the glass");
// Screw tip past the seam (the PCB back), with the head 0.2 under the face:
// echo(screw_len - (wall_h - 0.2)) has to be about the insert length (4).
echo(str("Case screws: M3 countersunk x 12 reach ", 12 - (wall_h - 0.2), " mm into the front"));

/* ---------------- Model ---------------- */
module window() {
    w0 = aa_size + [2 * window_margin, 2 * window_margin];
    p0 = [aa_x0 - window_margin, aa_y0 - window_margin];
    c  = window_chamfer;
    hull() {
        // Front face: opening grown by the chamfer.
        translate([p0[0] - c, p0[1] - c, -0.01]) cube([w0[0] + 2 * c, w0[1] + 2 * c, 0.01]);
        translate([p0[0], p0[1], min(c, plate_t)]) cube([w0[0], w0[1], 0.01]);
    }
    translate([p0[0], p0[1], -0.01]) cube([w0[0], w0[1], plate_t + 0.02]);
}

module glass_keepout() {
    translate([glass_x0 - fit, glass_y0 - fit, plate_t - 0.01])
        cube([glass_size[0] + 2 * fit, glass_size[1] + 2 * fit, boss_h + 0.02]);
}

module bezel() {
    difference() {
        union() {
            // Front plate.
            translate([o[0], o[1], 0]) cube([outer[0], outer[1], plate_t]);
            // Perimeter wall around the PCB.
            difference() {
                translate([o[0], o[1], 0]) cube([outer[0], outer[1], wall_h]);
                translate([-fit, -fit, plate_t - 0.01]) cube([cavity[0], cavity[1], wall_h]);
            }
            // Lip past the PCB back, over the front's rebate.
            difference() {
                translate([o[0], o[1], wall_h - 0.01]) cube([outer[0], outer[1], case_lip_h + 0.01]);
                translate([o[0] + case_lip_t, o[1] + case_lip_t, wall_h - 0.1])
                    cube([outer[0] - 2 * case_lip_t, outer[1] - 2 * case_lip_t, case_lip_h + 1]);
            }
            // Insert bosses, trimmed so they never touch the glass.
            difference() {
                for (h = holes) translate([h[0], h[1], plate_t - 0.01])
                    cylinder(d = boss_d, h = boss_h + 0.01);
                glass_keepout();
            }
        }
        window();
        // Case screw holes through each boss, countersunk on the face.
        for (h = holes) translate([h[0], h[1], -0.01]) {
            cylinder(d = case_screw_d, h = wall_h + 0.02, $fn = 32);
            cylinder(d1 = case_csk_d, d2 = case_screw_d, h = csk_h, $fn = 32);
        }
    }
}

bezel();
