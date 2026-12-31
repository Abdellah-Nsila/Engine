// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "WorldView.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace Wickling
{

	static constexpr float ViewHeight = 12.5f;
	static constexpr float Pi = 3.14159265f;

	// What covers what
	namespace Layer
	{
		enum : int
		{
			Light = -100,
			Far = -90,
			FarFog = -85,
			Near = -80,
			NearFog = -70,
			Plants = -10,
			Things = 0,
			Creatures = 10,
			Hero = 20,
			Shots = 25,
			Slash = 30,
			Thorns = 35,
			Ledges = 38,
			Rock = 40,
			Grass = 45,
			Effects = 50,
			Glow = 60,
			Front = 70,
			Hints = 80
		};
	}

	static constexpr std::array<std::string_view, 26> Pictures = {
		"Hero",	   "Creeper", "Moth",	"Spitter", "Queen",	 "Glob",	   "Rock",		 "Ledge",	  "Thorns",
		"Lantern", "Gate",	  "Beacon", "Wind",	   "Plants", "Slash",	   "Glow",		 "Vignette",  "Life",
		"Far",	   "Near",	  "Haze",	"Vessel",  "Front",	 "TitleFrame", "NearSpikes", "NearGrove",
	};

	AssetHandle WorldView::GetPicture(std::string_view name)
	{
		return AssetManager::GetHandle(std::format("wickling/textures/{}.png", name));
	}

	void WorldView::Preload()
	{
		for (const std::string_view name : Pictures)
			(void)AssetManager::Get<Texture>(GetPicture(name));
	}

	static glm::vec4 WithAlpha(const glm::vec4& color, float alpha)
	{
		return { glm::vec3(color), alpha };
	}

	static glm::quat Turn(float angle)
	{
		return glm::angleAxis(angle, glm::vec3(0.0f, 0.0f, 1.0f));
	}

	// A part of the difference that does not depend on the frame rate
	static float GetPart(float speed, float time)
	{
		return 1.0f - std::exp(-speed * time);
	}

	WorldView::WorldView(const World& world, Options options)
		: m_World(world), m_Scene(world.GetScene()), m_Color(world.GetRoom().GetColor()), m_Random(3)
	{
		m_Scene.Settings.Bloom = 0.10f;
		m_Camera = m_Scene.CreateEntity("Camera");
		m_Camera.Add<CameraComponent>({ .View = CameraComponent::ViewType::Flat,
										.Height = ViewHeight,
										.BackgroundColor = WithAlpha(m_Color * 0.030f, 1.0f) });
		CreateBackground();
		CreatePlants();
		CreateThings();
		CreateRock();
		CreateHints();
		CreateHero();
		SetOptions(std::move(options));
	}

	void WorldView::SetOptions(Options options)
	{
		m_Options = std::move(options);
		m_Scene.Settings.Exposure = m_Options.Brightness;
		for (Hint& hint : m_Hints)
		{
			std::string text = FillIn(hint.Words);
			hint.Shadow.GetTransform().Scale.x = 2.0f + static_cast<float>(text.size()) * 0.40f;
			hint.Text.Get<TextComponent>().Text = std::move(text);
		}
	}

	Entity WorldView::AddPicture(
		std::string_view name, const glm::vec2& position, float height, int layer, const glm::vec4& color,
		Entity parent)
	{
		Entity entity = m_Scene.CreateEntity(std::string(name), parent);
		entity.GetTransform().Position = glm::vec3(position, 0.0f);
		entity.GetTransform().Scale = glm::vec3(height, height, 1.0f);
		entity.Add<SpriteComponent>({ .Image = GetPicture(name), .Color = color, .Layer = layer });
		return entity;
	}

	// ---- The room -------------------------------------------------------------------------------

	void WorldView::AddBackdrop(
		std::string_view name, float follow, float height, float y, int layer, const glm::vec4& color, float drift)
	{
		const float ratio = name == "Haze" || name == "Front" ? 4.0f : 2.0f;
		Backdrop backdrop = { .Parts = {}, .Follow = follow, .Width = height * ratio, .Y = y, .Drift = drift };
		for (int i = 0; i < 3; i++)
			backdrop.Parts.push_back(AddPicture(name, { 0.0f, 0.0f }, height, layer, color));
		m_Backdrops.push_back(std::move(backdrop));
	}

	void WorldView::CreateBackground()
	{
		m_Light = AddPicture("Glow", { 0.0f, 0.0f }, 30.0f, Layer::Light, WithAlpha(m_Color * 0.55f, 0.75f));
		m_Light.GetTransform().Scale.x = 44.0f;
		// The farther, the closer to the color of the air
		AddBackdrop("Far", 0.86f, 21.0f, 0.0f, Layer::Far, WithAlpha(m_Color * 0.20f, 0.75f));
		AddBackdrop("Haze", 0.80f, 9.0f, -2.5f, Layer::FarFog, WithAlpha(m_Color * 0.40f, 0.30f), 0.25f);
		const std::string& name = m_World.GetRoom().GetName();
		const std::string_view shapes = name == "garden"											  ? "NearGrove"
										: name == "chimney" || name == "windhall" || name == "bridge" ? "NearSpikes"
																									  : "Near";
		AddBackdrop(shapes, 0.62f, 19.0f, 0.5f, Layer::Near, WithAlpha(m_Color * 0.075f, 0.92f));
		AddBackdrop("Haze", 0.45f, 8.0f, -4.5f, Layer::NearFog, WithAlpha(m_Color * 0.40f, 0.22f), -0.4f);
		AddBackdrop("Front", -0.35f, 3.6f, -5.6f, Layer::Front, WithAlpha(Color::Black, 0.93f));

		m_Dust = m_Scene.CreateEntity("Dust");
		m_Dust.Add<ParticleEmitterComponent>({ .Rate = 9.0f,
											   .Lifetime = 7.0f,
											   .Speed = 0.35f,
											   .Spread = Pi,
											   .Radius = 13.0f,
											   .Variation = 0.6f,
											   .Gravity = -0.004f,
											   .StartSize = 0.09f,
											   .EndSize = 0.05f,
											   .StartColor = WithAlpha(glm::mix(m_Color, Color::White, 0.4f), 0.55f),
											   .EndColor = WithAlpha(m_Color, 0.0f),
											   .FadeIn = 0.3f,
											   .IsAdditive = true,
											   .Layer = Layer::Effects });
	}

	void WorldView::CreateRock()
	{
		const Room& room = m_World.GetRoom();
		const glm::ivec2 size = room.GetSize();
		const glm::vec4 color = WithAlpha(m_Color * 0.62f, 1.0f);
		// A picture lies between the centers of four fields. Two more rows outside hide the edge of the map.
		for (int y = -2; y <= size.y + 2; y++)
		{
			for (int x = -2; x <= size.x + 2; x++)
			{
				const int corners = (room.IsRock(x - 1, y) ? 1 : 0) + (room.IsRock(x, y) ? 2 : 0) +
									(room.IsRock(x - 1, y - 1) ? 4 : 0) + (room.IsRock(x, y - 1) ? 8 : 0);
				if (corners == 0)
					continue;
				const int row = (x + 4) % 4 + 4 * (3 - (y + 4) % 4);
				// Two pixels around each one overlap with the next, so there are no gaps.
				Entity rock = AddPicture("Rock", { x, y }, 100.0f / 96.0f, Layer::Rock, color);
				SpriteComponent& sprite = rock.Get<SpriteComponent>();
				sprite.Columns = sprite.Rows = 16;
				sprite.Picture = row * 16 + corners;
			}
		}
		for (int y = 0; y < size.y; y++)
		{
			for (int x = 0; x < size.x; x++)
			{
				const char tile = room.GetTile(x, y);
				const glm::vec2 middle(static_cast<float>(x) + 0.5f, static_cast<float>(y));
				if (tile == '^')
				{
					Entity thorns = AddPicture(
						"Thorns", middle + glm::vec2(0.0f, 0.33f), 0.95f, Layer::Thorns,
						WithAlpha(glm::mix(m_Color, Color::White, 0.35f) * 0.8f, 1.0f));
					SpriteComponent& sprite = thorns.Get<SpriteComponent>();
					sprite.Columns = 2;
					sprite.Picture = m_Random.Range(0, 1);
					sprite.IsFlipped = m_Random.Chance(0.5f);
				}
				else if (tile == '=')
				{
					Entity ledge =
						AddPicture("Ledge", middle + glm::vec2(0.0f, 0.83f), 0.5f, Layer::Ledges, Color::Hex(0xB8B4B0));
					const bool isLeft = room.GetTile(x - 1, y) != '=';
					const bool isRight = room.GetTile(x + 1, y) != '=';
					SpriteComponent& sprite = ledge.Get<SpriteComponent>();
					sprite.Columns = 4;
					sprite.Picture = isLeft && isRight ? 3 : isLeft ? 0 : isRight ? 2 : 1;
				}
			}
		}
	}

	void WorldView::CreatePlants()
	{
		const Room& room = m_World.GetRoom();
		const glm::ivec2 size = room.GetSize();
		const bool isGarden = room.GetName() == "garden";
		for (int y = 0; y < size.y; y++)
		{
			for (int x = 0; x < size.x; x++)
			{
				if (room.GetTile(x, y) != '.')
					continue;
				const bool isGround = room.IsRock(x, y - 1);
				const bool isCeiling = room.IsRock(x, y + 1);
				if ((!isGround && !isCeiling) || !m_Random.Chance(isGarden ? 0.85f : isGround ? 0.5f : 0.32f))
					continue;
				// Grass more often than things that shine
				static constexpr std::array<int, 12> ground = { 0, 1, 2, 0, 1, 2, 3, 6, 6, 3, 4, 7 };
				static constexpr std::array<int, 12> gardenGround = { 0, 1, 2, 0, 1, 2, 3, 3, 3, 4, 5, 5 };
				const float height = m_Random.Range(0.8f, isGarden ? 1.7f : 1.25f);
				const bool isInFront = m_Random.Chance(0.3f);
				const int picture = isGround ? (isGarden ? gardenGround : ground)[size_t(m_Random.Range(0, 11))]
											 : 8 + m_Random.Range(0, isGarden ? 5 : 7);
				const float offset = isGround ? height * 0.5f - 0.13f : 1.13f - height * 0.5f;
				Entity plant = AddPicture(
					"Plants", { static_cast<float>(x) + m_Random.Range(0.2f, 0.8f), static_cast<float>(y) + offset },
					height, isInFront ? Layer::Grass : Layer::Plants);
				SpriteComponent& sprite = plant.Get<SpriteComponent>();
				sprite.Columns = 8;
				sprite.Rows = 2;
				sprite.Picture = picture;
				sprite.IsFlipped = m_Random.Chance(0.5f);
				const bool isShining = picture == 4 || picture == 5 || picture == 7;
				sprite.Color = isShining   ? glm::vec4(0.95f, 0.95f, 0.95f, 1.0f)
							   : isInFront ? WithAlpha(m_Color * 0.16f, 1.0f)
										   : WithAlpha(m_Color * 0.55f, 1.0f);
				if (isShining && !isInFront)
				{
					const glm::vec4 light = picture == 5 ? Color::Hex(0xF0A860) : Color::Hex(0x6FD0F0);
					AddPicture(
						"Glow", { static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f }, 4.0f, Layer::Glow,
						WithAlpha(light, 0.16f))
						.Get<SpriteComponent>()
						.IsAdditive = true;
				}
			}
		}
	}

	void WorldView::CreateThings()
	{
		for (const Room::Thing& thing : m_World.GetRoom().GetThings())
		{
			const glm::vec2 place = thing.Position;
			if (thing.Letter == 'L')
			{
				Entity lantern = AddPicture("Lantern", place + glm::vec2(0.0f, 1.24f), 2.6f, Layer::Things);
				lantern.Get<SpriteComponent>().Columns = 2;
				m_Lanterns.push_back(lantern);
				Entity glow =
					AddPicture("Glow", place + glm::vec2(0.4f, 1.8f), 9.0f, Layer::Glow, Color::Hex(0xFFB45A, 0.0f));
				glow.Get<SpriteComponent>().IsAdditive = true;
				m_LanternGlows.push_back(glow);
			}
			else if (thing.Letter == 'W' && !m_World.GetHero().HasWind)
			{
				m_Wind = AddPicture("Wind", place + glm::vec2(0.0f, 1.0f), 1.0f, Layer::Things);
				AddPicture("Glow", { 0.0f, 0.0f }, 5.0f, Layer::Glow, Color::Hex(0x7FD8FF, 0.45f), m_Wind)
					.Get<SpriteComponent>()
					.IsAdditive = true;
				m_Wind.Add<ParticleEmitterComponent>({ .Rate = 14.0f,
													   .Lifetime = 1.4f,
													   .Speed = 0.8f,
													   .Spread = Pi,
													   .Radius = 0.4f,
													   .StartSize = 0.10f,
													   .EndSize = 0.02f,
													   .StartColor = Color::Hex(0xA8ECFF, 0.9f),
													   .EndColor = Color::Hex(0x6FD0FF, 0.0f),
													   .IsAdditive = true,
													   .Layer = Layer::Effects });
			}
			else if (thing.Letter == 'G')
				m_Gates.push_back(AddPicture("Gate", place + glm::vec2(0.0f, 6.0f), 4.0f, Layer::Ledges));
			else if (thing.Letter == 'B')
			{
				AddPicture("Beacon", place + glm::vec2(0.0f, 1.14f), 2.4f, Layer::Things);
				Entity fire = m_Scene.CreateEntity("Fire");
				fire.GetTransform().Position = glm::vec3(place + glm::vec2(0.0f, 1.8f), 0.0f);
				fire.Add<ParticleEmitterComponent>({ .IsEmitting = false,
													 .Rate = 110.0f,
													 .Lifetime = 0.9f,
													 .Speed = 2.6f,
													 .Radius = 0.7f,
													 .StartSize = 1.1f,
													 .EndSize = 0.15f,
													 .StartColor = Color::Hex(0xFFA23C, 0.55f),
													 .EndColor = Color::Hex(0xE03A08, 0.0f),
													 .Brightness = 2.0f,
													 .FadeIn = 0.1f,
													 .IsAdditive = true,
													 .Layer = Layer::Effects });
				Entity glow =
					AddPicture("Glow", place + glm::vec2(0.0f, 2.6f), 22.0f, Layer::Glow, Color::Hex(0xFFB45A, 0.0f));
				glow.Get<SpriteComponent>().IsAdditive = true;
				m_Fires = { fire, glow };
			}
		}
	}

	// "{jump}" becomes the name of the key.
	std::string WorldView::FillIn(std::string text) const
	{
		for (size_t start = text.find('{'); start != std::string::npos; start = text.find('{'))
		{
			const size_t end = text.find('}', start);
			if (end == std::string::npos)
				break;
			const std::string name = text.substr(start + 1, end - start - 1);
			text.replace(start, end - start + 1, m_Options.FillIn ? m_Options.FillIn(name) : name);
		}
		return text;
	}

	void WorldView::CreateHints()
	{
		for (const Room::Hint& hint : m_World.GetRoom().GetHints())
		{
			const glm::vec2 place = hint.Position + glm::vec2(0.0f, 3.3f);
			Hint entry;
			entry.Words = hint.Text;
			entry.Position = hint.Position;
			entry.Shadow = AddPicture("Glow", place, 2.6f, Layer::Hints - 1, WithAlpha(Color::Black, 0.0f));
			entry.Text = m_Scene.CreateEntity("Hint");
			entry.Text.GetTransform().Position = glm::vec3(place - glm::vec2(0.0f, 0.15f), 0.0f);
			entry.Text.Add<TextComponent>({ .Font = AssetManager::GetHandle("wickling/fonts/EBGaramond.ttf"),
											.Color = WithAlpha(Color::White, 0.0f),
											.Size = 0.56f,
											.Layer = Layer::Hints });
			m_Hints.push_back(std::move(entry));
		}
	}

	void WorldView::CreateHero()
	{
		const Entity body = m_World.GetHeroEntity();
		m_Hero = AddPicture("Hero", { 0.0f, -0.05f }, 2.25f, Layer::Hero, Color::White, body);
		m_Hero.Get<SpriteComponent>().Columns = 8;
		m_Hero.Get<SpriteComponent>().Rows = 5;
		// It is a candle, so it brings some light.
		m_HeroGlow = AddPicture("Glow", { 0.0f, 0.3f }, 8.5f, Layer::Glow, Color::Hex(0xFFC890, 0.13f), body);
		m_HeroGlow.Get<SpriteComponent>().IsAdditive = true;
		m_Slash = AddPicture("Slash", { 0.0f, 0.0f }, 2.7f, Layer::Slash, Color::Transparent, body);
		m_Slash.Get<SpriteComponent>().Columns = 4;

		const auto addEmitter = [&](std::string name, const glm::vec2& place, ParticleEmitterComponent emitter)
		{
			emitter.IsEmitting = false;
			emitter.Layer = Layer::Effects;
			Entity entity = m_Scene.CreateEntity(std::move(name), body);
			entity.GetTransform().Position = glm::vec3(place, 0.0f);
			entity.Add<ParticleEmitterComponent>(std::move(emitter));
			return entity;
		};
		m_DashTrail = addEmitter(
			"Dash", { 0.0f, 0.0f },
			{ .Rate = 220.0f,
			  .Lifetime = 0.35f,
			  .Speed = 0.5f,
			  .Spread = Pi,
			  .Radius = 0.35f,
			  .StartSize = 0.42f,
			  .EndSize = 0.05f,
			  .StartColor = Color::Hex(0xBFEFFF, 0.55f),
			  .EndColor = Color::Hex(0x6FC8FF, 0.0f),
			  .IsAdditive = true });
		m_SlideDust = addEmitter(
			"Slide", { 0.0f, -0.4f },
			{ .Rate = 30.0f,
			  .Lifetime = 0.5f,
			  .Speed = 0.7f,
			  .Spread = 0.8f,
			  .StartSize = 0.14f,
			  .EndSize = 0.3f,
			  .StartColor = WithAlpha(m_Color * 0.7f, 0.5f),
			  .EndColor = WithAlpha(m_Color * 0.7f, 0.0f) });
		m_HealGlow = addEmitter(
			"Heal", { 0.0f, -0.5f },
			{ .Rate = 60.0f,
			  .Lifetime = 0.7f,
			  .Speed = 2.0f,
			  .Radius = 0.7f,
			  .StartSize = 0.13f,
			  .EndSize = 0.03f,
			  .StartColor = Color::Hex(0xFFE9B8, 0.9f),
			  .EndColor = Color::Hex(0xFFC870, 0.0f),
			  .Brightness = 1.5f,
			  .IsAdditive = true });
	}

	// ---- Effects --------------------------------------------------------------------------------

	void WorldView::AddSpray(const glm::vec2& position, const Spray& spray)
	{
		Entity entity = m_Scene.CreateEntity("Spray");
		entity.GetTransform().Position = glm::vec3(position, 0.0f);
		entity.GetTransform().Rotation = Turn(std::atan2(-spray.Direction.x, spray.Direction.y));
		entity.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											   .Burst = spray.Count,
											   .Lifetime = spray.Life,
											   .Speed = spray.Speed,
											   .Spread = spray.Spread,
											   .Radius = spray.Radius,
											   .Variation = 0.6f,
											   .Gravity = spray.Gravity,
											   .Drag = 2.0f,
											   .StartSize = spray.Size,
											   .EndSize = spray.Size * 0.3f,
											   .StartColor = spray.Color,
											   .EndColor = WithAlpha(spray.Color, 0.0f),
											   .Brightness = spray.Brightness,
											   .Stretch = spray.Stretch,
											   .IsAdditive = spray.Brightness > 1.0f,
											   .IsRemovedAtEnd = true,
											   .Layer = Layer::Effects });
	}

	void WorldView::AddFlash(const glm::vec2& position, float size, const glm::vec4& color, float life)
	{
		Entity picture = AddPicture("Glow", position, size, Layer::Glow, color);
		picture.Get<SpriteComponent>().IsAdditive = true;
		m_Flashes.push_back({ picture, life, 0.0f, size, color });
	}

	void WorldView::Handle(const WorldEvent& event)
	{
		using Kind = WorldEvent::Kind;
		const glm::vec4 dust = WithAlpha(glm::mix(m_Color, Color::White, 0.2f) * 0.6f, 0.5f);
		const glm::vec4 wax = Color::Hex(0xFFE9B8);
		const glm::vec4 fire = Color::Hex(0xFF9A3C);
		switch (event.Type)
		{
			case Kind::Jump:
				AddSpray(event.Position, { .Count = 6, .Speed = 1.5f, .Size = 0.22f, .Color = dust, .Spread = 1.4f });
				break;
			case Kind::WallJump:
				AddSpray(
					event.Position, { .Count = 8,
									  .Speed = 2.0f,
									  .Size = 0.22f,
									  .Color = dust,
									  .Direction = event.Direction,
									  .Spread = 1.2f });
				break;
			case Kind::Land:
				m_TimeSinceLanding = 0.0f;
				if (event.Strength > 6.0f)
					AddSpray(
						event.Position, { .Count = static_cast<int>(event.Strength * 0.7f),
										  .Speed = 2.2f,
										  .Size = 0.26f,
										  .Life = 0.5f,
										  .Color = dust,
										  .Spread = 1.5f,
										  .Radius = 0.3f });
				break;
			case Kind::Dash:
				AddSpray(
					event.Position, { .Count = 14,
									  .Speed = 6.0f,
									  .Size = 0.14f,
									  .Color = Color::Hex(0xBFEFFF),
									  .Brightness = 1.5f,
									  .Direction = -event.Direction,
									  .Spread = 0.5f,
									  .Stretch = 0.04f });
				break;
			case Kind::Hit:
				AddFlash(event.Position, 3.6f, WithAlpha(wax, 0.8f), 0.12f);
				AddSpray(
					event.Position, { .Count = 14,
									  .Speed = 11.0f,
									  .Size = 0.13f,
									  .Life = 0.25f,
									  .Color = wax,
									  .Brightness = 2.5f,
									  .Direction = event.Direction,
									  .Spread = 0.9f,
									  .Stretch = 0.05f });
				AddSpray(
					event.Position, { .Count = 6,
									  .Speed = 5.0f,
									  .Size = 0.2f,
									  .Life = 0.6f,
									  .Color = Color::Hex(0xFF9B54),
									  .Direction = event.Direction,
									  .Spread = 1.0f,
									  .Gravity = 1.5f });
				Shake(0.12f);
				break;
			case Kind::Clang:
				AddFlash(event.Position, 1.8f, WithAlpha(wax, 0.8f), 0.1f);
				AddSpray(
					event.Position, { .Count = 9,
									  .Speed = 8.0f,
									  .Size = 0.09f,
									  .Life = 0.25f,
									  .Color = wax,
									  .Brightness = 2.5f,
									  .Direction = -event.Direction,
									  .Spread = 1.0f,
									  .Gravity = 1.0f,
									  .Stretch = 0.04f });
				Shake(0.05f);
				break;
			case Kind::Kill:
				AddFlash(event.Position, 5.0f, WithAlpha(fire, 0.8f), 0.2f);
				AddSpray(
					event.Position, { .Count = 26,
									  .Speed = 7.0f,
									  .Size = 0.2f,
									  .Life = 0.7f,
									  .Color = Color::Hex(0xFF9B54),
									  .Brightness = 1.6f,
									  .Gravity = 1.0f });
				Shake(0.2f);
				break;
			case Kind::Hurt:
				AddFlash(event.Position, 9.0f, WithAlpha(Color::White, 0.7f), 0.18f);
				AddSpray(
					event.Position, { .Count = 26,
									  .Speed = 9.0f,
									  .Size = 0.16f,
									  .Life = 0.5f,
									  .Color = wax,
									  .Brightness = 1.8f,
									  .Gravity = 1.0f });
				Shake(0.45f);
				break;
			case Kind::Heal:
				AddFlash(event.Position, 6.0f, WithAlpha(wax, 0.8f), 0.35f);
				AddSpray(
					event.Position,
					{ .Count = 24, .Speed = 4.0f, .Size = 0.14f, .Life = 0.7f, .Color = wax, .Brightness = 2.0f });
				break;
			case Kind::Cast:
				AddFlash(event.Position, 5.0f, WithAlpha(fire, 0.9f), 0.15f);
				Shake(0.18f);
				break;
			case Kind::FlareBurst:
				AddFlash(event.Position, 4.0f, WithAlpha(fire, 0.8f), 0.15f);
				AddSpray(
					event.Position,
					{ .Count = 22, .Speed = 7.0f, .Size = 0.2f, .Life = 0.4f, .Color = fire, .Brightness = 2.5f });
				break;
			case Kind::Spit:
			case Kind::GlobBurst:
				AddSpray(
					event.Position, { .Count = 10,
									  .Speed = 3.5f,
									  .Size = 0.14f,
									  .Life = 0.4f,
									  .Color = Color::Hex(0xB7F06C),
									  .Brightness = 1.3f,
									  .Gravity = 1.0f });
				break;
			case Kind::WindFound:
				if (m_Wind)
					m_Wind.Destroy();
				m_Wind = {};
				AddFlash(event.Position + glm::vec2(0.0f, 1.0f), 16.0f, Color::Hex(0xBFEFFF, 0.9f), 1.2f);
				AddSpray(
					event.Position + glm::vec2(0.0f, 1.0f), { .Count = 60,
															  .Speed = 6.0f,
															  .Size = 0.14f,
															  .Life = 1.4f,
															  .Color = Color::Hex(0xBFEFFF),
															  .Brightness = 2.0f });
				break;
			case Kind::Rest:
				AddFlash(event.Position + glm::vec2(0.4f, 1.8f), 8.0f, WithAlpha(fire, 0.7f), 0.6f);
				AddSpray(
					event.Position + glm::vec2(0.4f, 1.8f),
					{ .Count = 30, .Speed = 2.5f, .Size = 0.12f, .Life = 1.0f, .Color = fire, .Brightness = 2.0f });
				break;
			case Kind::Death:
				AddFlash(event.Position, 18.0f, WithAlpha(Color::White, 0.9f), 0.6f);
				AddSpray(
					event.Position,
					{ .Count = 90, .Speed = 8.0f, .Size = 0.2f, .Life = 1.6f, .Color = wax, .Brightness = 1.8f });
				Shake(0.6f);
				break;
			case Kind::QueenWakes: Shake(0.7f); break;
			case Kind::QueenLands:
				AddSpray(
					event.Position, { .Count = 40,
									  .Speed = 6.0f,
									  .Size = 0.45f,
									  .Life = 0.8f,
									  .Color = dust,
									  .Spread = 1.5f,
									  .Radius = 1.4f });
				Shake(0.55f);
				break;
			case Kind::QueenDies:
				AddFlash(event.Position, 26.0f, WithAlpha(Color::White, 1.0f), 0.7f);
				AddSpray(
					event.Position, { .Count = 140,
									  .Speed = 11.0f,
									  .Size = 0.24f,
									  .Life = 2.0f,
									  .Color = Color::Hex(0xF0A04E),
									  .Brightness = 2.0f,
									  .Radius = 0.8f });
				Shake(0.9f);
				break;
			case Kind::GatesMove:
				AddSpray(
					event.Position, { .Count = 16,
									  .Speed = 3.0f,
									  .Size = 0.35f,
									  .Life = 0.7f,
									  .Color = dust,
									  .Spread = 1.5f,
									  .Radius = 0.4f });
				Shake(0.3f);
				break;
			case Kind::BeaconLit:
				AddFlash(event.Position + glm::vec2(0.0f, 2.0f), 40.0f, WithAlpha(fire, 1.0f), 1.6f);
				Shake(0.5f);
				break;
			case Kind::RoomEntered:
			case Kind::Strike:
			case Kind::Thorns:
			case Kind::QueenAttacks: break;
		}
		// What is left of a small creature falls to the ground.
		if (event.Type == Kind::Kill)
		{
			for (const Entity entity : m_World.GetCreatures())
			{
				// It has moved a little since the strike.
				if (entity.Get<CreatureComponent>().IsAlive() || entity.GetChildren().IsEmpty() ||
					glm::distance(glm::vec2(entity.GetTransform().Position), event.Position) > 1.0f)
					continue;
				const Entity picture = *entity.GetChildren().begin();
				Entity copy = m_Scene.CreateEntity("Remains");
				copy.GetTransform() = picture.GetTransform();
				copy.GetTransform().Position = glm::vec3(event.Position, 0.0f);
				copy.Add<SpriteComponent>(picture.Get<SpriteComponent>());
				copy.Get<SpriteComponent>().Color = glm::vec4(0.45f, 0.45f, 0.5f, 1.0f);
				m_Remains.push_back({ .Picture = copy, .Velocity = event.Direction * 5.0f + glm::vec2(0.0f, 6.0f) });
				break;
			}
		}
	}

	// ---- One frame ------------------------------------------------------------------------------

	void WorldView::Update(float time, const HeroControls& controls)
	{
		m_Time += time;
		m_Look = controls.Look;
		UpdateHero(time);
		UpdateCreatures();
		UpdateShots();
		UpdateThings(time);
		UpdateHints(time);
	}

	void WorldView::UpdateHero(float time)
	{
		const HeroComponent& hero = m_World.GetHero();
		SpriteComponent& sprite = m_Hero.Get<SpriteComponent>();
		m_TimeSinceLanding += time;
		const float speed = std::abs(hero.Velocity.x);
		m_RunPhase = speed > 0.5f ? m_RunPhase + time * speed * 1.75f : 0.0f;
		const auto cycle = [&](float perSecond, int count) { return static_cast<int>(m_Time * perSecond) % count; };

		int picture = 0;
		bool isFlipped = hero.Direction < 0;
		const bool isStriking = hero.TimeSinceStrike < HeroComponent::StrikeTime;
		if (m_World.GetState() == World::State::Finding)
			picture = 29;
		else if (hero.HurtLeft > 0.0f || hero.IsDead() || m_World.GetState() == World::State::Stumbling)
			picture = 36 + cycle(12.0f, 2);
		else if (hero.DashLeft > 0.0f)
			picture = 20 + cycle(20.0f, 2);
		else if (hero.CastLeft > 0.0f)
			picture = 25;
		else if (hero.HealProgress > 0.05f)
			picture = 38 + cycle(10.0f, 2);
		else if (isStriking)
			picture = 24 + 4 * static_cast<int>(hero.Strike) +
					  std::min(static_cast<int>(hero.TimeSinceStrike / HeroComponent::StrikeTime * 4.0f), 3);
		else if (hero.IsSliding)
		{
			picture = 22 + cycle(8.0f, 2);
			isFlipped = hero.Wall > 0;
		}
		else if (!hero.IsOnGround)
			picture = hero.Velocity.y > 5.0f ? 16 : hero.Velocity.y > -4.0f ? 17 : 18 + cycle(10.0f, 2);
		else if (speed > 0.5f)
			picture = 8 + static_cast<int>(m_RunPhase) % 8;
		else if (m_TimeSinceLanding < 0.12f)
			picture = m_TimeSinceLanding < 0.06f ? 6 : 7;
		else
			picture = cycle(4.0f, 24) < 19 ? cycle(4.0f, 5) : cycle(4.0f, 24) == 23 ? 5 : cycle(4.0f, 5);
		sprite.Picture = picture;
		sprite.IsFlipped = isFlipped;
		// It blinks while nothing can hurt it.
		const bool isDark = hero.SafeLeft > 0.0f && hero.HurtLeft <= 0.0f && std::sin(hero.SafeLeft * 40.0f) > 0.2f;
		sprite.Color = m_World.GetState() == World::State::Dying ? Color::Transparent
					   : isDark									 ? glm::vec4(0.25f, 0.25f, 0.35f, 1.0f)
																 : Color::White;
		// Fast movement makes it longer.
		TransformComponent& place = m_Hero.GetTransform();
		const float stretch = hero.IsOnGround ? 0.0f : std::clamp(std::abs(hero.Velocity.y) * 0.004f, 0.0f, 0.07f);
		place.Scale = { 2.25f * (1.0f - stretch), 2.25f * (1.0f + stretch), 1.0f };

		m_HeroGlow.Get<SpriteComponent>().Color.a =
			m_World.GetState() == World::State::Dying
				? 0.0f
				: 0.13f + 0.02f * std::sin(m_Time * 9.0f) * std::sin(m_Time * 3.7f);
		m_DashTrail.Get<ParticleEmitterComponent>().IsEmitting = hero.DashLeft > 0.0f;
		m_SlideDust.Get<ParticleEmitterComponent>().IsEmitting = hero.IsSliding;
		m_SlideDust.GetTransform().Position.x = static_cast<float>(hero.Wall) * 0.3f;
		m_HealGlow.Get<ParticleEmitterComponent>().IsEmitting = hero.HealProgress > 0.0f;

		SpriteComponent& slash = m_Slash.Get<SpriteComponent>();
		const float part = (hero.TimeSinceStrike - 0.02f) / 0.17f;
		slash.Color = part >= 0.0f && part < 1.0f && !hero.IsDead() ? glm::vec4(1.35f, 1.3f, 1.2f, 1.0f - part * part)
																	: Color::Transparent;
		slash.Picture = std::clamp(static_cast<int>(part * 4.0f), 0, 3);
		TransformComponent& hand = m_Slash.GetTransform();
		const float side = static_cast<float>(hero.Direction);
		// The other way every second time, so it does not look like a machine.
		const float turn = hero.Strikes % 2 == 0 ? 1.0f : -1.0f;
		switch (hero.Strike)
		{
			case HeroComponent::StrikeKind::Forward:
				hand.Position = { side * 0.42f, 0.0f, 0.0f };
				hand.Rotation = Turn(side < 0.0f ? Pi : 0.0f);
				break;
			case HeroComponent::StrikeKind::Up:
				hand.Position = { 0.0f, 0.45f, 0.0f };
				hand.Rotation = Turn(Pi * 0.5f);
				break;
			case HeroComponent::StrikeKind::Down:
				hand.Position = { 0.0f, -0.42f, 0.0f };
				hand.Rotation = Turn(-Pi * 0.5f);
				break;
		}
		hand.Scale = { 2.7f, 2.7f * turn * (side < 0.0f ? -1.0f : 1.0f), 1.0f };
	}

	void WorldView::UpdateCreatures()
	{
		using Kind = CreatureComponent::Kind;
		using Mood = CreatureComponent::Mood;
		for (const Entity entity : m_World.GetCreatures())
		{
			const CreatureComponent& creature = entity.Get<CreatureComponent>();
			if (entity.GetChildren().IsEmpty())
			{
				struct Look
				{
						std::string_view Name;
						float Height;
						float Y;
						int Columns;
						int Rows;
				};
				static constexpr std::array<Look, 4> looks = { { { "Creeper", 1.0f, 0.12f, 6, 1 },
																 { "Moth", 1.9f, 0.18f, 4, 2 },
																 { "Spitter", 1.4f, 0.14f, 6, 1 },
																 { "Queen", 5.0f, 0.3f, 4, 2 } } };
				const Look& look = looks[static_cast<size_t>(creature.Type)];
				Entity picture =
					AddPicture(look.Name, { 0.0f, look.Y }, look.Height, Layer::Creatures, Color::White, entity);
				picture.Get<SpriteComponent>().Columns = look.Columns;
				picture.Get<SpriteComponent>().Rows = look.Rows;
			}
			const Entity picture = *entity.GetChildren().begin();
			SpriteComponent& sprite = picture.Get<SpriteComponent>();
			TransformComponent& place = picture.GetTransform();
			sprite.IsFlipped = creature.Direction < 0;
			const auto cycle = [&](float perSecond, int count)
			{ return static_cast<int>(creature.Age * perSecond) % count; };
			switch (creature.Type)
			{
				case Kind::Creeper: sprite.Picture = cycle(10.0f, 6); break;
				case Kind::Moth:
					sprite.Picture =
						creature.State == Mood::Follow ? (cycle(24.0f, 6) == 5 ? 6 : cycle(24.0f, 6)) : cycle(15.0f, 6);
					place.Rotation = Turn(std::clamp(-creature.Velocity.x * 0.05f, -0.3f, 0.3f));
					break;
				case Kind::Spitter:
					sprite.Picture = creature.State == Mood::Aim
										 ? 2 + std::min(static_cast<int>(creature.Time * 6.0f), 1)
									 : creature.Time < 0.25f && creature.Age > 1.0f ? 4
									 : creature.Time < 0.4f && creature.Age > 1.0f	? 5
																					: cycle(2.0f, 2);
					break;
				case Kind::Queen:
				{
					sprite.IsFlipped = false;
					const bool isAsleep = creature.State == Mood::Calm;
					const bool isDazed = creature.State == Mood::Dazed || creature.State == Mood::Dying;
					const bool isDiving = creature.State == Mood::Attack ||
										  (creature.State == Mood::Aim && creature.Next == Mood::Attack);
					sprite.Picture = isDazed	? 7
									 : isDiving ? 6
									 : isAsleep ? 3
												: cycle(creature.State == Mood::Sweep ? 22.0f : 13.0f, 6);
					place.Rotation = Turn(
						creature.State == Mood::Sweep	? static_cast<float>(-creature.Direction) * 0.5f
						: creature.State == Mood::Dying ? std::sin(creature.Time * 40.0f) * 0.07f
														: std::clamp(-creature.Velocity.x * 0.02f, -0.2f, 0.2f));
					// She shivers before she attacks.
					const bool isShivering = creature.State == Mood::Aim || creature.State == Mood::Wake;
					place.Position.x = isShivering ? std::sin(creature.Age * 75.0f) * 0.06f : 0.0f;
					break;
				}
			}
			const bool isWhite = creature.TimeSinceHit < 0.09f ||
								 (creature.State == Mood::Dying && std::sin(creature.Time * 30.0f) > 0.4f);
			const float light = creature.Type == Kind::Queen && creature.State == Mood::Calm ? 0.35f : 0.92f;
			sprite.Color = isWhite ? glm::vec4(5.0f, 4.6f, 4.0f, 1.0f) : glm::vec4(light, light, light, 1.0f);
		}
	}

	void WorldView::UpdateShots()
	{
		for (const Entity entity : m_World.GetShots())
		{
			const ShotComponent& shot = entity.Get<ShotComponent>();
			if (entity.GetChildren().IsEmpty())
			{
				const glm::vec4 light = shot.IsFlare ? Color::Hex(0xFFA23C, 0.75f) : Color::Hex(0xB7F06C, 0.3f);
				if (shot.IsFlare)
				{
					Entity picture = AddPicture(
						"Glow", { 0.0f, 0.0f }, 1.5f, Layer::Shots, glm::vec4(3.0f, 2.2f, 1.2f, 1.0f), entity);
					picture.GetTransform().Scale.x = 2.6f;
					picture.Get<SpriteComponent>().IsAdditive = true;
				}
				else
					AddPicture("Glob", { 0.0f, 0.0f }, 0.62f, Layer::Shots, Color::White, entity);
				AddPicture("Glow", { 0.0f, 0.0f }, shot.IsFlare ? 7.0f : 2.0f, Layer::Glow, light, entity)
					.Get<SpriteComponent>()
					.IsAdditive = true;
				Entity trail = m_Scene.CreateEntity("Trail", entity);
				trail.Add<ParticleEmitterComponent>({ .Rate = shot.IsFlare ? 160.0f : 25.0f,
													  .Lifetime = shot.IsFlare ? 0.4f : 0.3f,
													  .Speed = 1.0f,
													  .Spread = Pi,
													  .Radius = shot.IsFlare ? 0.3f : 0.05f,
													  .StartSize = shot.IsFlare ? 0.5f : 0.14f,
													  .EndSize = 0.04f,
													  .StartColor = WithAlpha(light, 0.6f),
													  .EndColor = WithAlpha(light, 0.0f),
													  .Brightness = shot.IsFlare ? 2.0f : 1.0f,
													  .IsAdditive = true,
													  .Layer = Layer::Shots });
			}
		}
	}

	void WorldView::UpdateThings(float time)
	{
		const Progress& progress = m_World.GetProgress();
		// The lantern burns where the hero would wake up.
		const bool isLit = progress.Room == m_World.GetRoom().GetName() || m_World.GetRoom().GetName() == "title";
		for (size_t i = 0; i < m_Lanterns.size(); i++)
		{
			m_Lanterns[i].Get<SpriteComponent>().Picture = isLit ? 1 : 0;
			float& alpha = m_LanternGlows[i].Get<SpriteComponent>().Color.a;
			const float flicker = 0.42f + 0.03f * std::sin(m_Time * 7.0f) * std::sin(m_Time * 2.3f);
			alpha = glm::mix(alpha, isLit ? flicker : 0.0f, GetPart(4.0f, time));
		}
		if (m_Wind)
			m_Wind.GetTransform().Position.y =
				m_World.GetRoom().Find('W')->Position.y + 1.0f + 0.12f * std::sin(m_Time * 2.2f);
		size_t gate = 0;
		for (const Room::Thing& thing : m_World.GetRoom().GetThings())
		{
			if (thing.Letter != 'G' || gate >= m_Gates.size())
				continue;
			float& y = m_Gates[gate++].GetTransform().Position.y;
			const float wanted = thing.Position.y + (m_World.AreGatesClosed() ? 2.0f : 6.2f);
			y = glm::mix(y, wanted, GetPart(m_World.AreGatesClosed() ? 18.0f : 3.0f, time));
		}
		if (m_Fires.size() == 2)
		{
			m_Fires[0].Get<ParticleEmitterComponent>().IsEmitting = progress.IsFinished;
			float& alpha = m_Fires[1].Get<SpriteComponent>().Color.a;
			alpha = glm::mix(alpha, progress.IsFinished ? 0.65f : 0.0f, GetPart(1.5f, time));
		}
		std::erase_if(
			m_Remains,
			[&](Remains& remains)
			{
				remains.Age += time;
				remains.Velocity.y -= 30.0f * time;
				TransformComponent& place = remains.Picture.GetTransform();
				const glm::vec2 step = remains.Velocity * time;
				const Room& room = m_World.GetRoom();
				const auto isRock = [&](const glm::vec2& at)
				{ return room.IsRock(static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y - 0.3f))); };
				if (isRock(glm::vec2(place.Position) + step))
					remains.Velocity = { remains.Velocity.x * 0.3f, std::abs(remains.Velocity.y) * 0.25f };
				else
				{
					place.Position += glm::vec3(step, 0.0f);
					place.Rotation = Turn(remains.Velocity.x > 0.0f ? -time * 9.0f : time * 9.0f) * place.Rotation;
				}
				remains.Picture.Get<SpriteComponent>().Color.a = 1.0f - glm::smoothstep(1.0f, 1.8f, remains.Age);
				if (remains.Age < 1.8f)
					return false;
				remains.Picture.Destroy();
				return true;
			});
		std::erase_if(
			m_Flashes,
			[&](Flash& flash)
			{
				flash.Age += time;
				const float part = flash.Age / flash.Life;
				if (part >= 1.0f)
				{
					flash.Picture.Destroy();
					return true;
				}
				flash.Picture.Get<SpriteComponent>().Color.a = flash.Color.a * (1.0f - part);
				const float size = flash.Size * (0.7f + 0.3f * std::sqrt(part));
				flash.Picture.GetTransform().Scale = { size, size, 1.0f };
				return false;
			});
	}

	void WorldView::UpdateHints(float time)
	{
		for (Hint& hint : m_Hints)
		{
			const glm::vec2 way = glm::abs(m_World.GetHeroPosition() - hint.Position);
			// The name of the room comes first.
			const bool isNear = m_Options.HasHints && m_Time > 4.0f && way.x < 5.0f && way.y < 4.5f;
			hint.Strength = glm::mix(hint.Strength, isNear ? 1.0f : 0.0f, GetPart(5.0f, time));
			hint.Text.Get<TextComponent>().Color.a = hint.Strength;
			hint.Shadow.Get<SpriteComponent>().Color.a = hint.Strength * 0.85f;
		}
	}

	void WorldView::UpdateCamera(float time)
	{
		const HeroComponent& hero = m_World.GetHero();
		const glm::vec2 place(m_World.GetHeroEntity().GetSmoothTransform()[3]);
		const glm::vec2 size(m_World.GetRoom().GetSize());
		const Window& window = Application::Get().GetWindow();
		const float ratio = static_cast<float>(std::max(window.GetFramebufferWidth(), 1u)) /
							static_cast<float>(std::max(window.GetFramebufferHeight(), 1u));
		const glm::vec2 half(ViewHeight * 0.5f * ratio, ViewHeight * 0.5f);

		// Somebody who stands still can look up and down.
		const bool isLooking = std::abs(m_Look) > 0.5f && hero.IsOnGround && std::abs(hero.Velocity.x) < 0.1f;
		m_LookTime = isLooking ? m_LookTime + time : 0.0f;
		glm::vec2 target = place + glm::vec2(static_cast<float>(hero.Direction) * 1.3f, 1.3f);
		if (m_LookTime > 0.7f)
			target.y += m_Look > 0.0f ? 3.6f : -4.2f;
		// Long falls: what is below matters.
		if (hero.Velocity.y < -14.0f)
			target.y -= 1.8f;
		for (int axis = 0; axis < 2; axis++)
			target[axis] = size[axis] < half[axis] * 2.0f
							   ? size[axis] * 0.5f
							   : std::clamp(target[axis], half[axis], size[axis] - half[axis]);
		if (m_World.GetRoom().GetName() == "title")
			target = glm::vec2(24.6f + 0.5f * std::sin(m_Time * 0.13f), 8.0f + 0.15f * std::sin(m_Time * 0.21f));
		if (!m_HasCameraPlace)
			m_CameraPlace = target;
		m_HasCameraPlace = true;
		m_CameraPlace.x = glm::mix(m_CameraPlace.x, target.x, GetPart(5.0f, time));
		m_CameraPlace.y = glm::mix(m_CameraPlace.y, target.y, GetPart(6.0f, time));

		m_Shake = std::max(m_Shake - time * 1.4f, 0.0f);
		glm::vec2 shake(0.0f);
		if (m_Options.HasCameraShake)
			shake = glm::vec2(std::sin(m_Time * 71.0f), std::sin(m_Time * 93.0f + 1.0f)) * m_Shake * 0.45f;
		const glm::vec2 eye = m_CameraPlace + shake;
		m_Camera.GetTransform().Position = glm::vec3(eye, 0.0f);

		m_Light.GetTransform().Position = glm::vec3(eye + glm::vec2(0.0f, 1.0f), 0.0f);
		m_Dust.GetTransform().Position = glm::vec3(eye, 0.0f);
		const float middle = size.y * 0.5f;
		for (Backdrop& backdrop : m_Backdrops)
		{
			const float start = eye.x * backdrop.Follow + m_Time * backdrop.Drift;
			const float first = std::round((eye.x - start) / backdrop.Width) - 1.0f;
			for (size_t i = 0; i < backdrop.Parts.size(); i++)
			{
				glm::vec3& position = backdrop.Parts[i].GetTransform().Position;
				position.x = start + (first + static_cast<float>(i)) * backdrop.Width;
				// Up and down they move only a little, so their ends stay outside of the view.
				position.y =
					eye.y + backdrop.Y - (eye.y - middle) * std::min(0.12f, 3.0f / size.y) * (1.0f - backdrop.Follow);
			}
		}
	}

}
