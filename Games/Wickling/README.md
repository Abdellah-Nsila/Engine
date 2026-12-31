# Wickling

A 2D action game in dark caves. A small candle with a pin looks for the great light that went out. It plays like Hollow
Knight, the game that inspired it: the same kind of motion, fights, healing, benches and menus. Name, story, rooms,
creatures and pictures are our own. It is not connected with Team Cherry.

![The garden of moths](../../docs/images/wickling.jpg)

## Play

```bash
./scripts/run.sh wickling --preset release
```

| | Keyboard | Gamepad |
|---|---|---|
| Walk, look up and down | Arrows | Left stick or D-pad |
| Jump. Hold it to jump higher. Works at walls too | Z | A |
| Strike, with Up or Down in that direction | X | X |
| Dash, after you found the Bottled Wind | C | Right trigger |
| Mend a flame: hold. Throw a flare: tap | A | B |
| Throw a flare at once | F | Right bumper |
| Rest at a lantern, light the beacon | Up | Up |
| Pause | Esc | Start |

All keys can be changed in Options, Keyboard.

- **Strikes fill you with wax.** A third of the vessel mends one flame, or throws a flare that goes through everything.
- **Strike down in the air** at creatures and thorns to bounce.
- **Lanterns** mend everything and save the game. If your light goes out, you wake up at the last one.
- **Thorns** cost one flame and bring you back to safe ground.
- There are six rooms, a new skill in the fourth one, and the Moth Queen at the end.

Four games can be saved. They are in `~/.config/Wickling/`, next to the settings.

## Look at one place

Some arguments help to build and test a room. `--help` shows all of them.

```bash
./scripts/run.sh wickling --room garden --place 12,4 --everything --saves none
```

## Code

`src/` is a library without the start of the program, so tests can use everything.

| File | Content |
|---|---|
| `Room` | Reads a room from a text file and makes its colliders |
| `Hero`, `Creature`, `MoveBox` | How they move and fight. They only need the physics |
| `World` | The rules: rooms, damage, wax, lanterns, gates. It makes a list of events |
| `WorldView`, `WorldSounds`, `Hud` | What people see and hear. They only read the world and its events |
| `Session` | One game with all of the above |
| `PlayerInput`, `GameSettings` | Keys, options and saved games |
| `GameLayer` | The menus |

## Change a room

Rooms are text files in `assets/wickling/rooms/`, one letter for each square meter:

| Letter | Meaning | Letter | Meaning |
|---|---|---|---|
| `#` | Rock | `c` | Creeper, walks around |
| `=` | Wood, jump through it from below | `m` | Moth, follows you |
| `^` | Thorns | `s` | Spitter, throws in an arc |
| `L` | Lantern | `Q` | The Moth Queen |
| `W` | Bottled Wind | `G` | Gate, closed while she fights |
| `B` | The beacon | `1` to `9` | Place of a hint |

An open edge leads to the next room. A test searches whether every room can be crossed.

The pictures come from `python3 tools/art/wickling.py`, and most sounds from `python3 tools/sounds/wickling.py`. Files from
other people are in [assets/CREDITS.md](../../assets/CREDITS.md).
