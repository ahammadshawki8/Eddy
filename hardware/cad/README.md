# Eddy chassis: printed parts

Everything needed to print, assemble and check the mechanical part of Eddy's two syringe pumps: the STL files, a picture of each part, print settings, hardware, step-by-step assembly, checks, calibration and how to change the design.

![assembly](renders/assembly_iso.png)

*The assembled channel: NEMA17 motor on the left, lead screw and guide rod through the carriage, syringe resting in the end block on the right.*

## What is in this folder

| Path | What it is |
|---|---|
| `stl/` | The files to print (millimetres) |
| `stl/print_estimate.txt` | Volume, mass and cost estimate per part |
| `renders/assembly_*.png`, `renders/*_detail.png` | The assembled pump, from the generator |
| `renders/parts/` | One picture of each printed part |
| `build_parts.py` | Generates every STL from the parameters at its top (Blender 5.2) |
| `fit_check.py` | Checks that every part, the bought hardware and the syringes fit and move without collisions |
| `fit_report.txt` | Latest fit check result (PASS) |
| `render_parts.py` | Renders `renders/parts/` from the STLs |

## Quick start for the person printing

1. Print the parts in the [print list](#print-list-two-pump-channels) with the [settings](#print-settings) below. Every file is already in the right units (mm) and needs no scaling.
2. Place each part on the bed as shown in [bed placement](#bed-placement). No supports are needed.
3. Print one carriage first and do the [test fit](#before-printing-everything); then print the rest.
4. Print one `clamp_cam.stl` first and push it onto the gear-motor shaft before printing the second (see [clamp cam](#clamp-cam-for-automated-occlusion-trials)).

## The parts

| | | |
|---|---|---|
| <img src="renders/parts/motor_mount.png" width="260" alt="Motor mount: L-shaped plate with a large central hole and four M3 holes for the NEMA17, and a foot with two screw holes"><br>**motor_mount** (38 x 72 x 54 mm) | <img src="renders/parts/end_block.png" width="260" alt="End block: upright block with a 90 degree V at the top for the syringe barrel, a flange slot, a bearing pocket and a guide-rod hole, on a foot"><br>**end_block** (47 x 68 x 78 mm) | <img src="renders/parts/carriage.png" width="260" alt="Carriage: tall plate with a hex nut pocket, a guide-rod hole and two small screw holes for the retainer"><br>**carriage** (24 x 58 x 72 mm) |
| <img src="renders/parts/retainer_10ml.png" width="260" alt="10 mL retainer: U-shaped plate with two screw holes, slot 16.8 mm wide"><br>**retainer_10ml** (slot 16.8 mm) | <img src="renders/parts/retainer_20ml.png" width="260" alt="20 mL retainer: U-shaped plate with two screw holes, slot 21.5 mm wide"><br>**retainer_20ml** (slot 21.5 mm) | <img src="renders/parts/retainer_50ml.png" width="260" alt="50 mL retainer: U-shaped plate with two screw holes, slot 29 mm wide"><br>**retainer_50ml** (optional) |
| <img src="renders/parts/spacer_10ml.png" width="260" alt="10 mL flange spacer: thin U-shaped plate 1.6 mm thick"><br>**spacer_10ml** (1.6 mm thick) | <img src="renders/parts/spacer_20ml.png" width="260" alt="20 mL flange spacer: thin U-shaped plate 1.2 mm thick"><br>**spacer_20ml** (1.2 mm thick) | <img src="renders/parts/clamp_cam.png" width="260" alt="Clamp cam: off-centre disc with a raised hub; a small screw hole on top, the double-D shaft hole underneath on the motor side"><br>**clamp_cam** (24 mm disc) |

What each part does:

- **Motor mount:** holds the NEMA17 stepper; its foot screws to the plywood base. The guide rod is fixed in it.
- **End block:** the far end of the pump. The barrel rests in its 90 degree V, the syringe flange drops into its slot, the F688 bearing takes the lead screw's push, and the guide rod is fixed in it.
- **Carriage:** rides on the lead screw (two M8 nuts in hex pockets) and slides on the guide rod; it pushes the plunger.
- **Retainer:** bolts to the carriage and traps the syringe's thumb-press, so the plunger cannot be pulled forward by suction (anti-siphon). One per syringe size.
- **Spacer:** a thin plate that fills the flange slot behind a thin flange, so the barrel cannot slide back. One per syringe size (50 mL needs none).
- **Clamp cam:** an off-centre disc on a small gear motor that pinches the IV tube shut on command, to make repeatable blockages for the trials.

## Print list (two pump channels)

| File | Qty | Est. mass each | Notes |
|---|---|---|---|
| `stl/motor_mount.stl` | 2 | 27 g | NEMA17 plate with counterbored M3 holes, foot screws to the plywood base |
| `stl/end_block.stl` | 2 | 50 g | F688 bearing pocket, guide rod, flange slot and a 90 degree V the barrel rests in (fits 10, 20 and 50 mL) |
| `stl/carriage.stl` | 2 | 40 g | Two M8 nut traps, guide-rod slide, push face for the plunger |
| `stl/retainer_20ml.stl` | 2 | 10 g | Bolts to the carriage; holds the 20 mL thumb-press (anti-siphon). Gap 1.4 mm for the measured 1.0 mm thumb-press |
| `stl/retainer_10ml.stl` | 2 | 10 g | Same for 10 mL, gap 1.6 mm for the measured 1.1 mm thumb-press |
| `stl/retainer_50ml.stl` | 2 | 7 g | Same for 50 mL. **Optional:** only if 50 mL syringes are used (not measured, worst-case sizes) |
| `stl/spacer_20ml.stl` | 2 | 2 g | 1.2 mm plate (6 layers) that drops into the flange slot behind the 20 mL flange: takes up the free play, 23 mm rod opening |
| `stl/spacer_10ml.stl` | 2 | 2 g | Same for 10 mL, 1.6 mm (8 layers). 50 mL needs none |
| `stl/clamp_cam.stl` | 2 | 2 g | Tube-pinch cam for a TT gear motor. Blind double-D hole 5.6 / 3.85 mm (prints snug on the 5.4 to 5.5 / 3.7 mm shaft from the maker drawings) and a 2.4 mm screw hole in the end cap. Print one and test-fit before the second |

Estimated total: about 285 g without the 50 mL retainers, about 299 g with them (about 1,710 to 1,790 BDT at 6 BDT/g). See `stl/print_estimate.txt`.

Only the retainers and spacers depend on the syringe brand. The motor mount, end block and carriage fit any 10 to 50 mL syringe, so they are printed once. A 10 mL retainer printed from files older than 11 Dec 2026 (17.5 mm slot) does not fit the bought syringes: reprint it.

## Print settings

- PLA, 0.2 mm layers, 3 walls (perimeters), 20% infill (15% is fine for the retainers and spacers). Any 0.4 mm nozzle.
- No supports, no brim needed (add a brim to the end block if your bed adhesion is poor: it is the tallest part).
- Layer height must be 0.2 mm: the spacers (1.2 and 1.6 mm) and the retainer gap are whole numbers of 0.2 mm layers, so the slicer cannot round them. With another layer height, change `LAYER` and regenerate.
- First layer must be flat: do not use heavy first-layer squish ("elephant foot"); if your printer has elephant-foot compensation, turn it on.
- Do not scale anything in the slicer, and do not use "hole compensation" or XY size compensation: the hole sizes already allow for how FDM printers print holes (0.1 to 0.3 mm small).

### Bed placement

| Part | Face on the bed | Why |
|---|---|---|
| Motor mount | Its foot | Bearing and rod holes print horizontally; small enough to bridge |
| End block | Its foot | Same; the V and the flange slot print without supports |
| Carriage | Its bottom face, arm straight up | Nut pockets and rod hole print cleanly |
| Retainers | The outer face (the lip with the rod slot down, the side with the screw counterbores) | The lip prints solid on the bed and the thumb-press gap builds on top of it, so nothing has to bridge the 42 mm gap |
| Spacers | Flat | Thickness is accurate |
| Clamp cam | Flat, hub up | Shaft hole prints round |

## Before printing everything

Do these once, on the first parts, before printing the second set:

1. **Carriage test fit.** An M8 nut must press into each hex pocket (firm push or a light tap), and the M8 rod must slide through the guide hole without binding. If the nut is too tight, increase `NUT_AF`; if the rod binds, increase `GUIDE_SLIDE`; regenerate (see [changing the design](#changing-the-design)).
2. **Bearing.** The F688 bearing should press into the end block with a firm push or a gentle tap. If it is loose, use a drop of glue (the pushing load goes into the pocket's shoulder, not the glue); if it will not go in, warm the pocket with a hair dryer, or sand it lightly.
3. **10 mL retainer card check.** The 10 mL retainer has only about 0.9 mm a side between the rod, the slot and the thumb-press. Cut a 16.8 mm slot in a piece of card: the plunger rod must slide in, and the thumb-press must not pull through. If either fails, change `slot` for `"10ml"` in `SYRINGES` and regenerate.
4. **Clamp cam shaft.** The TT motor maker drawings (Adafruit 3777 and the SunFounder dual-shaft drawing) give a 5.4 to 5.5 mm round shaft, 3.7 mm across the flats, with a 1.9 mm centre hole for a wheel screw. The cam's hole is 5.6 / 3.85 mm because small vertical holes print 0.1 to 0.2 mm small, so it comes out a snug push fit. It is blind, 6 mm deep from the motor side (the shaft sticks out about 8 to 9 mm), and a screw through the hub into the shaft's centre hole holds the cam on, so the fit does not have to be tight. Print one and push it on before printing the second: if it will not go on, warm the hole with a hair dryer or open it with a needle file; if it is loose, the screw still holds it (a drop of glue on the flats stops any rattle).
5. **Thumb-press thickness (done for 10 and 20 mL on 11 Dec 2026: 1.1 and 1.0 mm; repeat for another brand).** Measure the thickness of the round thumb-press disc at the end of the plunger, at its thickest point (including any rim), for one 10 mL and one 20 mL syringe, to 0.1 mm if possible (calipers, or stack 5 and divide by 5). Put the values in `thumb_t` in `SYRINGES` and regenerate. The retainer gap is then the thickness plus 0.4 mm. Without it the gap is 4.0 mm, which lets the plunger run ahead of the carriage by 4.0 mm minus the thickness when the syringe is above the patient: about 2 mm, or 0.3 mL from a 10 mL and 0.6 mL from a 20 mL syringe, delivered with no motor movement and no alarm.
6. **M3 screws must be 10 mm long.** The motor screws engage 4 mm of the motor's 4.5 mm deep holes. A 12 mm screw bottoms out before it clamps, and the motor ends up loose.

## Hardware (two channels, all in the BDTronics order except the last two rows)

| Part | Qty | Used for |
|---|---|---|
| NEMA17 17HS4401S | 2 | Drive |
| Rigid coupler 5 to 8 mm (14 x 25 mm) | 2 | Motor to lead screw |
| M8 threaded rod, 1 m | 1 | Two lead screws and two guide rods |
| M8 nuts | 20 | 14 used (2 carriage, 1 at the bearing, 4 on the guide rod, per channel) |
| M8 lock nuts | 6 | 2 used |
| M8 washers | 16 | 10 used |
| F688ZZ flanged bearing 8 x 16 x 5 | 3 | 2 used, 1 spare |
| M3 x 10 socket head screws | 16 | 8 motor, 4 retainer, 4 spare |
| Wood screws about 4 x 16 mm, pan head | 8 (+4 spare) | Feet to base; hardware shop |
| Plywood base, 180 x 450 x 20 mm | 1 | Cut from Shawki's spare 180 x 2000 x 20 mm plywood; see [base board](#base-board) |
| M2 x 8 screw (or the screw that comes with the TT wheels) | 2 | Holds each clamp cam on its motor shaft |

For the clamps (automated trials only): 2 TT gear motors and an H-bridge motor driver (already owned), a small wooden block or the base edge as the pinch wall, hot glue or zip ties.

## Base board

A piece of 20 mm plywood, **180 x 450 mm**, cut from a 180 x 2000 mm plank.

- **Width (180 mm).** The two channels run along the board, 100 mm apart. One channel is 77 mm wide (motor mount to end block), so both take 177 mm: put the outer edge of each motor-mount foot about 1.5 mm from its long edge of the board. Every screw hole is at least 12 mm inside the parts' outline, so no screw is near an edge. If it comes out tight, 95 mm between the channels works just as well; nothing depends on 100.
- **Length (450 mm).** From the back of a motor to the tip of a 20 mL syringe is about 325 mm. Put the motors about 10 mm from one end; that leaves about 115 mm past the syringe tips for the stopcocks, the pressure sensors and the two clamp motors with their walls. The Pi and the drivers can sit beside the board.
- **Thickness (20 mm).** The 16 mm screws go about 11 mm into the wood through the 5 mm plastic feet, and stop well short of the bottom.
- Cut it square and sand the edges.

**Fixing the parts without a drill.** The holes in the printed feet are 4.5 mm, wider than the 4 mm screws, so only the wood holds the screw. Make a starter hole for each with a bookbinding needle, an awl or a small nail:

1. Assemble one channel completely and stand it on the board in its place.
2. Push the needle straight down through each foot hole (4 per channel) into the wood, 5 to 8 mm deep, pressing and twisting; tap it with a hammer or a book if a plywood layer resists. The foot hole centres the needle, so the starter hole is exactly where the screw goes.
3. Rub soap or candle wax on the screw threads; they then drive into plywood much more easily.
4. Drive one screw per foot, straight down, snug but not tight (the head just touching the plastic): overtightening cracks the PLA foot.
5. Turn the coupler by hand over the full travel. If it runs freely, add the second screw in each foot and check again. If it tightens anywhere, loosen the screws, let the parts settle and tighten again.
6. Do the second channel the same way, parallel to the first.

## Tools

Hacksaw and a file (cut the M8 rod), 2.5 mm hex key (M3 screws), 13 mm spanner or pliers (M8 nuts), screwdriver for the wood screws, a bookbinding needle, awl or small nail for the starter holes, soap or wax, ruler or calipers, marker, a little grease, hot glue gun (clamps), and a kitchen or jewellery scale for calibration.

## Assembly (per channel)

1. **Motor to motor mount:** motor on the flat side, four M3 x 10 screws from the other side into the counterbores.
2. **Coupler** on the motor shaft, leaving about 3.5 mm to the plate. Tighten the motor-side set screws on the flat of the shaft if it has one.
3. **Cut the M8 rod:** design lengths are lead screw 202 mm and guide rod 227 mm (two channels use 859 mm of the 1 m rod). File the cut ends and run a nut over each end to clean the thread. **As cut for this rig (12 Dec 2026): lead screws 197 mm, guide rods 233 mm.** Both work without recutting; fit them as in steps 4 to 6 (the fit check models these lengths and passes).
4. **Lead screw:** thread on two M8 nuts, press them into the carriage hex pockets (one from each side), push the rod end into the coupler and tighten its set screws. With a 202 mm screw push it in 12.5 mm; **with the 197 mm screws push it in 10 mm**, so 5 mm is left for the nuts at the end block. Before tightening, look into the coupler: the 8 mm side's set screws must bear on the rod, not on empty space.
5. **End block:** press the F688 bearing into the outer face (flange outwards). Pass the lead screw through it, then a washer, a nut and a lock nut on the outside, snug against the bearing's inner ring (this takes the pushing load). Do not overtighten: the screw must still turn freely by hand. Grease the rod. With the 197 mm screws the rod end comes out about flush with the lock nut (0.4 mm past it): the plain nut, which takes the load, is fully on the thread; hold it with one spanner and tighten the lock nut hard against it with the other.
6. **Guide rod** through the motor mount, the carriage and the end block, with a washer and nut on both sides of the motor mount and of the end block. Centre it: the 233 mm rods stick out about 5 mm past the outer nut at each end (2 mm with a 227 mm rod). The extra length touches nothing.
7. **Base:** screw both feet to the plywood base as described in [base board](#base-board), so the rods run parallel and the carriage slides freely along the whole length. Turn the coupler by hand from one end of the travel to the other: it must not tighten anywhere.
8. **Retainer:** two M3 x 10 screws through its counterbores into the pilot holes in the carriage arm (they self-tap; do not overtighten in PLA).
9. **Spacer:** drop the spacer for the syringe size into the end-block flange slot, against the rear wall (carriage side), tabs up.
10. **Syringe:** drop the flange into the slot in front of the spacer with the flange's long side horizontal; the barrel settles in the V and the thumb-press drops into the retainer.

## Clamp cam (for automated occlusion trials)

The clamps make blockages on command, so every trial is the same. Each is a TT gear motor turning the cam; the cam's off-centre disc (24 mm, offset 5 mm) reaches 7 mm from the shaft at its low side and 17 mm at its high side, a 10 mm throw.

1. Push the cam onto the motor shaft, flat disc side against the motor and hub away from it, until the shaft bottoms in the hole. Drive an M2 x 8 screw (or the TT wheel screw) through the hub into the shaft's centre hole, snug. The disc then clears the gearbox by 2 to 3 mm.
2. Fix the motor to the base next to the IV line, downstream of the pressure sensor, with hot glue or zip ties.
3. Fix a wall (small wooden block) on the other side of the tube, so the tube lies between the cam and the wall. Distance from the shaft centre to the wall: 17 mm plus the tube squeezed flat (twice its wall thickness), for example about 19 mm for 6 mm aquarium tube with 1 mm walls. The open gap (at least 12 mm) passes any tube up to 10 mm.
4. Turn the cam by hand: on the low side the tube must be fully open; on the high side the tube must be squeezed flat with no flow. Move the wall or add tape to it until both are true.
5. Leave the cam on its low side (open) before starting Eddy.
6. Wire the motor to the H-bridge: channel A uses GPIO 22 (IN1, close) and 25 (IN2, open), channel B uses GPIO 12 and 13. Common ground with the Pi.
7. Measure the time the motor takes to turn the cam from low side to high side (half a turn) at the supply you use, and start the clamp process with it: `./clamp -t <ms>` (default 700 ms). This is test T6 in `Plan.md`.

The command `{"c":"occlude","ch":"A","on":true}` then closes the clamp on channel A, and `"on":false` opens it again.

## After assembly: checks

| Check | How | Pass |
|---|---|---|
| Free travel | Turn the coupler by hand over the full travel | Smooth, no tight spot |
| Backlash | Push and pull the carriage by hand | No visible movement along the screw |
| Syringe seat | Load each syringe size with its spacer | Barrel sits in the V, flange does not rattle, thumb-press held by the retainer |
| Anti-siphon | Pull the plunger forward by hand with the carriage still | Plunger does not move |
| Spacer fit | Drop in the spacer, then a syringe | Goes in without forcing, no rattle. Rattles: one or two layers of tape on the spacer. Binds: sand the spacer |
| Clamp | Send `occlude` on and off | Flow stops, then starts again |

## Calibration: syringe bore by weighing

The firmware turns mL into motor steps from the barrel bore (`src/core/config.c`: 14.82 mm for 10 mL, 20.27 mm for 20 mL, from the printed scale). Confirm each by weighing water (1 mL of water = 1 g):

1. Fill the syringe with water, load it, put a cup on the scale at the line's end and zero the scale.
2. Select the syringe and run at 10 mL/h, for example on channel A with a 20 mL syringe:
   ```
   ./eddyctl cmd '{"c":"syringe","ch":"A","ml":20}'
   ./eddyctl cmd '{"c":"set_rate","ch":"A","rate":10}'
   ./eddyctl cmd '{"c":"start","ch":"A"}'
   ```
3. After at least 30 minutes, pause (`{"c":"pause","ch":"A"}`), read the grams in the cup and the delivered mL on the dashboard.
4. Corrected bore = bore x sqrt(grams / delivered mL). If it differs by more than 1%, put the new value in `src/core/config.c`, update `tests/test_config.c`, rebuild and deploy.

The jewellery scale (0.01 g) gives a better result than a kitchen scale; with a kitchen scale (1 g) run longer so at least 5 g is collected.

## Troubleshooting

| Problem | Likely cause | Fix |
|---|---|---|
| Carriage stalls or the motor skips | Rods not parallel, or the bearing nuts too tight | Loosen the feet and realign; back off the lock nut slightly; grease |
| Lead screw wobbles | Coupler not straight on the shaft | Re-seat the coupler, tighten the set screws evenly |
| M8 nut will not enter the pocket | Print slightly small | Warm the nut with a soldering iron and press it in, or increase `NUT_AF` |
| Syringe flange rattles | No spacer, or wrong spacer | Use the spacer for that size; tape if still loose |
| Thumb-press pulls out of the retainer | Wrong retainer for the syringe | Use the retainer for that size; check with the card test |
| Thumb-press will not drop into the retainer gap | Gap is cut to the measured thickness + 0.4 mm | Put a strip of paper or tape between the retainer and the carriage at each screw: it widens the gap without reprinting |
| Plunger moves forward on its own | Gap too wide for this brand's thumb-press | A layer of tape on the carriage push face |
| Delivered volume off | Bore value wrong for this brand | Calibrate by weighing (above) |
| Cam slips on the motor shaft | Screw loose, or hole too big | Tighten the screw; a drop of glue on the flats |
| Cam will not go on the shaft | Hole printed small | Warm it with a hair dryer and push, or open it with a needle file |
| Clamp does not stop flow | Wall too far | Move the wall closer or add tape |

## Measured syringes

The 10 and 20 mL syringes bought for the rig were measured on 11 Dec 2026 with a ruler, a paper strip (wrapped once round, length / pi) and real-size outlines on a calibrated screen. Values in `build_parts.py` (`SYRINGES`), in mm:

| Measure | 10 mL | 20 mL |
|---|---|---|
| Barrel outer diameter | 17.3 | 22.7 |
| Plunger rod width (tip to tip of one rib) | 15.0 | 19.5 |
| Thumb-press diameter | 18.5 | 23.5 |
| Flange length x width x thickness | 32 x 21.5 x 1.2 | 37 x 28 x 1.5 |
| Printed scale, 0 to nominal | 58 | 62 |
| Bore from the scale, sqrt(4 V / (pi L)) | 14.82 | 20.27 |
| Retainer slot (between rod and thumb-press) | 16.8 | 21.5 |
| Thumb-press thickness (incl. rim) | 1.1 | 1.0 |
| Retainer gap (thickness + 0.4, whole layers) | 1.6 | 1.4 |
| Plunger run-ahead allowed by the gap | 0.5 mm (0.09 mL) | 0.4 mm (0.13 mL) |
| Flange spacer (whole 0.2 mm layers) | 1.6 | 1.2 |
| Free play left in the flange slot | 0.4 | 0.5 |

Why the spacers: without one the flange can slide in the 3.2 mm slot (1.7 mm for 20 mL, 2.0 mm for 10 mL). Suction (syringe above the patient) pulls the barrel back while the retainer holds the plunger, which pushes out 0.55 mL (20 mL) or 0.35 mL (10 mL) with no motor movement and no alarm. The 10 mL flange (32 mm) also overlaps the 30 mm rear opening by only 1 mm a side. The spacer leaves 0.4 mm (10 mL) or 0.5 mm (20 mL) of play on paper; the printed slot comes out 0.1 to 0.2 mm narrower, and a layer of tape on the spacer takes up the rest. It is deliberately loose rather than tight: a loose spacer is fixed with tape, a tight one has to be sanded. It also gives 4.5 mm (10 mL) or 7 mm (20 mL) of wall a side.

For another brand: measure the same values, change `SYRINGES`, regenerate and re-run the fit check. A spacer is made for any size whose rod passes the 23 mm opening with 1.5 mm a side.

## Fit check

`fit_check.py` builds every printed part together with models of the bought hardware (dimensions from the BDTronics listings) and of the 10, 20 and 50 mL syringes. It then:

1. checks every pair of static parts for overlap (27 objects),
2. sweeps the carriage, retainer and plunger over the full travel in 2 mm steps for each syringe size (180 poses),
3. drives the carriage 6 mm past its stop and confirms the overlap is detected, so a broken checker cannot pass,
4. reports the clearances and the travel each syringe needs.

Latest result: `fit_report.txt` (PASS). Key numbers: carriage travel 38.5 to 156 mm; 2 mm from the coupler at the start, 1 mm from the end block at the end; 4 mm of M3 thread in the motor; 12.5 mm of motor shaft inside the coupler (the motor shaft length is assumed 24 mm; a 20 mm shaft still gives 8.5 mm). The rods are modelled as cut: 197 mm lead screws with 10 mm inside the coupler (end 0.4 mm past the lock nut) and 233 mm guide rods centred (4.9 mm past the outer nuts). A full 10, 20 or 50 mL syringe starts at carriage x = 100, 96 or 68 mm, all inside the travel. The report also gives, per size, the spacer thickness, the free play left in the flange slot and how much rear wall holds the flange.

## Changing the design

All dimensions are parameters at the top of `build_parts.py`. The ones most likely to need a change after a test print:

| Parameter | Default | Meaning |
|---|---|---|
| `NUT_AF` | 13.4 | M8 nut pocket across flats (nut is 13.0) |
| `NUT_DEPTH` | 7.0 | M8 nut pocket depth (nut is 6.5) |
| `GUIDE_SLIDE` | 9.0 | Carriage hole that slides on the guide rod |
| `ROD_CLEAR` | 8.8 | Clearance hole for the M8 rod |
| `BRG_BORE` | 16.3 | F688 bearing pocket (bearing is 16.0; horizontal holes print small) |
| `NEMA_BOSS` | 23.0 | Hole for the motor's centre boss |
| `SPACER_CLEAR` | 0.4 | Least free play left in the flange slot with a spacer in (thickness is then rounded down to whole layers) |
| `LAYER` | 0.2 | Print layer height |
| `THUMB_GAP`, `THUMB_CLEAR` | 4.0, 0.4 | Retainer gap when the thumb-press is not measured; clearance over the measured thickness |
| `TT_SHAFT_D`, `TT_SHAFT_FLAT` | 5.6, 3.85 | Clamp cam shaft hole (double-D) for a 5.4 to 5.5 / 3.7 mm shaft |
| `TT_BORE_DEPTH`, `TT_SCREW_HOLE` | 6.0, 2.4 | Depth of the blind shaft hole; screw hole in the cam's end cap |
| `SYRINGES` | measured | Per size: barrel, rod, thumb-press diameter and thickness, flange, retainer slot, stroke |

Then regenerate the STLs, re-run the fit check and re-render the part pictures (from the repository root; on Windows the program is `"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"`):

```
blender --background --factory-startup --python hardware/cad/build_parts.py
blender --background --factory-startup --python hardware/cad/fit_check.py
blender --background --factory-startup --python hardware/cad/render_parts.py
```

The fit check must end with `RESULT: PASS`. Commit the changed STLs, `fit_report.txt` and the pictures together.
