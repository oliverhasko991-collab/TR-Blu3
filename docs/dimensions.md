# Dimensions

All values in millimetres unless noted. Axes: X left/right, Y depth (front is -Y in the concept model), Z up.

## Owner's own part: `cad/user/user_base_part_v1.stl`

Measured from the exported STL (original file name `Untitled.stl`).

| Property | Value |
|---|---|
| Bounding box (X x Y x Z) | 105.9 x 107.6 x 24.6 |
| Position in the file | min corner at (94.2, 53.5, 0.0), so the part is not centred on the origin |
| Main shell | watertight, 14 934 triangles |
| Volume | about 79 cm3 (solid material, before infill) |
| Stray geometry | 38 tiny shells, each under 0.3 mm, left over from the export |

What it looks like: a flat, compartmented base with a raised wall frame, screw holes, and two side tabs front and back. The owner reports that all components fit.

Open items:
- Record what this part is (chassis base? motor tray?) and which parts mount to it.
- Remove the tiny stray shells when re-exporting (they are harmless for slicing but unnecessary).

## Concept body (generated from the hand sketch)

Read the sketch numbers (17.5, 15, 2.5, 2) as centimetres. These are assumptions, not measurements.

| Part | Size |
|---|---|
| Track pod (each) | 175 x 45 x 60, 3 mm walls, inner side open |
| Gap between pods | 120 |
| Belly tray | 120 x 150 x 50, ground clearance 10, open top |
| Torso | 150 x 150 x 90, top edges chamfered 12, six vent slots 5 x 36 at 12 pitch |
| Neck | outer diameter 30, bore 20, height 35 |
| Head | bottom 130 x 95, top 104 x 72, height 60 (67 with the top handle) |
| Eyes | two holes, diameter 22, at x = +/-35 |
| Antenna | diameter 6, length 60 |
| Overall | 210 wide x 175 long x 305 tall (with antenna) |

Not modelled yet: screw bosses, lids, motor mounts, track sprockets and idlers, servo brackets, Pi and ESP32 standoffs.

Design notes:
- The head is top-heavy for a 175 mm track length. Keep the battery low in the belly tray.
- The 20 mm neck bore is too small for the PAN/TILT servos. Put the pan servo in the torso and the tilt servo in the head.
- The HC-SR04 transducers sit about 26 mm apart, so they do not fit as two widely spaced eyes.
