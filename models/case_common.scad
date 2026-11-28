// Shared outline of the case parts, so the display bezel (back) and the
// camera front always have the same footprint and wall and can be joined.
// Included by tft35_bezel.scad and camera_front.scad.

tft_pcb   = [98.00, 56.34];  // 3.5" module PCB (MSP3520 drawing)
case_fit  = 0.3;             // clearance around the display PCB
case_wall = 2.0;             // perimeter wall thickness

case_cavity = tft_pcb + [2 * case_fit, 2 * case_fit];
case_outer  = case_cavity + [2 * case_wall, 2 * case_wall];  // 102.6 x 60.94
