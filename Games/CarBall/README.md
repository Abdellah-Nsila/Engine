# CarBall

A football match with rocket cars. It drives like the official game that inspired it, with our own name, cars, stadium,
art and sounds. The numbers behind the physics are in [docs/CARBALL.md](../../docs/CARBALL.md).

![A match](../../docs/images/carball.jpg)

## Play

```bash
./scripts/run.sh carball --preset release
```

- **Play**: you and your bots against other bots, with 1 to 3 cars in each team.
- **Two players**: a split screen, against each other or together.
- **Practice**: an empty field with endless boost. R brings a new ball.

| | Player 1 | Player 2 | Gamepad |
|---|---|---|---|
| Drive | W A S D | Arrows | Triggers and left stick |
| Jump, flip | Space or right mouse button | Enter | A |
| Boost | Shift or left mouse button | Right Shift | B |
| Drift, roll in the air | Left Ctrl or X | Right Ctrl | X |
| Roll left and right | Q, E | `,` and `.` | Bumpers |
| Ball camera or car camera | C or middle mouse button | Backspace | Y |
| Pause | Esc | Esc | Start |

Somebody who plays alone can use all of them. With two players and one gamepad, the gamepad belongs to player 2.
F3 shows the speed, and F11 changes to fullscreen. The settings are in `~/.config/CarBall/settings.yaml`.

Some tricks that work here too:

- **Flip**: jump, then jump again while you hold a direction. A flip makes you faster, and hits the ball harder.
- **Fly**: jump, lift the nose with S, and boost.
- **Demolition**: hit an opponent at full speed.
- **Fast start**: boost to the ball at the kickoff, and flip into it.

## Code

`src/` is a library without the start of the program, so tests can use everything.

| File | Content |
|---|---|
| `Field` | The shape of the stadium, the pads and the places for the kickoff |
| `Car`, `Ball` | Their physics. The way of the ball can be predicted for the bots |
| `Match` | The rules: kickoff, goals, clock, pads, bumps. It makes a list of events |
| `Bot` | Presses the same buttons as a person |
| `MatchView`, `MatchSounds`, `Hud` | What people see and hear. They only read the match and its events |
| `ChaseCamera`, `PlayerInput` | For every person |
| `Session` | One match with all of the above, and the split screen |
| `GameLayer`, `GameSettings` | Menus and settings |

The models come from `art/carball/`, the pictures from `tools/art/carball.py`, and the sounds from
`tools/sounds/carball.py`. After a change of a model:

```bash
export BLENDER_PATH=/path/to/blender
$BLENDER_PATH --background --factory-startup --python art/carball/create_stadium.py
./scripts/export.sh art/carball/Stadium.blend
```

For tests and pictures, the game can start in the middle of a match. `--help` shows all arguments:

```bash
./build/release/bin/CarBall --headless --play match --team-size 3 --autopilot --skip 20 --frames 5 --screenshot shot.png
```
