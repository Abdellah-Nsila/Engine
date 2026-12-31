# Editor

![The editor](images/editor.jpg)

```bash
./scripts/run.sh editor --preset release
./scripts/run.sh editor --preset release -- --scene sandbox/Windmills.scene
./scripts/install-launcher.sh    # adds it to the menu of your desktop, with its icon
```

## First steps

1. **+** in the *Scene* panel adds something, such as a box. It appears in the middle of the view.
2. Drag the arrows in the view to move it, or the point in the middle to move it freely. You can also change
   the numbers in the *Inspector*.
3. *Add a component* in the inspector gives it more abilities, including those of your game.
4. **Ctrl+S** saves. **F5** starts the game inside of the view, and F5 again stops it. Everything that
   happened while it was running is undone.

## Panels

| Panel | What it does |
|---|---|
| Scene | The tree of entities. Drag one onto another to attach it, double-click to look at it. |
| Viewport | The scene. Click selects: first the whole model, then its parts. |
| Inspector | The values of what is selected. Without a selection: the sky and the image of the scene. |
| Assets | Your files. Drag them into the view, or drag files from your computer into the window. |
| Log | Messages of the engine and the game. The bar at the bottom shows the newest problem. |

Drag their tabs to arrange them. *View > Reset the layout* restores the start. A material that you drop on
a mesh changes how it looks, and a `.hdr` photo becomes the sky.

## Physics

Add *Rigid body* to make something fall, and *Collider* to the ground, so it stops there. A new collider gets the
shape of the mesh. Green lines show the colliders of the selection, and blue ones are triggers. The atom button at
the top right of the view shows all of them, and then you can also click on invisible walls.

## Particles

Add "Particles" and change the values while they fly. Only those of the selection fly while the game is stopped.

## Sound

Double-click a sound file to listen to it, and again to stop. Drag it into the view to put it at a place in the scene.
There it plays as soon as the game runs. The yellow lines show up to where it has its full volume.

## Shortcuts

| Keys | Action |
|---|---|
| Right mouse button | Look around. With W A S D it flies, Q and E go down and up, Shift is faster |
| Middle button, wheel, Alt + left button | Move sideways, go closer, turn around the center |
| Q W E R | Select, move, rotate, scale. Hold Ctrl to move in steps |
| F | Look at the selection |
| F5, F6, F7 | Play or stop, pause, one step. Pausing gives the mouse back |
| Ctrl+N, O, S, Shift+S | New, open, save, save as |
| Ctrl+Z, Y | Undo, redo |
| Ctrl+D, C, X, V, Del, F2 | Duplicate, copy, cut, paste, delete, rename |

F1 shows them in the editor.

## Settings

The gear at the top right: dark or light theme, accent color, size of texts, quality of the view, steps,
and more. They are in the folder `.editor/` next to `assets/`, with the layout and the trash.
Delete that folder to start from the beginning.

If the program ever crashes, the next start offers to restore your work. It is saved there every minute
and before the game starts.

## Limits

- One window and one view at a time.
- Files cannot be renamed or moved in the editor, because scenes would no longer find them.
- Blender files need an export first: see [BLENDER.md](BLENDER.md).
