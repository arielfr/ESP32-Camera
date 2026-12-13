// Shared outline of the case parts, so the display bezel (back) and the
// camera front always have the same footprint and wall and can be joined.
// Included by tft35_bezel.scad and camera_front.scad.
//
// Coordinates (both parts): X along the case, left to right seen from the
// back (the display side); Y up; origin at the outline's bottom-left corner.
// The front's Z goes from its front face into the camera; the bezel's Z goes
// from its face (the camera's back) into the camera. The bezel is the front's
// mirror in Z only, so X and Y mean the same in both.
//
// The case is wider than the display: the display (and the lens) sit in the
// middle, with a blind band on each side. The left end holds the rotary
// encoder under the top wall (its knob on top) and the right end the shutter.

tft_pcb   = [98.00, 56.34];  // 3.5" module PCB (MSP3520 drawing)
case_fit  = 0.3;             // clearance around the display PCB
case_wall = 2.0;             // perimeter wall thickness
case_len  = 140.0;           // outline length: the display plus room for the encoder and the shutter

// The height still comes from the display: the walls locate its PCB.
case_cavity = [case_len - 2 * case_wall, tft_pcb[1] + 2 * case_fit];
case_outer  = case_cavity + [2 * case_wall, 2 * case_wall];  // 140 x 60.94

// Shape: rounded corners seen from the back or the front, and a rounded edge
// where the sides meet the camera's front face and its back face.
case_r      = 6.0;   // corner radius of the outline
case_fillet = 2.0;   // fillet on the front and back face edges (<= the plate thickness)

// The outline, shrunk by `inset` (rounded corners stay concentric).
module case_outline2d(inset = 0)
    offset(r = case_r - inset) offset(delta = -case_r) square(case_outer);

// The outline extruded to height h, with the edge at z = 0 filleted.
module case_body(h) hull() {
    for (t = [0 : 10 : 90])
        translate([0, 0, case_fillet * (1 - cos(t))])
            linear_extrude(0.01) case_outline2d(case_fillet * (1 - sin(t)));
    translate([0, 0, h - 0.01]) linear_extrude(0.01) case_outline2d(0);
}

// Display position: the visible window (the LCD's active area, which is not
// centred on its PCB) is centred on the case. Its pin header is at the right
// end; the module only fits that way round (the window would be off otherwise).
tft_aa_x0  = 9.95;            // active area from the PCB's non-header edge (drawing)
tft_aa_len = 73.44;
tft_x0 = case_outer[0] / 2 - (tft_aa_x0 + tft_aa_len / 2);   // PCB corner, X
tft_y0 = case_wall + case_fit;                                // PCB corner, Y
tft_hdr_x = tft_x0 + tft_pcb[0] - 2.00;                       // header pin centre line (drawing)

// Display PCB mounting holes (MSP3520 drawing): the display is screwed to
// the bezel through them (M3 heat-set inserts in the bezel).
tft_hole_off   = [3.00, 3.42];   // hole centre from the PCB corner
tft_hole_pitch = [92.00, 49.50]; // hole centre to centre

// Case screws: M3 countersunk (ISO 10642 / DIN 7991) x 30 (case_screw_len in the bezel) from the bezel's
// face, in its blind bands beside the display, into heat-set inserts in the
// front. Two per side, close to the end walls; in the front they hang from
// the walls (nothing stands on the plate under them). The bottom ones keep their
// countersinks clear of the rounded corners and the face fillet.
case_screws = [
    [6.5, 6.5],                                           // bottom left (over the charger)
    [6.5, 40.5],                                          // left wall, under the encoder (clear of it as it goes in)
    [case_outer[0] - 6.5, 6.5],                           // bottom right
    [case_outer[0] - 6.5, 40.5],                          // right wall, under the shutter
];
case_screw_d = 3.4;   // clearance hole
case_csk_d   = 6.4;   // countersink at the face (6.0 head + play), 90 degrees

// Seam: the bezel's wall goes on past the display PCB's back as an outer lip
// that covers a rebate on the front's rim, so the parts centre themselves and
// the seam cannot open sideways. The rebate is 0.2 deeper than the lip, so
// the parts bear on each other at the seam plane (PCB back), not at the lip.
case_lip_t   = 1.0;   // lip thickness (outer part of the wall)
case_lip_h   = 1.5;   // lip height past the seam
case_lip_fit = 0.15;  // radial play between the lip and the rebate

// Styling shared by both halves: a knurled panel on the face below a smooth
// top band (the band's line runs round the camera at the same height). The
// knurl is cut straight into the face, not into a sunk panel: both parts print
// face down, so the diamonds' tops sit on the bed from the first layer (a sunk
// panel left them hanging two layers up, needing supports).
case_band_y1  = 41.0;  // top of the knurled panels
knurl_pitch   = 2.2;   // diamond knurl: crossed 45-degree V grooves
knurl_depth   = 0.4;

// Crossed 45-degree V grooves (diamond knurl), centred on z = 0, clipped to
// the 2D children.
module case_knurl() intersection() {
    translate([0, 0, -1]) linear_extrude(2) children();
    union() for (a = [45, -45]) rotate([0, 0, a])
        for (k = [-ceil(norm(case_outer) / knurl_pitch) : ceil(norm(case_outer) / knurl_pitch)])
            translate([k * knurl_pitch, 0, 0]) rotate([0, 45, 0])
                cube([knurl_depth * sqrt(2), 2 * norm(case_outer), knurl_depth * sqrt(2)], center = true);
}

// A knurled panel cut into the face at z = 0 (the 2D children are its outline).
module case_knurled_panel() case_knurl() children();
