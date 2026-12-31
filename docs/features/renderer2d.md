# 2D renderer

Draws rectangles, circles, lines, sprites and text with very few draw calls. Use it for 2D
games, menus and scores.

## Example

```cpp
class GameLayer : public Layer
{
	public:
		void OnAttach() override
		{
			if (const auto image = Image::Load(FileSystem::GetAssetPath("sandbox/textures/Coins.png")))
				m_Coins = SpriteSheet(Device::Get().CreateTexture(*image, true), { 32, 32 }, Filter::Nearest);
		}

		void OnUpdate(Timestep timestep) override
		{
			m_Time += timestep;
			m_Renderer.Begin(m_Camera, { .ClearColor = Color::Hex(0x203040) });
			m_Renderer.DrawSprite({ .Position = { 2.0f, 0.0f } }, m_Coins.Get(m_Turning.GetPicture(m_Time)));
			m_Renderer.DrawRectangle(
				{ .Position = { -2.0f, 0.0f }, .Rotation = m_Time }, { .Color = Color::Hex(0xE04040), .CornerRadius = 0.2f });
			m_Renderer.DrawText(
				*Renderer::GetDefaultFont(), "Hello", { 0.0f, 3.0f }, { .Alignment = TextAlignment::Center });
			m_Renderer.End();
		}

	private:
		Renderer2D m_Renderer;
		Camera2D m_Camera; // Shows 10 units from bottom to top
		SpriteSheet m_Coins;
		SpriteAnimation m_Turning = { .PictureCount = 8 };
		float m_Time = 0.0f;
};
```

`./scripts/run.sh sandbox --demo sprites` shows a larger example.

## Good to know

- **Order**: later calls cover earlier ones. A higher `Layer` covers a lower one, whatever the order.
- **Colors** are linear light. `Color::Hex(0xFF8000)` converts the color of a picker or a web page.
- **Pixel art** needs `Filter::Nearest`, or it looks blurry.
- **Text** stays sharp at every size. `Weight` makes it bolder. `Softness` blurs it, for a shadow
  or glow behind normal text.
- **Mouse**: `camera.ScreenToWorld(Input::GetMousePosition(), windowSize)` gives the position in
  your world.
- **Images as targets**: set `Pass2D::Target` to draw into a framebuffer and not the window.
- **3D scenes**: the functions with a matrix place a picture or text anywhere. With
  `HasDepthTest`, objects in front hide it.

## Speed

One draw call holds any number of things with up to 16 different images. Put small pictures
together into one sprite sheet if you have many. On a laptop with an i5-1135G7, 10,000 animated
sprites need 0.9 ms of CPU and 2.1 ms of GPU time at 1920x1080.

## Limits

- Fonts contain the letters of western and central European languages.
- Loading a font takes about 0.05 seconds. Load it at the start, not during the game.
- Text has no automatic line breaks. `Font::Measure` helps to place it.
