# Monitor-top mount

A 3D-printable monitor mount for a Raspberry Pi 4 in a passive aluminium cooling case and the Camera Module v2. It clamps onto the top edge of a monitor. The aluminium case sits on the clamp's top plate. The camera sits on the clamp in front of the case, right at the front edge of the monitor, tilts in a fork with a serrated hinge, and the fork pans ±15° on the plate. The lens is about 22 mm above the top of the monitor.

| Front | Rear | Side |
|---|---|---|
| ![front](img/assembly_front.png) | ![rear](img/assembly_rear.png) | ![side](img/assembly_side.png) |

The model is one parametric OpenSCAD file, [headtracker_case.scad](headtracker_case.scad). Ready-made STLs for the default settings are in [stl/](stl/). The aluminium case in the pictures is only a stand-in block.

## The aluminium case

The case is 91 × 65 mm and lies with its USB-C/HDMI side to the back of the monitor and its GPIO side to the front, toward the camera. Its own four M2.5 screws hold it on the clamp: they go in from below through the plate, so the same screws hold the case on the plate and its two halves together.

- The two rear screws go through the Pi's mounting holes, 5.5 mm in from the USB-C/HDMI side.
- The two front screws sit outside the Pi board, 3.5 mm in from the GPIO side.
- Along the case the holes are 58 mm apart, like the Pi's holes, and the nearest ones are 5.5 mm from the SD-card end of the case (`alu_hole_sd`).

Each hole has a counterbore from below, so the screw head sinks into the plate and does not touch the monitor. 2 mm of plate stays under the case (`alu_screw_floor`), so each screw needs to be 2 mm longer than the one that came with the case.

At the USB end (left, seen from the front) the plate stops 1.5 mm short of the case, so the case overhangs a little there (`plate_trim_usb`).

The other sizes are parameters too: `alu_size`, `alu_hole_rear`, `alu_hole_front`. `alu_h` is the case height and is only used for the assembly view.

## How it holds on the monitor

- A **front lip** hooks over the front of the monitor (3 mm thick, reaches 10 mm down, so it covers only the bezel; set `lip_depth` to suit your bezel).
- The **top plate** rests on the top edge of the monitor.
- A **rear leg** hangs down behind the monitor. An M6 bolt runs through a captive nut in the leg and presses a pad against the back of the monitor, like a C-clamp. A second M6 nut on the outside locks the bolt.

The rear leg always sits flush with the end of the plate, right behind the case. With the default settings that lets the clamp open from about 10 mm up to 74 mm. `monitor_max` is a minimum: raise it above 74 for thicker monitors and the plate and leg move back to suit; lowering it changes nothing, because the case needs that much plate. The leg is 28 mm wide so it stays clear of the rear-left case screw.

## Camera pan

The whole camera fork turns on the plate by up to ±15° (rotation about the vertical axis), so you can aim the camera when it is not centred above your head. The two M3 screws that hold the fork run in arc-shaped slots. Loosen them, turn the fork, and tighten them again. The flanges carry no scale: the camera points straight ahead when both screws sit in the middle of their slots.

Change the range with `pan_range`. The case moves back automatically so the fork never hits it, even fully panned and tilted.

## Camera tilt

The camera housing sits between two uprights and turns about an M3 bolt that runs through both uprights and the housing. The pivot is between the two rows of mounting holes, about 6 mm above the lens, so tilting barely moves the view.

The hinge faces carry 60 radial teeth, so the angle locks in 6° steps and can't slip when the monitor is bumped. To adjust, loosen the bolt about one turn, tilt, and tighten again. The teeth are fine (about 0.8 mm wide at the rim), so print the yoke and the camera housing with a 0.4 mm nozzle and 0.12–0.16 mm layers. If they come out mushy, set `tilt_teeth = 30` for coarser 12° steps, or `tilt_teeth = 0` for a smooth friction hinge.

## Camera cover

The cover closes the front of the camera housing and protects the board; only the lens block looks out through a square opening. Its rim sits on the housing's front edge, and four spacers press on the board around the screw holes, leaving 2 mm (`cover_gap`) for the parts on the front of the board. The camera's four M2 screws come in from the back: through the housing's back wall and standoffs and the board's holes, and they cut their own thread in the cover's spacers. The heads sink 2.5 mm into the back of the housing, and the front of the cover stays smooth (the pilot holes stop 0.4 mm short of it). The opening is 9.5 mm square (`lens_open`). As on the Camera Module v2 drawing, it is centred across the board and 9.462 mm from the connector end, level with the lower pair of mounting holes.

The board sits 1 mm in front of the tilt bolt (`board_back`), so the parts on its back clear the bolt.

## Camera ribbon

The camera ribbon has to get out of the aluminium case and run forward over the case to the camera. Use the case's camera slot if it has one; the ribbon leaves the camera housing through its bottom. A 150 mm ribbon is enough.

## Parts and printing

PLA or PETG, 0.2 mm layers, 3 walls, no supports needed. Each STL is already in its print orientation; just drop it on the bed. The only overhangs left are short bridges over holes and slots (the longest is the 25 mm ceiling of the camera housing).

| Part | Print orientation | Notes |
|---|---|---|
| `clamp` | top of the plate down, lip and leg pointing up | the lip and leg are loaded across their layers, so use 4 walls and 30 % infill and don't overtighten the knob |
| `yoke` | base down | |
| `camera_cover` | front down, rim and spacers pointing up | |
| `camera_housing` | bottom down | stands on a small footprint, so use a brim; the hinge bosses and camera standoffs have a pointed underside so they print without support |
| `knob`, `pad` | flat | glue a piece of rubber or felt onto the pad |

Optional: stick felt pads or thin rubber under the top plate and inside the lip, so the clamp does not scratch the monitor.

## Hardware

| Qty | Part | Used for |
|---|---|---|
| 4 | M2.5 screw, 2 mm longer than the case's own screws | from below through the plate into the aluminium case (holds the case and both its halves) |
| 2 | M3 × 8 screw + M3 nut + M3 washer | yoke to clamp (nuts sit in pockets in the underside of the plate; washers spread the load over the pan slots) |
| 1 | M3 × 45 screw + M3 nut | tilt axis (the nut sits in a pocket in one upright) |
| 4 | M2 × 8 screw | from the back through the housing and the camera board into the cover (self-tapping) |
| 1 | M6 × 100 hex bolt + 2 M6 nuts | clamp screw; one nut is captive in the leg, the other locks |

Bolt length for other ranges: roughly `largest − thinnest monitor + 30` mm (74 − 10 + 30 ≈ 100 by default). If your monitor is thick, a shorter bolt is fine: M6 × 80 reaches monitors from 74 mm down to about 24 mm, M6 × 60 down to about 44 mm.

## Assembly

The diagrams show where each screw and nut goes, in section, to scale.

1. Fit the clamp screw as shown below: push one M6 nut into the hex pocket on the leg's inner face (the side facing the monitor). Press the bolt head into the knob, thread the second nut (the lock nut) onto the bolt, then turn the bolt into the leg from behind, through the captive nut. Put the pad on the tip.

   ![Clamp screw: captive nut inside the leg, lock nut outside, bolt head in the knob, pad on the tip](img/clamp_screw.svg)
2. Assemble the Pi in the aluminium case as its instructions say, but leave out its four screws. Lead the camera ribbon out of the case. Set the case on the plate with the USB-C/HDMI side to the back and screw it on from below with the four longer M2.5 screws.

   ![Case screws: M2.5 from below through the counterbore in the plate, the case bottom and the Pi into the case top](img/case_screws.svg)
3. Push two M3 nuts into the pockets under the front of the plate and screw the yoke on with M3 × 8 and washers, through its arc slots. Start with both screws in the middle of their slots (camera straight ahead).

   ![Camera fork screws: M3 × 8 with washer through the arc slot, nut in a pocket under the plate; top view of the pan scale](img/yoke_screws.svg)
4. Plug the ribbon into the camera board, put the board into the housing (lens to the front, ribbon out through the bottom), lay the cover over it with the lens block in its opening, and screw it all together from the back of the housing with the four M2 × 8 screws. Put the M3 nut into the pocket on the outside of the right-hand upright and fit the housing into the yoke with the M3 × 45 bolt from the left.

   ![Tilt bolt through uprights and housing with the nut in the right upright; M2 screws through the camera board into the standoffs](img/tilt_screws.svg)
5. Hang the mount over the monitor, turn the knob until the pad presses on the back, and lock it with the outer M6 nut.

## Customizing

Open the file in [OpenSCAD](https://openscad.org) (2021.01 or newer) and use the Customizer, or render from the command line:

```bash
openscad -o stl/clamp.stl -D 'part="clamp"' -D monitor_max=80 headtracker_case.scad
```

Useful parameters: `alu_size`, `alu_hole_sd`, `alu_hole_rear`, `alu_hole_front`, `alu_screw_floor`, `monitor_max`, `lip_depth`, `screw_depth`, `tilt_teeth`, `pivot_h`, `cover_gap`, `lens_open`, `pan_range`, and `preview_tilt` / `preview_pan` / `preview_monitor` for the assembly view.

## Before printing

The hole positions come from measurements of one aluminium case and the camera hole pattern from the Camera Module v2 drawing; the mount has been printed and is in use with exactly these parts. If your case differs, compare all four hole positions with it before printing the clamp.
