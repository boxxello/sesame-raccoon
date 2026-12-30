# Gripper for the chin (draft)

Two fingers that open and close with **one MG90S**, under the nose. The robot lies down, closes the fingers and stands up.

> **Draft. Drawn and simulated, never printed, not reviewed yet.** Expect to change something. If you print it, please open
> an issue and tell what did not fit.

![The gripper on the robot, half open, and from below](gripper.png)

The upper cover in the picture is another one of ours: it is not in this repository.

## Files

| Print | How many | Notes |
|---|---|---|
| [`print/chin_with_gripper.stl`](print/chin_with_gripper.stl) | 1 | the official bottom cover v121 with the frame for the servo, one piece: it takes the place of yours. Needs supports under the roof |
| [`print/jaw_left.stl`](print/jaw_left.stl) | 1 | the finger that the servo pulls |
| [`print/jaw_right.stl`](print/jaw_right.stl) | 1 | |
| [`print/link.stl`](print/link.stl) | 1 | between the servo horn and the left finger |
| [`print/washer.stl`](print/washer.stl) | 2 | under the fingers |

To change it: [`step/`](step/) for any CAD program, [`source/gripper.py`](source/gripper.py) for CadQuery (the numbers are at
the top). The program also checks that nothing touches, from closed to 51 degrees per finger.

You also need: one MG90S with its single horn, small screws (M2x8 for the two axles) and a rubber band.

## No TPU? Rubber bands

The fingers have notches: wind a rubber band around each one. In the simulation bare plastic holds the object 79% of the
times, rubber 95%. Another rubber band between the two posts keeps the fingers closed against the play of the gears.

## What we know is wrong

1. **The screw of the link almost touches the floor.** Sink it, or raise the link.
2. **The fingers are 0.8 mm from the floor.** 2 or 3 mm are better, to pass over the joints between tiles (`Z0`).
3. **The hole of the horn is a guess:** 7 mm from the shaft (`RH`). It works from 6.5 to 8.5 mm: measure yours.
4. The simulated gripper has its axles 25 mm in front of the robot, this one 22 mm (`PU`): the numbers above are for the
   other one.
5. The servo hides a distance sensor in the nose. The gripper needs its own, low, between the fingers.
6. The room for the front legs was checked with a simple model, without gears and screws.

## What it could pick up (simulated)

Things 18 to 50 mm wide, better under 35 g: a small ball, a cube, a paper cup, a thick marker. Hardly: small boxes, thin
pens, more than 60 g. Not: bottles, glasses, anything wider than 60 mm.

## Program

**There is none yet.** The robot program does not move this servo. When you write it: close only while the legs stand still,
let STOP free the gripper too, and stop pushing once it holds, or the motor stays under load and gets hot.

## Licence

Apache-2.0, like the original [Sesame robot](https://github.com/dorianborian/sesame-robot) by Dorian Todd: the chin contains its bottom cover v121.
