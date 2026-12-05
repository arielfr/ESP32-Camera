// Shared outline of the case parts, so the display bezel (back) and the
// camera front always have the same footprint and wall and can be joined.
// Included by tft35_bezel.scad and camera_front.scad.

tft_pcb   = [98.00, 56.34];  // 3.5" module PCB (MSP3520 drawing)
case_fit  = 0.3;             // clearance around the display PCB
case_wall = 2.0;             // perimeter wall thickness

case_cavity = tft_pcb + [2 * case_fit, 2 * case_fit];
case_outer  = case_cavity + [2 * case_wall, 2 * case_wall];  // 102.6 x 60.94

// Display PCB mounting holes (MSP3520 drawing). The four case screws go
// through them, so one set of screws holds bezel, display and front together.
// They are symmetric on the PCB, so the mirrored front sees the same spots.
tft_hole_off   = [3.00, 3.42];   // hole centre from the PCB corner
tft_hole_pitch = [92.00, 49.50]; // hole centre to centre
case_holes = [for (i = [0, 1], j = [0, 1])
                [case_wall + case_fit + tft_hole_off[0] + i * tft_hole_pitch[0],
                 case_wall + case_fit + tft_hole_off[1] + j * tft_hole_pitch[1]]];

// Case screws: M3 countersunk (ISO 10642 / DIN 7991) from the display side,
// through the bezel and the display PCB, into heat-set inserts in the front.
case_screw_d = 3.4;   // clearance hole
case_csk_d   = 6.4;   // countersink at the face (6.0 head + play), 90 degrees

// Seam: the bezel's wall goes on past the display PCB's back as an outer lip
// that covers a rebate on the front's rim, so the parts centre themselves and
// the seam cannot open sideways. The rebate is 0.2 deeper than the lip, so
// the parts bear on each other at the seam plane (PCB back), not at the lip.
case_lip_t   = 1.0;   // lip thickness (outer part of the wall)
case_lip_h   = 1.5;   // lip height past the seam
case_lip_fit = 0.15;  // radial play between the lip and the rebate
