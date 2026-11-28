// Front bezel for the 3.5" ILI9488 SPI module (MSP3520 / Hosyond style).
//
// The bezel frames the glass from the front; the module PCB sits behind it,
// inside the perimeter wall, and is screwed from the back into M3 heat-set
// inserts melted into four bosses (one per PCB mounting hole).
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
hole_off     = [3.00, 3.42];    // hole centre from the PCB corner
hole_pitch   = [92.00, 49.50];  // hole centre to centre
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

/* ---------------- Heat-set insert (M3) ---------------- */
// Typical M3 inserts: 4.6-5.0 mm OD -> 4.0-4.2 mm hole. Check your insert's
// datasheet; the hole is usually ~0.5 mm smaller than the insert OD.
insert_hole_d = 4.0;
insert_len    = 4.0;   // insert length (M3x4x5 -> 4; M3x5.7 -> 5.7)
boss_d        = 7.5;   // boss outer diameter (trimmed where it meets the glass)

/* ---------------- Bezel ---------------- */
plate_t       = 2.0;   // front plate thickness
wall_t        = case_wall;  // perimeter wall thickness (case_common.scad)
fit           = case_fit;   // clearance around the PCB and the glass
// Extra boss height over the glass stack so the screws never press the glass.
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

assert(insert_len + 0.5 < boss_h + plate_t - 0.6,
       "Insert too long: raise plate_t or use a shorter insert");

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
            // Insert bosses, trimmed so they never touch the glass.
            difference() {
                for (h = holes) translate([h[0], h[1], plate_t - 0.01])
                    cylinder(d = boss_d, h = boss_h + 0.01);
                glass_keepout();
            }
        }
        window();
        // Insert holes, blind from the back of each boss.
        for (h = holes) translate([h[0], h[1], plate_t + boss_h - insert_len - 0.5])
            cylinder(d = insert_hole_d, h = insert_len + 0.5 + 0.01);
    }
}

bezel();
