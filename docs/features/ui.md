# UI of games

Scores, bars and menus on top of the scene. This is for players. Dear ImGui stays for debug windows and the editor.

## Drawing

```cpp
UiCanvas m_Canvas; // In your layer

void GameLayer::OnUpdate(Timestep timestep)
{
	m_Renderer.Render(m_Scene);
	m_Canvas.Begin();
	m_Canvas.DrawText("3 : 1", { m_Canvas.GetWidth() * 0.5f, 60.0f },
					  { .Size = 56.0f, .Alignment = TextAlignment::Center });
	m_Canvas.End();
}
```

All sizes are for a window that is 1080 high. It looks the same in every window, only `GetWidth()` changes. X goes to
the right and Y goes down, from the top left corner. There are rectangles, circles, lines, arcs for gauges, images and
text. The place of a text is at half the height of its letters, so it sits in the middle of a button without any math.

## Menus

```cpp
m_Menu.Begin(m_Canvas, UiInput::Read(m_Canvas), { 120.0f, 400.0f }, 460.0f, timestep);
if (m_Menu.Button("Play"))
	StartGame();
m_Menu.Toggle("Music", m_HasMusic);
m_Menu.Choice("Quality", m_Quality, QualityNames);
m_Menu.Slider("Volume", m_Volume, { .Step = 0.1f });
m_Menu.End();
if (m_Menu.IsBackPressed())
	Resume();
```

It works with the arrow keys or WASD, every gamepad, and the mouse. Held directions repeat. `HasMoved()` and
`HasChosen()` tell when to play a sound. `Style` changes sizes and colors. When you show another page, call `SetFocus(0)`.

Some games have no boxes, only centered words with a picture on both sides of the chosen one. Wickling does it like this:

```cpp
m_Menu.Style.IsCentered = true;
m_Menu.Style.Item = m_Menu.Style.Focus = Color::Transparent;
if (m_Menu.Button("Start Game"))
	StartGame();
if (const std::optional<UiRect>& text = m_Menu.GetFocusText())
	DrawPointers(*text); // Your own function
```

`Button("Jump", "Z")` shows a value at the right end, for lists of keys or saved games. `DrawSprite` draws one picture of a
sheet, for example a flame that is on or off.

## Split screen

`SetPart` moves everything that follows into a part of the screen, here the lower half:

```cpp
m_Canvas.SetPart({ 0.0f, 0.5f }, { 1.0f, 1.0f }, 0.7f); // Everything at 70% of its size
```

Draw each view into an image of its own with `SceneRenderer`, and put it there with `DrawImage`. CarBall does it like that.
