// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Materials.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

using namespace Engine;

static constexpr int Count = 7;

void Materials::OnAttach()
{
	m_Sphere = CreateRef<Mesh>(CreateSphere(0.45f, 64), "Sphere");
	m_Ground = CreateRef<Mesh>(CreatePlane({ 40.0f, 40.0f }), "Ground");

	for (int i = 0; i < Count; i++)
	{
		const float roughness = static_cast<float>(i) / (Count - 1);
		m_Metals.push_back(
			CreateRef<Material>(
				Material{ .BaseColor = Color::Hex(0xFFC356), .Metallic = 1.0f, .Roughness = roughness }));
		m_Plastics.push_back(
			CreateRef<Material>(Material{ .BaseColor = Color::Hex(0xC02020), .Roughness = roughness }));
		m_Paints.push_back(
			CreateRef<Material>(Material{
				.BaseColor = Color::Hex(0x1040C0), .Metallic = 0.6f, .Roughness = 0.5f, .Clearcoat = roughness }));
	}
	m_GroundMaterial = CreateRef<Material>(Material{ .BaseColor = Color::Hex(0x808080), .Roughness = 0.8f });
}

void Materials::Render(const Framebuffer* target)
{
	m_Camera.Position = glm::vec3(glm::sin(m_Angle) * 7.0f, 3.5f, glm::cos(m_Angle) * 7.0f);
	m_Camera.FieldOfView = glm::radians(50.0f);
	m_Camera.LookAt({ 0.0f, 1.2f, 0.0f });

	m_View.Target = target;
	m_Renderer.Begin(m_Camera, m_View);
	const auto drawAt = [&](const Ref<Mesh>& mesh, const glm::vec3& position, const Ref<Material>& material)
	{ m_Renderer.DrawMesh(mesh, glm::translate(glm::mat4(1.0f), position), { .Material = material }); };
	for (int i = 0; i < Count; i++)
	{
		const float x = static_cast<float>(i - Count / 2) * 1.05f;
		const auto index = static_cast<size_t>(i);
		drawAt(m_Sphere, { x, 2.55f, 0.0f }, m_Metals[index]);
		drawAt(m_Sphere, { x, 1.5f, 0.0f }, m_Plastics[index]);
		drawAt(m_Sphere, { x, 0.45f, 0.0f }, m_Paints[index]);
	}
	drawAt(m_Ground, { 0.0f, 0.0f, 0.0f }, m_GroundMaterial);
	m_Renderer.End();
}

void Materials::OnUpdate(Timestep timestep)
{
	m_Angle += timestep * 0.2f;
	Render(nullptr);
}

void Materials::OnImGuiRender()
{
	ImGui::SetNextWindowPos({ 10.0f, 560.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Materials", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::SliderFloat("Exposure", &m_View.Exposure, 0.1f, 4.0f);
		ImGui::SliderFloat("Sun", &m_View.Sun.Intensity, 0.0f, 10.0f);
		int toneMapping = static_cast<int>(m_View.ToneMapping);
		if (ImGui::Combo("Tone mapping", &toneMapping, "None\0Film\0Neutral\0"))
			m_View.ToneMapping = static_cast<ToneMapping>(toneMapping);
	}
	ImGui::End();
}
