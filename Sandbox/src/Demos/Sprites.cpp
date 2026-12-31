// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Sprites.h"

#include <glm/glm.hpp>
#include <imgui.h>

#include <format>

using namespace Engine;

Sprites::Sprites(int count) : Layer("Sprites"), m_Count(count)
{
	m_Camera.Height = m_HalfArea.y * 2.0f;
}

void Sprites::OnAttach()
{
	if (const std::optional<Image> image = Image::Load(FileSystem::GetAssetPath("sandbox/textures/Coins.png")))
		m_CoinSheet = SpriteSheet(Device::Get().CreateTexture(*image, true, "Coins"), { 32, 32 }, Filter::Nearest);
	SetCount(static_cast<size_t>(m_Count));
}

void Sprites::SetCount(size_t count)
{
	m_Coins.resize(std::min(count, m_Coins.size()));
	while (m_Coins.size() < count)
	{
		Coin coin;
		coin.Position = m_HalfArea * glm::vec2(m_Random.Range(-1.0f, 1.0f), m_Random.Range(-1.0f, 1.0f));
		coin.OldPosition = coin.Position;
		coin.Velocity = m_Random.Direction2D() * m_Random.Range(1.0f, 4.0f);
		coin.Size = m_Random.Range(0.3f, 0.7f);
		coin.StartTime = m_Random.Float();
		m_Coins.push_back(coin);
	}
}

void Sprites::OnFixedUpdate(Timestep step)
{
	for (Coin& coin : m_Coins)
	{
		coin.OldPosition = coin.Position;
		coin.Position += coin.Velocity * step.GetSeconds();
		for (int axis = 0; axis < 2; axis++)
		{
			// Turn around at the edge, but only when the coin moves towards it.
			if (coin.Position[axis] * glm::sign(coin.Velocity[axis]) > m_HalfArea[axis] - coin.Size * 0.5f)
				coin.Velocity[axis] = -coin.Velocity[axis];
		}
	}
}

void Sprites::OnUpdate(Timestep timestep)
{
	m_Time += timestep;
	const Window& window = Application::Get().GetWindow();
	const glm::vec2 windowSize = { window.GetWidth(), window.GetHeight() };
	m_HalfArea.x = m_HalfArea.y * windowSize.x / windowSize.y;

	m_Renderer.Begin(m_Camera, { .ClearColor = Color::Hex(0x20283C), .Name = "Coins" });
	const float interpolation = Application::Get().GetInterpolation();
	for (const Coin& coin : m_Coins)
	{
		m_Renderer.DrawSprite(
			{ .Position = glm::mix(coin.OldPosition, coin.Position, interpolation), .Size = glm::vec2(coin.Size) },
			m_CoinSheet.Get(m_Turning.GetPicture(m_Time + coin.StartTime)));
	}

	const glm::vec2 mouse = m_Camera.ScreenToWorld(Input::GetMousePosition(), windowSize);
	m_Renderer.DrawCircle(mouse, 0.4f, { .Color = Color::Hex(0x60D0FF), .Outline = 0.08f });
	DrawInterface();
	m_Renderer.End();
}

void Sprites::DrawInterface()
{
	const Font& font = *Renderer::GetDefaultFont();
	const glm::vec2 center = { 0.0f, 7.4f };
	m_Renderer.DrawRectangle(
		{ .Position = center, .Size = { 11.0f, 2.2f } },
		{ .Color = Color::Hex(0x101522, 0.85f), .CornerRadius = 0.5f });
	m_Renderer.DrawRectangle(
		{ .Position = center, .Size = { 11.0f, 2.2f } },
		{ .Color = Color::Hex(0xF7BE30), .CornerRadius = 0.5f, .Outline = 0.06f });
	m_Renderer.DrawText(
		font, std::format("{} coins", m_Coins.size()), center + glm::vec2(0.0f, 0.1f),
		{ .Color = Color::Hex(0xF7BE30), .Size = 1.0f, .Alignment = TextAlignment::Center });
	m_Renderer.DrawText(
		font, "One draw call for everything", center - glm::vec2(0.0f, 0.75f),
		{ .Size = 0.55f, .Alignment = TextAlignment::Center });
}

void Sprites::OnImGuiRender()
{
	ImGui::SetNextWindowPos({ 10.0f, 600.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Sprites", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		if (ImGui::SliderInt(
				"Coins", &m_Count, 0, 100'000, "%d", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp))
			SetCount(static_cast<size_t>(m_Count));
		ImGui::SliderFloat("Camera height", &m_Camera.Height, 1.0f, 40.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::SliderAngle("Camera rotation", &m_Camera.Rotation);
	}
	ImGui::End();
}
