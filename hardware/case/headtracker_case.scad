// RPi USB Head Tracker - monitor-top case
// Raspberry Pi 4 in a passive aluminium cooling case + Raspberry Pi Camera Module v2
//
// Parts (set `part`, or use the Customizer in OpenSCAD):
//   clamp           U-shaped clamp: front lip + top plate + rear leg with M6 clamp screw.
//                   The aluminium case sits on the plate; its own four M2.5 screws go in
//                   from below through the plate and hold the case and both its halves.
//   yoke            camera fork, screwed onto the clamp plate in front of the case
//   camera_housing  holds the camera board, tilts in the yoke (serrated hinge)
//   camera_cover    closes the front of the camera housing, opening for the lens;
//                   the camera's four M2 screws come from the back and thread into it
//   knob, pad       for the M6 clamp screw
//
// World coordinates (assembly): x across the monitor, y = 0 is the front face of
// the monitor (+y points to the back), z = 0 is the top surface of the monitor.
// Every part is rendered in its print orientation when it is rendered alone.

/* [What to render] */
part = "assembly"; // [assembly, clamp, yoke, camera_housing, camera_cover, knob, pad]
// Camera tilt in the assembly view (+ = up, - = down)
preview_tilt = -10;
// Monitor thickness in the assembly view
preview_monitor = 25;

/* [Monitor clamp] */
// Thickest monitor top edge the clamp opens to
monitor_max = 60;
// How far the front lip reaches down the front of the monitor
lip_depth = 10;
// Thickness of the front lip (the part in front of the screen bezel)
lip_t = 3;
// Height of the clamp screw below the top of the monitor
screw_depth = 22;
// Thickness of the top plate
plate_t = 5;
// Thickness and width of the rear leg (wider than about 30 blocks a rear case screw)
leg_t = 12;
leg_w = 28;

/* [Camera tilt hinge] */
// Number of teeth on the hinge faces (0 = smooth friction hinge). 60 teeth = 6 degree steps
tilt_teeth = 60;
// Tooth height
tooth_h = 0.8;
// Height of the tilt axis above the yoke base
pivot_h = 19.5;

/* [Camera pan] */
// The yoke turns on the plate by up to +/- this angle (rotation about z)
pan_range = 15;
// Camera pan in the assembly view
preview_pan = 15;

/* [Camera cover] */
// Space between the camera board and the cover, for the parts on the front of the board
cover_gap = 2;
// Thickness of the cover's front
cover_t = 2;
// Square opening for the lens block (the block is 8.5 mm)
lens_open = 9.5;

/* [Aluminium Pi case] */
// Outside size of the case: along the USB-C/HDMI side, and across
alu_size = [91, 65];
// Height of the case (only used for the assembly view)
alu_h = 30;
// Screw holes: distance from the case's SD-card end to the nearest hole
alu_hole_sd = 5.5;
// Screw holes: distance from the USB-C/HDMI side (these go through the Pi's holes)
alu_hole_rear = 5.5;
// Screw holes: distance from the GPIO side (these sit outside the Pi board)
alu_hole_front = 3.5;
// Plate left under the case at each screw; the M2.5 screws must be this much longer
alu_screw_floor = 2;
// The plate stops this much short of the case at the USB end (left), so plugs fit
plate_trim_usb = 1.5;

/* [Hidden] */
$fn = 48;
eps = 0.01;

// ---------------------------------------------------------------- case
// The case lies with its USB-C/HDMI side to the back of the monitor and its GPIO side
// to the front (toward the camera). Its SD-card end is at +x.
case_w = alu_size[0];
case_d = alu_size[1];
// Along the case the holes follow the Pi's hole spacing (58 mm)
function alu_holes() = [for (x = [case_w - alu_hole_sd, case_w - alu_hole_sd - 58],
                             y = [case_y0 + alu_hole_front, case_y0 + case_d - alu_hole_rear]) [x, y]];

// ---------------------------------------------------------------- clamp
pad_t = 8;
leg_bot = -(screw_depth + 12);

// ---------------------------------------------------------------- camera
cam_w = 25;
cam_h = 23.86;
// Camera Module v2 drawing: holes 2 and 14.5 mm from the top edge (opposite the connector), 2 mm from the sides
cam_holes = [[-10.5, 6.25], [10.5, 6.25], [-10.5, -6.25], [10.5, -6.25]]; // [x, z] from the pivot
hwall = 1.6;
hw = cam_w + 2*0.4 + 2*hwall;          // housing width
h_top = 8.25 + 0.4 + hwall;            // the pivot sits 8.25 mm below the board's top edge,
h_bot = -(cam_h - 8.25) - 0.4 - hwall; // between the two rows of mounting holes
board_back = -2.5;                     // back face of the camera board; leaves room for its parts
                                       // behind the tilt bolt (bolt surface at y = -1.5)
h_front = board_back - 1;              // front face of the camera board
h_back = 3.6;                          // back face of the housing
lens_z = 8.25 - (cam_h - 9.462);       // lens centre: 9.462 mm from the connector end, level with the lower holes
cover_front = h_front - cover_gap - cover_t;
boss_d = 16;
boss_len = 3;
boss_face = hw/2 + boss_len;
th = tilt_teeth > 0 ? tooth_h : 0;
up_in = boss_face + th + 0.3;          // inner face of the yoke uprights
up_t = 4;
up_out = up_in + up_t;
yb_t = 4;                              // yoke base thickness
yoke_screw_dx = up_out + 4.5;
yoke_x = case_w / 2;                   // yoke sits on the clamp plate, centred
yoke_y = 9;

// The camera sits on the plate in front of the case. The case starts behind the
// circle the yoke's flanges sweep when the camera is panned all the way.
case_y0 = ceil(yoke_y + yoke_screw_dx * sin(2 * pan_range) + 5 + 2);
// The rear leg always sits flush with the end of the plate. The plate is as long as
// the case needs, or longer when monitor_max asks for more room.
plate_end = max(monitor_max + pad_t + 1 + leg_t, case_y0 + case_d);
leg_out = plate_end;
leg_in = leg_out - leg_t;               // inner face of the rear leg
monitor_max_real = leg_in - pad_t - 1;  // can be more than monitor_max

// ================================================================ helpers
module hex(af, h) cylinder(d = af / cos(30), h = h, $fn = 6);

module rbox(size, r) hull()
    for (x = [r, size[0] - r], y = [r, size[1] - r]) translate([x, y, 0]) cylinder(r = r, h = size[2]);

module round2d(r_in, r_out) offset(r = r_out) offset(delta = -r_out) offset(r = -r_in) offset(delta = r_in) children();

// 2D profile in (y, z), extruded along +x
module extrude_x(w) rotate([90, 0, 90]) linear_extrude(w) children();

// Circle with a 45 degree point at the bottom (-y), so a horizontal peg prints without support
module teardrop(r) hull() {
    circle(r = r);
    polygon([[-r / sqrt(2), -r / sqrt(2)], [r / sqrt(2), -r / sqrt(2)], [0, -r * sqrt(2)]]);
}

// Radial serrations on the z = 0 plane, teeth pointing +z
module rosette(n, h, r1, r2) {
    if (n > 0) {
        a = 180 / n;
        for (i = [0 : n - 1]) rotate(i * 360 / n) hull()
            for (r = [r1, r2]) translate([r * cos(a), 0, 0]) rotate([90, 0, 90])
                linear_extrude(0.01) polygon([[-r * sin(a), -0.05], [r * sin(a), -0.05], [0, h]]);
    }
}

// ================================================================ parts
module clamp() {
    difference() {
        union() {
            translate([plate_trim_usb, 0, 0]) extrude_x(case_w - plate_trim_usb) round2d(2, 1) {
                translate([-lip_t, 0]) square([plate_end + lip_t, plate_t]);
                translate([-lip_t, -lip_depth]) square([lip_t, lip_depth + plate_t]);
            }
            translate([case_w/2 - leg_w/2, 0, 0]) extrude_x(leg_w) round2d(5, 1) {
                translate([leg_in - 10, 0]) square([leg_out - leg_in + 10, plate_t]);
                translate([leg_in, leg_bot]) square([leg_t, plate_t - leg_bot]);
            }
        }
        // the case's four M2.5 screws, from below; heads sunk into the underside
        for (h = alu_holes()) translate([each h, -1]) {
            cylinder(d = 2.9, h = plate_t + 2);
            cylinder(d = 5.2, h = 1 + plate_t - alu_screw_floor);
        }
        // M3 screws for the camera yoke, nuts sunk into the underside
        for (s = [-1, 1]) translate([yoke_x + s * yoke_screw_dx, yoke_y, -1]) {
            cylinder(d = 3.4, h = plate_t + 2);
            rotate(30) hex(5.8, 1 + 3.5);   // deep enough for M3 x 8 + washer
        }
        // M6 clamp screw, nut trap opens toward the monitor
        translate([case_w/2, 0, -screw_depth]) {
            translate([0, leg_in - 1, 0]) rotate([-90, 0, 0]) cylinder(d = 6.6, h = leg_t + 2);
            translate([0, leg_in - eps, 0]) rotate([-90, 0, 0]) hex(10.3, 5.4);
        }
    }
}

module yoke() {
    pz = yb_t + pivot_h;
    difference() {
        union() {
            translate([-up_out, -8, 0]) cube([2 * up_out, 16, yb_t]);
            for (s = [-1, 1]) {
                x0 = s > 0 ? up_in : -up_out;
                // flange around the pan slot
                hull() {
                    translate([x0, -8, 0]) cube([up_t, 16, yb_t]);
                    for (a = [-pan_range, 0, pan_range]) rotate(a) translate([s * yoke_screw_dx, 0, 0]) cylinder(r = 5, h = yb_t);
                }
                hull() {
                    translate([x0, -8, 0]) cube([up_t, 16, yb_t]);
                    translate([x0, 0, pz]) rotate([0, 90, 0]) cylinder(d = boss_d, h = up_t);
                }
                translate([s * up_in, 0, pz]) rotate([0, -s * 90, 0]) rosette(tilt_teeth, th, 2.5, boss_d/2 - 0.5);
            }
        }
        translate([-50, 0, pz]) rotate([0, 90, 0]) cylinder(d = 3.4, h = 100);
        translate([up_out - 2.5, 0, pz]) rotate([0, 90, 0]) rotate(30) hex(5.8, 5);   // M3 nut
        // pan: arc slots centred on the yoke's vertical axis
        steps = 8;
        for (s = [-1, 1], i = [0 : steps - 1]) hull()
            for (a = [-pan_range + i * 2 * pan_range / steps, -pan_range + (i + 1) * 2 * pan_range / steps])
                rotate(a) translate([s * yoke_screw_dx, 0, -1]) cylinder(d = 3.4, h = 10);
        // ribbon passes over the base: keep its middle low and smooth
        translate([-up_in + 0.5, -9, yb_t - 1.5]) cube([2 * up_in - 1, 18, 5]);
    }
}

// Origin = tilt axis. The camera board's front faces -y.
module camera_housing() {
    difference() {
        union() {
            difference() {
                translate([-hw/2, h_front, h_bot]) cube([hw, h_back - h_front, h_top - h_bot]);
                translate([-hw/2 + hwall, h_front - 1, h_bot + hwall]) cube([hw - 2*hwall, 2 - h_front + 1, h_top - h_bot - 2*hwall]);
            }
            // standoffs and bosses stick out sideways when printed: teardrop shape, point down
            for (p = cam_holes) translate([p[0], 2 + eps, p[1]]) rotate([90, 0, 0]) {
                linear_extrude(2 - board_back + eps) teardrop(2);
                linear_extrude(2 + eps) teardrop(2.75);   // thicker at the back, around the head pocket
            }
            for (s = [-1, 1]) {
                translate([s > 0 ? hw/2 - eps : -boss_face, 0, 0]) extrude_x(boss_len + eps) teardrop(boss_d/2);
                translate([s * boss_face, 0, 0]) rotate([0, s * 90, 0]) rosette(tilt_teeth, th, 2.5, boss_d/2 - 0.5);
            }
        }
        // M2 screws from the back through the standoffs and the camera's holes into the
        // cover; heads sunk 2.5 mm into the back
        for (p = cam_holes) translate([p[0], 0, p[1]]) {
            translate([0, board_back - 0.5, 0]) rotate([-90, 0, 0]) cylinder(d = 2.4, h = 10);
            translate([0, h_back + 1, 0]) rotate([90, 0, 0]) linear_extrude(3.5) teardrop(2.1);   // head 2.5 mm deep
        }
        // ribbon cable leaves through the bottom
        translate([-9, h_front - 1, h_bot - 1]) cube([18, 2 - h_front + 1, hwall + 2]);
        // tilt bolt
        translate([-50, 0, 0]) rotate([0, 90, 0]) cylinder(d = 3.4, h = 100);
    }
}

// Front cover of the camera housing. Same origin as the housing (tilt axis).
// Its rim sits on the housing's front edge; spacers press on the board around the
// screw holes. The M2 screws come from the back and cut their thread in the spacers.
module camera_cover() {
    difference() {
        union() {
            difference() {
                translate([-hw/2, cover_front, h_bot]) cube([hw, h_front - cover_front, h_top - h_bot]);
                translate([-hw/2 + hwall, cover_front + cover_t, h_bot + hwall]) cube([hw - 2*hwall, 10, h_top - h_bot - 2*hwall]);
            }
            for (p = cam_holes) translate([p[0], h_front, p[1]]) rotate([90, 0, 0]) cylinder(d = 4, h = cover_gap + cover_t / 2);
        }
        // blind pilot holes, 0.4 mm short of the front face
        for (p = cam_holes) translate([p[0], h_front + 1, p[1]]) rotate([90, 0, 0]) cylinder(d = 1.8, h = h_front + 1 - (cover_front + 0.4));
        translate([-lens_open/2, cover_front - 1, lens_z - lens_open/2]) cube([lens_open, cover_t + 2, lens_open]);
    }
}

module knob() {
    difference() {
        union() {
            cylinder(d = 26, h = 10);
            for (i = [0 : 5]) rotate(i * 60) translate([13, 0, 0]) cylinder(d = 7, h = 10);
        }
        translate([0, 0, -1]) cylinder(d = 6.6, h = 20);
        translate([0, 0, 10 - 4.5]) hex(10.3, 5);   // M6 bolt head
    }
}

module pad() {
    difference() {
        hull() {
            cylinder(d = 24, h = pad_t - 1);
            cylinder(d = 22, h = pad_t);
        }
        translate([0, 0, -eps]) cylinder(d = 6.8, h = 4);
    }
}

// ================================================================ assembly
module camera_board_mock() {
    color("ForestGreen") translate([-cam_w/2, h_front, 8.25 - cam_h]) cube([cam_w, 1, cam_h]);
    color("Black") translate([-4.25, h_front - 4.5, lens_z - 4.25]) cube([8.5, 4.5, 8.5]);
}

module assembly() {
    color("DarkSlateGray", 0.35) translate([-30, 0, -120]) cube([case_w + 60, preview_monitor, 120]);
    color("DimGray") clamp();
    // the aluminium case (stand-in: a block with cooling fins on top), with its screws
    color("Silver") translate([0, case_y0, plate_t]) {
        rbox([case_w, case_d, alu_h - 6], 3);
        for (i = [0 : 12]) translate([6 + i * (case_w - 14) / 12, 4, alu_h - 6 - eps]) cube([2, case_d - 8, 6]);
    }
    color("DimGray") for (h = alu_holes()) translate([h[0], h[1], plate_t - alu_screw_floor]) cylinder(d = 2.5, h = alu_screw_floor + 12);
    translate([yoke_x, yoke_y, plate_t]) rotate(preview_pan) {
        color("Orange") yoke();
        translate([0, 0, yb_t + pivot_h]) rotate([-preview_tilt, 0, 0]) {
            color("Tomato") camera_housing();
            camera_board_mock();
            color("Tomato") camera_cover();
        }
    }
    translate([case_w/2, 0, -screw_depth]) {
        color("Orange") translate([0, preview_monitor + pad_t, 0]) rotate([90, 0, 0]) pad();
        color("Silver") translate([0, preview_monitor + pad_t - 4, 0]) rotate([-90, 0, 0]) cylinder(d = 6, h = leg_out + 12 - preview_monitor - pad_t + 4);
        color("Orange") translate([0, leg_out + 6, 0]) rotate([-90, 0, 0]) knob();
    }
}

// ================================================================ output
if (part == "assembly") assembly();
else if (part == "clamp") translate([0, 0, plate_t]) rotate([180, 0, 0]) clamp(); // top of the plate down
else if (part == "yoke") yoke();
else if (part == "camera_housing") translate([0, 0, -h_bot]) camera_housing();
else if (part == "camera_cover") translate([0, 0, -cover_front]) rotate([90, 0, 0]) camera_cover(); // front down
else if (part == "knob") knob();
else if (part == "pad") pad();
