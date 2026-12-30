# Gripper for the chin (second draft)

Two fingers that stay parallel, moved by **one MG90S**, under the nose. The robot lies down, closes them and stands up.

> **Draft. Drawn and simulated, never printed.** Expect to change something. If you print it, please open an issue and tell
> what did not fit. The first draft, with fingers that turned on a pivot, was wrong: do not use it.

![The gripper on the robot, from below and from above](gripper.png)

The upper cover in the picture is another one of ours: it is not in this repository.

## Files

| Print | How many | Notes |
|---|---|---|
| [`print/chin_with_gripper.stl`](print/chin_with_gripper.stl) | 1 | the official bottom cover v121 with the frame for the servo, one piece: it takes the place of yours. **Supports**, also for small overhangs |
| [`print/crank_left.stl`](print/crank_left.stl) | 1 | the one with the seat for the servo horn |
| [`print/crank_right.stl`](print/crank_right.stl) | 1 | |
| [`print/arm.stl`](print/arm.stl) | 2 | behind the cranks, they keep the fingers straight |
| [`print/jaw_left.stl`](print/jaw_left.stl), [`print/jaw_right.stl`](print/jaw_right.stl) | 1 + 1 | lying on the face that grips |
| [`print/washer.stl`](print/washer.stl) | 1 | under the right crank |

The files are already turned the way they print. About 40 g and two hours on one plate.

You also need one MG90S with its single horn, 4 screws M2x8, 3 M2x10, 2 M2x6, 1 M2x4, and two rubber bands.

To change it: [`step/`](step/) for any CAD program, [`source/gripper.py`](source/gripper.py) for CadQuery (the numbers are at
the top). The program also checks that nothing touches, from closed to 64 mm open.

## Put it together

1. Press the horn into the seat of the left crank and hold it with the M2x4, from below. Horns with seven holes: the second
   hole from the middle. With six: the second or the third.
2. Servo into the frame from above, shaft down and **towards the left side of the robot**. Two M2x6 through the ears.
3. Right crank on its axle, washer, M2x10 from below. It must turn freely.
4. The two arms on the outer posts, M2x10. The fingers on cranks and arms, M2x8. Do not tighten: these screws are hinges.
5. Turn the servo to its middle with the message `K 37`, hold the fingers **37 mm apart**, push the left crank on
   the shaft with the teeth in step with the other one, then the screw of the servo, from below.
6. Wind a rubber band around each finger, in the notches. Bare plastic slips.

## What we do not know yet

1. If it holds as in the simulation. There, with rubber on the fingers, it picked up the object and carried it for a metre
   44 times out of 48: 8 times with each of 6 objects, on a simplified model.
2. How much the hinges play after a week.
3. The servo hides a distance sensor in the nose. The gripper needs its own, low, and there is no place for it yet.
4. Walking with the fingers wide open the front legs would hit them. Our program narrows them first.

## What it could pick up (simulated, with parallel fingers)

Things 18 to 50 mm wide, better under 35 g: a small ball, a cube, a paper cup, a thick marker. Hardly: small boxes, thin
pens, more than 60 g. Not: bottles, glasses, anything wider than 60 mm.

## Program

In [`grip.h`](../robot/sesame-s3zero/grip.h), tried only on a PC. Signal of the servo on **pin 44**, 5 V and ground as for the
other servos. On the phone: **Settings > Gripper > Under the nose**, then **Moves**: *Pick up* (it opens, lies down, closes and
stands up), *Put down*, *Open*, *Close*. If it opens when it should close, change `GRIP_SIGN`.

- STOP, a fall and the power-on leave it limp: it lets go of what it holds.
- Once closed it gets a third of the pulses, to push less, and after two minutes it lets go. How hard it really pushes, and
  how hot the servo gets, is still to be measured: **the first times keep a finger on the servo, not between the fingers.**
- While it holds something the robot does not run. The moves that in the simulation push it into the floor are switched off.
- With the gripper mounted the robot does not stop in front of things: its servo hides the distance sensor of the nose.

## Licence

Apache-2.0, like the original [Sesame robot](https://github.com/dorianborian/sesame-robot) by Dorian Todd: the chin contains its bottom cover v121.
