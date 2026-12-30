# CarBall: numbers and rules

CarBall must drive and feel like the official game, but its name, cars, stadium and sounds are our own. These are the
numbers behind it, in meters, seconds and radians. The original counts in centimeters.

Sources, read on 2026-12-30:

- [Useful game values](https://github.com/RLBot/RLBot/wiki/Useful-Game-Values) and
  [jumping physics](https://github.com/RLBot/RLBot/wiki/Jumping-Physics) by the RLBot community: measured in the game
- [RocketSim](https://github.com/ZealanL/RocketSim) by ZealanL (MIT): shows how the numbers work together
- [Notes by Sam Mish](https://samuelpmish.github.io/notes/RocketLeague/): how the ball bounces

We copy no code. The game runs 120 steps per second, like the original.

## World

| | |
|---|---|
| Gravity | 6.5 |
| Field | x to ±40.96, z to ±51.20, 20.44 high. The corners are cut where abs(x) + abs(z) = 80.64 |
| Goals | 17.86 wide, 6.43 high, 8.80 deep |
| A goal counts | when the whole ball is behind z = 51.24 |
| Small pads | 28, each 12 boost, back after 4 s. Radius 1.44 |
| Large pads | 6, each 100 boost, back after 10 s. Radius 2.08 |

Large pads (x, z): (±35.84, 0), (±30.72, ±40.96). Small pads: (0, ±42.4), (±17.92, ±41.84), (±9.4, ±33.08),
(0, ±28.16), (±35.84, ±24.84), (±17.88, ±23), (±20.48, ±10.36), (0, ±10.24), (±10.24, 0).
A car takes a pad when its center is within the radius and at most 0.95 above or below it.

Kickoff places (x, z, looks to the ball or to the other goal): (±20.48, 25.6, ball), (±2.56, 38.4, goal), (0, 46.08, goal).
After a demolition: (±23.04, 46.08), (±26.88, 46.08), 3 s later, with 33.3 boost.

## Ball

Radius 0.9275, mass 1/6 of a car, at most 60 m/s and 6 rad/s. It loses 3% of its speed per second.

| Contact | Friction | Bounce |
|---|---|---|
| Ball and field | 0.35 | 0.6 |
| Ball and car | 2.0 | 0 |
| Car and field | 0.3 | 0.3 |
| Two cars | 0.09 | 0.1 |

**The extra push.** A car hits the ball harder than physics alone would. With `d` = ball - car and `f` = forward of the
car: scale the height of `d` by 0.35 and normalize it, then subtract 0.35 `f` (`d` · `f`) and normalize again. The ball
gets this direction times the difference of the speeds (at most 46) times a factor: 0.65 up to 5 m/s, 0.55 at 23,
0.30 at 46. Not again before the step after the next one.

## Car

Mass 180. The box is 1.205 long, 0.867 wide, 0.387 high, with its middle 0.139 in front of and 0.208 above the center of
mass. At most 23 m/s and 5.5 rad/s. Supersonic from 22 m/s, and until it was below that for 1 s or falls below 21.

**Wheels** are rays downwards. Front: (±0.259, 0.208, 0.5125 to the front), radius 0.125, spring length 0.388. Back:
(±0.295, 0.208, 0.3375 to the back), radius 0.15, spring length 0.371. The rest length is 0.12 shorter than that, and
the spring moves 0.12 up and down. The force along the normal of the ground is
(500 x (rest - length) - damping x speed) x scale, never below 0. Damping: 25 while it gets shorter, 40 otherwise.
Scale: 35.75 in front, 54.265 at the back. With 3 or more wheels down, the car is on the ground.

**Engine**: 16 m/s² at rest, 1.6 at 14 m/s, 0 from 14.1. Brake: 35. Without throttle: 5.25, and the full brake below
0.25 m/s. Full throttle while boosting. With fewer than 3 wheels down, the engine has a quarter of its force.

**Steering angle of the front wheels** by speed: 0: 0.534, 5: 0.319, 10: 0.182, 15: 0.106, 17.5: 0.085, 30: 0.035.
While sliding: 0: 0.392, 25: 0.126.

**Grip**: in every step, each wheel gives a tenth of the push that would stop its sideways motion, times a factor. With
s = sideways speed divided by the sum of sideways and forward speed, the factor goes from 1 (s = 0) to 0.2 (s = 1).
Sliding (the handbrake) multiplies it by 0.1, and the engine and brake by 0.5 (s = 0) to 0.9 (s = 1). It begins within
0.2 s and ends within 0.5 s. Without throttle, grip depends on the ground: 1 when it is flat, 0.5 at 45°, 0.1 on walls.

**Sticking to walls**: an acceleration of 3.25 against the ground, plus 6.5 x (1 - abs(normal.y)) while driving.

**Boost**: 9.92 m/s² on the ground, 10.58 in the air. 100 units last for 3 s, at least 0.1 s at a time. A round starts with 33.3.

**Jump**: 2.92 m/s at once, then 14.6 m/s² while the button is held, for 0.025 to 0.2 s (62% of it in the first 0.025 s).
A second jump within 1.25 s after that: 2.92 m/s again, or a dodge if the stick points somewhere.

**Dodge**: 5 m/s in the direction of the stick, flat to the ground. To the side times (1 + 0.9 v/23), against the motion
times (1 + 1.5 v/23) x 16/15. For 0.65 s it turns with 260 (roll) or 224 rad/s² (pitch), so it reaches 5.5 rad/s at
once. Pulling the stick against the pitch cancels that turn. From 0.15 s on, falling is slowed: the vertical speed is
multiplied by 0.65 per step while it is negative, and until 0.21 s also while it is positive. Pitch does nothing until
0.95 s.

**In the air**: pitch 12.46, yaw 9.11, roll 38.34 rad/s². The turning slows down by 2.88 (pitch), 1.92 (yaw) and 4.79
(roll) per second, less for pitch and yaw while the stick turns them. Throttle: 0.667 m/s².

**On its roof**, a jump turns the car around: 2 m/s away from the ground and 50 rad/s² for up to 0.4 s. With throttle and
only some wheels or the body on the ground, it is pulled onto its wheels.

**Bumps**: with the front of a car (more than 0.645 before its center), at most every 0.25 s. The other one gets 11 m/s
at a speed of 14 and 15.3 at 22 on the ground (13.9 and 19.5 in the air), and 2.8 to 4.2 upwards. Supersonic cars
destroy the other one instead.

## What tests compare

| | Measured in the original |
|---|---|
| Turning radius at 5, 10, 14, 18, 23 m/s | 2.51, 4.25, 6.37, 9.26, 11.36 m |
| Throttle from rest | 10 m/s after 1.0 s, 14 m/s after 2.2 s |
| Throttle and boost from rest | 14.1 m/s after 0.8 s, 23 m/s after 1.7 s |
| Highest point of the center in a jump | 0.94 m if tapped, 2.42 m if held, 5.02 m with the second jump right after that |
