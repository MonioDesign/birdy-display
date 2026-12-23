// A desk stand for Birdy Display, from a hand-drawn sketch: one ribbon, bent. The foot lies on the desk
// and runs back under the display; at the front it bends up into a neck that leans back, and the
// neck ends in a cup the display sits in, its glass flush with the cup's front. The display stands
// the way Waveshare drew it, USB-C at the bottom, so the cable's plug hangs down behind the neck
// and the cable runs back along the foot, out of sight from the front. A hole in the back pushes
// the display out.
//
// From Waveshare's drawing: the USB-C is 8.6 mm behind the glass, the buttons 9.6 (on top, standing
// about 0.6 mm proud), the microSD 8.3 (on the left, covered). The speaker's grille, on the right, is
// from a photo of that side (scaled by the case's 22.5 × 46): the cup has a window over it.
//
// The cable is plugged in with the display in the stand, from inside the bend: the neck is long
// enough that the plug can be held lined up under the socket and pushed in, with the cable turning
// out of its end. The front stays whole. The cable then lies in a slot down the middle of the foot
// and runs out behind, so the stand sits flat on it. A right-angled cable would let the whole stand
// be lower.
//
// Measurements are Waveshare's outline drawing; check them against the case with calipers, and
// print show = "fit-test" before the whole stand: the cup's front 18 mm, with the buttons' groove and
// slot and the plug's hole, so sliding the display in checks the size, the buttons and the plug.
// Print it front face down; it needs no supports.
// Print it on its side, the ribbon's profile flat on the bed, with the speaker's side down: its window
// is then a hole in the first layers. The other side, plain, is a roof over the inside of the cup and
// needs support standing on the cup's own wall (the slicer's supports, not "on build plate only"),
// where the display hides any marks. Printed the other way up, the window was in that roof and the
// roof came out as loose strands. The cup's corners turn into a bevel at the sides, so they print
// without a drooping lip at the bed or steps at the top. The foot's cable slot needs support too, for the half above it.
// Export, laid on its side ready to slice: openscad -o stand.stl -D 'show="print"' stand.scad
// and the fit test, front face down: openscad -o fit-test.stl -D 'show="fit-test"' stand.scad

/* [View] */
show = "both"; // ["both", "stand", "print", "display", "fit-test"]
stand_color = "#f7f6f2";
desk_surface = false; // a desk under it, for pictures
cable = true;         // the USB-C cable, for pictures

/* [The stand] */
lean = 25;            // the display's lean back from upright, degrees
thickness = 4;        // the ribbon, and the bottom of the cup
bend = 18;            // radius of the bend at the front, where the foot turns up into the neck
foot_behind = 6;      // how far the foot reaches behind the back of the cup
plug_length = 25;     // the cable's plug, from the case to where the cable can bend
plug_travel = 7;      // how far the plug moves going into its socket: room to line it up first
cable_d = 4;          // the cable's thickness
cable_turn = 6;       // the tightest turn it takes, out of the plug's end
cable_slot = 6;       // down the middle of the foot, open at the back: the cable lies in it (0: none)

/* [The cup] */
wall = 2.4;           // its sides, top and back
side_fit = 0.25;      // room each side of the case
top_fit = 0.4;        // room above the case (it rests on the bottom of the cup)
push_hole = 22;       // in the back, to push the display out
usb_hole = [15, 9];   // in the bottom, across and front to back: the plug's moulding goes through
button_slot = 9;      // in the top, one slot over the three buttons (a finger can't reach into a hole each)
slot_chamfer = 1;     // the slot's top edge bevelled, so a fingertip gets further in
button_groove = 1.0;  // inside the top, from the front to the buttons, so they slide in
button_room = 6.5;    // the groove's width over each button
speaker_from_glass = 15.3;  // the grille's middle, back from the glass (from the photo)
speaker_height = 23.5;      // and up from the case's bottom
speaker_size = [7.5, 11.5]; // the grille, front to back and up
speaker_room = 1.5;         // the window's margin round it, for the photo's guesswork
fit_test = 18;        // how much of the cup's front the fit test is: past the slot and the plug's hole

/* [The display (Waveshare's drawing)] */
case_size = 46.0;     // square, seen from the front
case_depth = 22.5;
case_radius = 5.8;    // the case's corners, seen from the front
glass_size = 43.3;
active_size = 38.99;
usb_from_glass = 8.6;
buttons_from_glass = 9.6;
button_size = 5.3;
button_pitch = 10;
plug_size = [12.5, 7];  // a USB-C plug's moulding, across and front to back

$fn = 48;
eps = 0.01;
t = thickness;

function dir(a) = [cos(a), sin(a)];

// Walk a path like a turtle from point p heading a (degrees: 0 is towards the back, 90 is up):
// [length] goes straight, [radius, angle] curves (positive turns left, that is anticlockwise).
// Returns the points along the way, ending with the last.
function walk(segs, p, a, i = 0, acc = []) =
    i == len(segs) ? concat(acc, [p]) :
    len(segs[i]) == 1 ? walk(segs, p + segs[i][0] * dir(a), a, i + 1, concat(acc, [p])) :
    let(r = segs[i][0], turn = segs[i][1], s = sign(turn), n = max(2, ceil(abs(turn) / 4)),
        c = p + r * dir(a + s * 90),
        pts = [for (k = [0 : n - 1]) c + r * dir(a - s * 90 + turn * k / n)])
    walk(segs, c + r * dir(a - s * 90 + turn), a + turn, i + 1, concat(acc, pts));

function last(v) = v[len(v) - 1];

// The side profile: x is depth (0 where the foot meets the bend, the back further on), y is height
// above the desk. The cup and the display have their own frame: x across (0 to case_size), y back
// from the glass, z up from the case's bottom. In the profile that frame's y and z run along:
back_dir = dir(-lean);
up_dir = dir(90 - lean);

// The neck runs up the glass's plane (its front face flush with the glass) into the cup's bottom.
plug_front = usb_from_glass - plug_size[1] / 2;
reach_into_bend = sqrt(pow(bend - t / 2 - 0.5, 2) - pow(bend + t / 2 - plug_front, 2));
// Lined up under the socket, before going in, the plug is plug_travel lower than when it's in. Then
// its end may reach into the bend as far as the cable can still turn out of it, clear of the inside.
cable_reach = sqrt(pow(bend - t / 2 - 0.5, 2) - pow(bend + t / 2 - usb_from_glass + cable_d / 2, 2)) - cable_turn;
neck = max(0, plug_length + plug_travel - t / 2 - min(reach_into_bend, cable_reach));
rise = [[bend, -(90 + lean)], [neck]];
neck_end = last(walk(rise, [0, t / 2], 180));   // the middle of the cup's bottom, at the front
origin = neck_end - t / 2 * back_dir + t / 2 * up_dir;  // the display's front bottom edge
function in_profile(p) = origin + p[0] * back_dir + p[1] * up_dir;  // [y, z] in the display's frame

head_depth = case_depth + wall;
x0 = -side_fit; x1 = case_size + side_fit; z1 = case_size + top_fit;
rear = max([for (y = [0, head_depth], z = [-t, z1 + wall]) in_profile([y, z])[0]]);
foot = rear + foot_behind;
path = walk(concat([[foot]], rise), [foot, t / 2], 180);

module in_display_frame() {
    translate([0, origin[0], origin[1]]) rotate([-lean, 0, 0]) children();
}

module rounded_rect(x0, z0, x1, z1, r) {
    translate([x0 + r, z0 + r]) offset(r = r) square([x1 - x0 - 2 * r, z1 - z0 - 2 * r]);
}

// The cup seen from the front, in x and z: inside the case's outline with its fits; outside the
// walls' thickness more, rounded alike at the top and the bottom.
inside_r = case_radius + side_fit;
module cup_inside() { rounded_rect(x0, 0, x1, z1, inside_r); }
// Printed on its side, a corner rounded all the way would meet the sides flat: at the bed its first
// layers hang out over nothing and droop into a rough lip, and at the top it flattens into wide
// steps. So each corner's curve stops at 45° and meets the side as a straight bevel.
module cup_outside() {
    r = inside_r + wall;
    xa = x0 - wall; xb = x1 + wall; za = -t; zb = z1 + wall;
    rounded_rect(xa, za, xb, zb, r);
    for (sx = [-1, 1], sz = [-1, 1]) {
        c = [sx < 0 ? xa + r : xb - r, sz < 0 ? za + r : zb - r];
        polygon([c, c + r / sqrt(2) * [sx, sz], c + r * [sx, sz * (sqrt(2) - 1)], c + [sx * r, 0]]);
    }
}

// A front-view outline made solid from y0 back to y1.
module along_depth(y0, y1) {
    translate([0, y0, 0]) rotate([-90, 0, 0]) linear_extrude(y1 - y0) mirror([0, 1]) children();
}

module cup() {
    difference() {
        along_depth(0, head_depth) cup_outside();
        along_depth(-1, case_depth) cup_inside();
        translate([case_size / 2, case_depth - 1, case_size / 2]) rotate([-90, 0, 0])
            cylinder(d = push_hole, h = wall + 2);
        translate([case_size / 2, usb_from_glass, -t - 1]) linear_extrude(t + 2)
            offset(r = 2) square([usb_hole[0] - 4, usb_hole[1] - 4], center = true);
        // The slot: a rounded rectangle from the first button to the last, bevelled at the top.
        translate([case_size / 2, buttons_from_glass, z1 - 1]) hull() for (i = [-1, 1])
            translate([i * button_pitch, 0, 0]) {
                cylinder(d = button_slot, h = wall + 2);
                translate([0, 0, wall + 1 - slot_chamfer])
                    cylinder(d1 = button_slot, d2 = button_slot + 2 * slot_chamfer + 2 * eps, h = slot_chamfer + eps);
            }
        // The window over the speaker's grille, in the right side.
        translate([x1 - 1, speaker_from_glass, speaker_height]) rotate([0, 90, 0]) linear_extrude(wall + 2)
            offset(r = 3) square([speaker_size[1] + 2 * speaker_room - 6, speaker_size[0] + 2 * speaker_room - 6], center = true);
        groove = 2 * button_pitch + button_room;
        translate([case_size / 2 - groove / 2, -1, z1 - eps])
            cube([groove, buttons_from_glass + 1, button_groove + eps]);
    }
}

module stroke(pts, d) {
    for (i = [0 : len(pts) - 2])
        hull() { translate(pts[i]) circle(d = d); translate(pts[i + 1]) circle(d = d); }
}

module stand() difference() {
    union() {
        // The ribbon's profile is drawn in depth and height; stand it up and give it the cup's width.
        translate([x0 - wall, 0, 0]) rotate([90, 0, 90])
            linear_extrude(x1 - x0 + 2 * wall) stroke(path, t);
        in_display_frame() { cup(); neck_join(); }
    }
    // The cable's slot down the middle of the foot, from where it leaves the bend, out at the back.
    if (cable_slot > 0) translate([case_size / 2, 0, -1]) hull() {
        translate([0, cable_slot / 2, 0]) cylinder(d = cable_slot, h = t + 2);
        translate([0, foot + cable_slot, 0]) cylinder(d = cable_slot, h = t + 2);
    }
}

// The neck is as wide as the cup, so where it joins, along the front, the cup's bottom stays
// square; behind the neck it's rounded.
module neck_join() {
    along_depth(0, t) difference() {
        translate([x0 - wall, -t]) square([x1 - x0 + 2 * wall, inside_r + wall]);
        cup_inside();
    }
}

// The display, for the pictures: white case, dark glass, and the Just heard screen on it.
module display() {
    module face(size, r, depth) {
        translate([case_size / 2, 0, case_size / 2]) rotate([90, 0, 0])
        linear_extrude(depth) offset(r = r) offset(delta = -r) square(size, center = true);
    }
    in_display_frame() {
        color("#f2f1ec") translate([0, case_depth, 0]) face(case_size, case_radius, case_depth);
        color("#121512") translate([0, 0.2, 0]) face(glass_size, case_radius - 1.3, 0.3);
        a = active_size;
        translate([case_size / 2, -0.15, case_size / 2]) rotate([90, 0, 0]) {
            color("#6f7a4f") linear_extrude(0.1) translate([-a / 2, a / 2 - a * 0.53]) square([a, a * 0.53]);
            color("#ecebe4") linear_extrude(0.1) translate([-a / 2 + 2.6, -a * 0.2]) square([a * 0.42, 3.4]);
            color("#bfc3b8") linear_extrude(0.1) translate([-a / 2 + 2.6, -a * 0.33]) square([a * 0.34, 1.8]);
            color("#7cc49c") linear_extrude(0.2) translate([a / 2 - 7, a / 2 - a * 0.53 - 2.6]) circle(r = 2.6);
        }
        color("#e8e8e4") for (i = [-1 : 1])
            translate([case_size / 2 + i * button_pitch, buttons_from_glass, case_size]) cylinder(d = button_size, h = 0.6);
        color("#2a2a2a") translate([case_size / 2 - 4.5, usb_from_glass - 1.6, -0.2]) cube([9, 3.2, 0.4]);
        if (cable) color("#dedede")
            translate([case_size / 2 - plug_size[0] / 2, plug_front, -plug_length]) cube([plug_size[0], plug_size[1], plug_length]);
    }
    // The cable: from the plug it curves back inside the bend and runs out behind the foot.
    if (cable) {
        start = in_profile([usb_from_glass, -plug_length]);
        centre = [0, t / 2 + bend];
        dz = (centre - start) * up_dir;
        r = max(5, bend - t / 2 - 2.5 - dz);
        // Then down into the foot's slot in a gentle S (onto the foot without one), and out behind it.
        drop = start[1] - r * (1 + sin(lean)) - (cable_slot > 0 ? cable_d / 2 : t + cable_d / 2);
        s_r = max(0, drop) / (2 * (1 - cos(20)));
        run = walk([[r, 90 + lean], [s_r, -20], [s_r, 20], [foot + 30]], start, 270 - lean);
        color("#dedede") for (i = [0 : len(run) - 2]) hull() {
            translate([case_size / 2, run[i][0], run[i][1]]) sphere(d = cable_d, $fn = 16);
            translate([case_size / 2, run[i + 1][0], run[i + 1][1]]) sphere(d = cable_d, $fn = 16);
        }
    }
}

// Is it steady? The display's centre should be well behind the front, where the bend leaves the
// desk, and well in front of the foot's end.
centre = in_profile([case_depth / 2, case_size / 2]);
echo(str("The display's bottom is ", round(in_profile([0, 0])[1]), " mm up and the cup's top ",
         round(in_profile([0, z1 + wall])[1]), " mm; the neck is ", round(neck), " mm; the display's centre is ",
         round(centre[0]), " mm behind the front and ", round(foot - centre[0]), " mm in front of the foot's end"));

if (show == "both" || show == "stand") color(stand_color) stand();
if (show == "print") translate([0, 0, x1 + wall]) rotate([0, 90, 0]) stand(); // the speaker's side down
if (show == "both" || show == "display") display();
// The cup's front, cut off behind the buttons' slot and the plug's hole; stood on its front to print.
module fit_test() intersection() {
    cup();
    translate([x0 - wall - 1, 0, -t - 1]) cube([x1 - x0 + 2 * wall + 2, fit_test, z1 + wall + t + 2]);
}
if (show == "fit-test") color(stand_color) rotate([90, 0, 0]) fit_test();
if (desk_surface) color("#8a8f86") translate([-60, -80, -2]) cube([170, 240, 2]);
