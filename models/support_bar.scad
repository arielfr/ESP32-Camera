// Support bar for the perfboard (the board the XIAO is soldered to).
// The XIAO's corners in the front do not hold the board firmly, so this bar
// spans the cavity from the bottom wall to the top wall and is glued at both
// ends, behind the board, to keep it from moving.
//
// Prints flat (one long face on the bed), no supports.
//
//   openscad -o models/support_bar.stl models/support_bar.scad

include <case_common.scad>

bar_fit = 0.3;    // total play in length, so it slides in between the walls
bar_w   = 6.0;    // width (along the case); at least 5 was asked for
bar_t   = 2.0;    // thickness (depth into the camera): change it to what you measure
bar_ch  = 0.6;    // chamfer on the long edges, so it does not catch on wires

bar_len = case_cavity[1] - bar_fit;   // wall to wall inside the case (56.94)

assert(bar_w >= 5, "bar_w must be at least 5 mm");

// Long axis along X (on the bed), width along Y, thickness along Z.
hull() {
    translate([0, bar_ch, 0])     cube([bar_len, bar_w - 2 * bar_ch, bar_t]);
    translate([0, 0, bar_ch])     cube([bar_len, bar_w, bar_t - 2 * bar_ch]);
}
