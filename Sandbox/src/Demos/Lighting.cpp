// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Lighting.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>

using namespace Engine;

namespace
{

	constexpr uint32_t ImageSize = 512;
	constexpr std::array LampColors = { 0xFFB060u, 0xFF6040u, 0x60A0FFu, 0x70FFA0u };

	uint8_t ToByte(float value)
	{
		return static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
	}

	// A number from 0 to 1 that is always the same for a tile.
	float GetTileValue(uint32_t x, uint32_t y)
	{
		return Random(x * 7919 + y * 104729).Float();
	}

	// 0 in the gap between two tiles, 1 on a tile
	float GetTileHeight(uint32_t x, uint32_t y, uint32_t tileSize)
	{
		const auto getEdge = [&](uint32_t position)
		{
			const float inside = static_cast<float>(position % tileSize) + 0.5f;
			return std::min(inside, static_cast<float>(tileSize) - inside);
		};
		return glm::smoothstep(1.5f, 5.0f, std::min(getEdge(x), getEdge(y)));
	}

	// Fills an image with a function that returns the color of a pixel.
	template <typename Function>
	Image CreateImage(uint32_t channels, const Function& function)
	{
		Image image(ImageSize, ImageSize, channels);
		for (uint32_t y = 0; y < ImageSize; y++)
		{
			for (uint32_t x = 0; x < ImageSize; x++)
			{
				const glm::vec4 color = function(x, y);
				for (uint32_t i = 0; i < channels; i++)
					image.GetPixel(x, y)[i] = ToByte(color[static_cast<int>(i)]);
			}
		}
		return image;
	}

	Ref<Material> CreateTiles()
	{
		constexpr uint32_t tileSize = ImageSize / 4;
		const Image colors = CreateImage(
			4,
			[](uint32_t x, uint32_t y)
			{
				const float value = 0.62f + GetTileValue(x / tileSize, y / tileSize) * 0.16f;
				const float height = GetTileHeight(x, y, tileSize);
				return glm::vec4(glm::vec3(value, value * 0.96f, value * 0.9f) * glm::mix(0.45f, 1.0f, height), 1.0f);
			});
		// Occlusion, roughness, metallic
		const Image surface = CreateImage(
			4,
			[](uint32_t x, uint32_t y)
			{
				const float height = GetTileHeight(x, y, tileSize);
				const float roughness = 0.25f + GetTileValue(x / tileSize + 17, y / tileSize) * 0.35f;
				return glm::vec4(glm::mix(0.5f, 1.0f, height), glm::mix(0.95f, roughness, height), 0.0f, 1.0f);
			});
		const Image normals = CreateImage(
			4,
			[](uint32_t x, uint32_t y)
			{
				const auto getHeight = [&](uint32_t addX, uint32_t addY)
				{
					return GetTileHeight(
						(x + addX + ImageSize) % ImageSize, (y + addY + ImageSize) % ImageSize, tileSize);
				};
				// The direction in which the height falls. Green points up in the image.
				const float changeX = getHeight(~0u, 0) - getHeight(1, 0);
				const float changeY = getHeight(0, 1) - getHeight(0, ~0u);
				const glm::vec3 normal = glm::normalize(glm::vec3(changeX, changeY, 0.6f));
				return glm::vec4(normal * 0.5f + 0.5f, 1.0f);
			});

		Device& device = Device::Get();
		return CreateRef<Material>(Material{
			.Name = "Tiles",
			.BaseColorImage = device.CreateTexture(colors, true, "Tile colors"),
			.Roughness = 1.0f,
			.SurfaceImage = device.CreateTexture(surface, false, "Tile surface"),
			.NormalImage = device.CreateTexture(normals, false, "Tile normals"),
		});
	}

	// Bars with holes between them
	Ref<Material> CreateFence()
	{
		const Image colors = CreateImage(
			4,
			[](uint32_t x, uint32_t y)
			{
				constexpr uint32_t cell = ImageSize / 8;
				const bool isBar = (x + y) % cell < 10 || (x + ImageSize - y) % cell < 10;
				return glm::vec4(0.35f, 0.36f, 0.38f, isBar ? 1.0f : 0.0f);
			});
		return CreateRef<Material>(Material{
			.Name = "Fence",
			.BaseColorImage = Device::Get().CreateTexture(colors, true, "Fence"),
			.Metallic = 1.0f,
			.Roughness = 0.4f,
			.Alpha = AlphaMode::Mask,
			.IsDoubleSided = true,
		});
	}

}

void Lighting::OnAttach()
{
	m_Box = CreateRef<Mesh>(CreateBox(), "Box");
	m_Sphere = CreateRef<Mesh>(CreateSphere(1.0f, 48), "Sphere");
	m_Column = CreateRef<Mesh>(CreateCylinder(0.35f, 5.0f, 32), "Column");
	CreateMaterials();
	BuildCourtyard();
	m_View.Sky.Clouds = 0.4f;
}

void Lighting::CreateMaterials()
{
	m_Tiles = CreateTiles();
	m_Fence = CreateFence();
	m_Stone = CreateRef<Material>(Material{ .Name = "Stone", .BaseColor = Color::Hex(0xC8BCA8), .Roughness = 0.75f });
	m_Gold = CreateRef<Material>(
		Material{ .Name = "Gold", .BaseColor = Color::Hex(0xFFC860), .Metallic = 1.0f, .Roughness = 0.15f });
	m_Paint = CreateRef<Material>(Material{
		.Name = "Paint",
		.BaseColor = Color::Hex(0xB01818),
		.Metallic = 0.4f,
		.Roughness = 0.45f,
		.Clearcoat = 1.0f,
	});
	m_Glass = CreateRef<Material>(Material{
		.Name = "Glass",
		.BaseColor = Color::Hex(0x80C8E0, 0.2f),
		.Roughness = 0.05f,
		.Alpha = AlphaMode::Blend,
		.IsDoubleSided = true,
	});
	for (const uint32_t color : LampColors)
		m_Lamps.push_back(
			CreateRef<Material>(Material{
				.Name = "Lamp", .BaseColor = Color::Black, .Emissive = glm::vec3(Color::Hex(color)) * 8.0f }));
}

void Lighting::Place(
	const Ref<Mesh>& mesh, const Ref<Material>& material, const glm::vec3& position, const glm::vec3& scale, float turn)
{
	glm::mat4 transform = glm::translate(glm::mat4(1.0f), position);
	transform = glm::rotate(transform, turn, glm::vec3(0.0f, 1.0f, 0.0f));
	m_Objects.push_back({ mesh, material, glm::scale(transform, scale) });
}

void Lighting::BuildCourtyard()
{
	// Four images of 2x2 meters per plane, so the tiles are half a meter wide
	MeshData ground = CreatePlane({ 60.0f, 60.0f });
	for (MeshVertex& vertex : ground.Vertices)
		vertex.UV *= 30.0f;
	Place(CreateRef<Mesh>(ground, "Ground"), m_Tiles, { 0.0f, 0.0f, 0.0f });

	for (int side = 0; side < 4; side++)
	{
		const float turn = glm::half_pi<float>() * static_cast<float>(side);
		const glm::mat3 rotation = glm::rotate(glm::mat4(1.0f), turn, glm::vec3(0.0f, 1.0f, 0.0f));
		for (int i = 0; i < 6; i++)
		{
			const glm::vec3 position = { static_cast<float>(i) * 4.0f - 10.0f, 0.0f, -12.0f };
			Place(m_Column, m_Stone, rotation * (position + glm::vec3(0.0f, 2.9f, 0.0f)));
			Place(m_Box, m_Stone, rotation * (position + glm::vec3(0.0f, 0.2f, 0.0f)), { 1.0f, 0.4f, 1.0f }, turn);
			Place(m_Box, m_Stone, rotation * (position + glm::vec3(0.0f, 5.5f, 0.0f)), { 1.0f, 0.3f, 1.0f }, turn);
		}
		Place(m_Box, m_Stone, rotation * glm::vec3(0.0f, 6.0f, -12.0f), { 25.0f, 0.7f, 1.2f }, turn);
	}

	for (int step = 0; step < 3; step++)
	{
		const float size = 6.0f - static_cast<float>(step) * 1.4f;
		Place(m_Box, m_Stone, { 0.0f, 0.15f + static_cast<float>(step) * 0.3f, 0.0f }, { size, 0.3f, size });
	}
	Place(m_Sphere, m_Gold, { 0.0f, 2.2f, 0.0f }, glm::vec3(1.3f));
	Place(m_Sphere, m_Paint, { 4.5f, 0.8f, 3.0f }, glm::vec3(0.8f));
	Place(m_Box, m_Paint, { -4.5f, 0.75f, 3.5f }, glm::vec3(1.5f), 0.5f);

	MeshData panel = CreateBox({ 4.0f, 2.5f, 0.02f });
	const Ref<Mesh> panelMesh = CreateRef<Mesh>(panel, "Panel");
	Place(panelMesh, m_Fence, { -6.0f, 1.25f, -5.0f }, glm::vec3(1.0f), 0.6f);
	Place(panelMesh, m_Glass, { 6.0f, 1.25f, -4.0f }, glm::vec3(1.0f), -0.5f);
	Place(panelMesh, m_Glass, { 7.0f, 1.25f, -2.0f }, glm::vec3(1.0f), -0.8f);
}

void Lighting::AddLights()
{
	// Lamps switch on in the evening.
	const float night = 1.0f - glm::smoothstep(0.0f, 12.0f, m_SunHeight);
	if (night <= 0.0f)
		return;

	for (int i = 0; i < m_LampCount; i++)
	{
		const float part = static_cast<float>(i) / static_cast<float>(m_LampCount);
		const float angle = part * glm::two_pi<float>() * 3.0f + m_Time * 0.1f;
		const float radius = 4.0f + part * 11.0f;
		const glm::vec3 position = { std::cos(angle) * radius, 0.6f + 0.3f * std::sin(m_Time + part * 40.0f),
									 std::sin(angle) * radius };
		const size_t kind = static_cast<size_t>(i) % LampColors.size();
		const glm::vec3 color = Color::Hex(LampColors[kind]);
		m_Renderer.AddLight(PointLight{ .Position = position, .Color = color, .Intensity = night, .Range = 5.0f });
		const glm::mat4 transform = glm::scale(glm::translate(glm::mat4(1.0f), position), glm::vec3(0.06f));
		m_Renderer.DrawMesh(m_Sphere, transform, { .Material = m_Lamps[kind], .CastsShadow = false });
	}
	for (const float side : { -1.0f, 1.0f })
	{
		const glm::vec3 position = { side * 6.0f, 5.5f, 6.0f };
		m_Renderer.AddLight(
			SpotLight{
				.Position = position,
				.Direction = glm::vec3(0.0f, 2.0f, 0.0f) - position,
				.Color = Color::Hex(0xFFE8D0),
				.Intensity = 60.0f * night,
				.Range = 25.0f,
				.InnerAngle = glm::radians(10.0f),
				.OuterAngle = glm::radians(18.0f),
			});
	}
}

void Lighting::DrawHelpers()
{
	m_Lines.Clear();
	for (const Object& object : m_Objects)
		m_Lines.AddBox(object.Mesh->GetBounds().Transform(object.Transform), { 1.0f, 0.6f, 0.0f });
	m_Lines.AddAxes(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 4.0f, 0.0f)));
	m_Renderer.DrawLines(m_Lines);
}

void Lighting::Render(const Framebuffer* target)
{
	const float angle = 0.7f + m_Time * 0.05f;
	m_Camera.Position = { std::sin(angle) * 13.0f, 4.2f, std::cos(angle) * 13.0f };
	m_Camera.LookAt({ 0.0f, 2.0f, 0.0f });

	const float height = glm::radians(m_SunHeight);
	m_View.Target = target;
	m_View.Sun.Direction = { -0.8f * std::cos(height), -std::sin(height), -0.6f * std::cos(height) };
	// The low sun is red, and it fades out at the horizon.
	m_View.Sun.Color = glm::mix(
		glm::vec3(Color::Hex(0xFF7A30)), glm::vec3(1.0f, 0.96f, 0.9f), glm::smoothstep(0.0f, 25.0f, m_SunHeight));
	m_View.Sun.Intensity = 1.2f * glm::smoothstep(-6.0f, 6.0f, m_SunHeight);

	m_Renderer.Begin(m_Camera, m_View);
	for (const Object& object : m_Objects)
		m_Renderer.DrawMesh(object.Mesh, object.Transform, { .Material = object.Material });
	AddLights();
	if (m_ShowsHelpers)
		DrawHelpers();
	m_Renderer.End();
}

void Lighting::OnUpdate(Timestep timestep)
{
	if (m_IsCameraMoving)
		m_Time += timestep;
	Render(nullptr);
}

void Lighting::SetQuality(int quality)
{
	const std::array settings = { RenderSettings::Low(), RenderSettings::Medium(), RenderSettings::High() };
	m_Quality = std::clamp(quality, 0, 2);
	m_Renderer.Settings = settings[static_cast<size_t>(m_Quality)];
}

void Lighting::OnImGuiRender()
{
	ImGui::SetNextWindowPos({ 10.0f, 420.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Lighting", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		constexpr ImGuiSliderFlags clamp = ImGuiSliderFlags_AlwaysClamp;
		if (ImGui::Combo("Quality", &m_Quality, "Low\0Medium\0High\0"))
			SetQuality(m_Quality);
		ImGui::SliderFloat("Sun height", &m_SunHeight, -10.0f, 80.0f, "%.0f degrees", clamp);
		ImGui::SliderFloat("Clouds", &m_View.Sky.Clouds, 0.0f, 1.0f, "%.2f", clamp);
		ImGui::SliderFloat("Haze", &m_View.Sky.Haze, 0.0f, 10.0f, "%.1f", clamp);
		ImGui::SliderFloat("Exposure", &m_View.Exposure, 0.1f, 8.0f, "%.2f", clamp);
		ImGui::SliderFloat("Bloom", &m_View.Bloom, 0.0f, 0.5f, "%.2f", clamp);
		int toneMapping = static_cast<int>(m_View.ToneMapping);
		if (ImGui::Combo("Tone mapping", &toneMapping, "None\0Film\0Neutral\0"))
			m_View.ToneMapping = static_cast<ToneMapping>(toneMapping);
		ImGui::SliderInt("Lamps", &m_LampCount, 0, 500, "%d", clamp);
		ImGui::Checkbox("Move the camera", &m_IsCameraMoving);
		ImGui::Checkbox("Show bounds", &m_ShowsHelpers);
		const Renderer3DStatistics& statistics = m_Renderer.GetStatistics();
		ImGui::Text(
			"%u of %u meshes visible, %u lights", statistics.VisibleParts, statistics.MeshParts, statistics.Lights);
	}
	ImGui::End();
}
