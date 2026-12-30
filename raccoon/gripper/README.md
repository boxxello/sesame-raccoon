# Gripper for the chin (draft)

Two fingers that open and close with **one MG90S**, under the nose. The robot lies down, closes the fingers and stands up.

> **Do not print this one yet: we are drawing it again.** Checking it we found two mistakes: the servo horn does not fit
> above the link, and it drops too many things. The next one has parallel fingers. This page will say when it is there.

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

The fingers have notches: wind a rubber band around each one, bare plastic slips. Another rubber band between the two posts keeps the fingers closed against the play of the gears.

## What we know is wrong

0. **The horn is about 1 mm lower than drawn** and touches the link. On our servos the far face of the horn is 12.4 to 13.3 mm
   from the ears.
1. **The screw of the link almost touches the floor.** Sink it, or raise the link.
2. **The fingers are 0.8 mm from the floor.** 2 or 3 mm are better, to pass over the joints between tiles (`Z0`).
3. **The hole of the horn is a guess:** 7 mm from the shaft (`RH`). It works from 6.5 to 8.5 mm: measure yours.
4. **It drops things.** Simulated with rubber on the fingers, 8 times with each of 6 objects, it carried the object for a metre
   71% of the times; with the pen 25%, with something soft 50%. A gripper with parallel fingers, in the same trials: 48 out
   of 48. An older version of this page gave the numbers of that one.
5. The servo hides a distance sensor in the nose. The gripper needs its own, low, between the fingers.
6. The room for the front legs was checked with a simple model, without gears and screws.

## What it could pick up (simulated, with parallel fingers)

Things 18 to 50 mm wide, better under 35 g: a small ball, a cube, a paper cup, a thick marker. Hardly: small boxes, thin
pens, more than 60 g. Not: bottles, glasses, anything wider than 60 mm.

## Program

**There is none yet.** The robot program does not move this servo. When you write it: close only while the legs stand still,
let STOP free the gripper too, and stop pushing once it holds, or the motor stays under load and gets hot.

## Licence

Apache-2.0, like the original [Sesame robot](https://github.com/dorianborian/sesame-robot) by Dorian Todd: the chin contains its bottom cover v121.
