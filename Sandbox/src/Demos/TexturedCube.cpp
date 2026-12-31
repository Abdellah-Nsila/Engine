// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/TexturedCube.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <array>

using namespace Engine;

namespace
{

	struct Vertex
	{
			glm::vec3 Position;
			glm::vec3 Normal;
			glm::vec2 UV;
	};

	// Must match the uniform block in TexturedCube.glsl.
	struct ObjectUniforms
	{
			glm::mat4 ViewProjection;
			glm::mat4 Model;
	};

	std::array<Vertex, 24> CreateVertices()
	{
		std::array<Vertex, 24> vertices;
		size_t next = 0;
		for (int axis = 0; axis < 3; axis++)
		{
			for (const float sign : { 1.0f, -1.0f })
			{
				glm::vec3 normal(0.0f);
				normal[axis] = sign;
				const glm::vec3 up = axis == 1 ? glm::vec3(0.0f, 0.0f, -sign) : glm::vec3(0.0f, 1.0f, 0.0f);
				const glm::vec3 right = glm::cross(up, normal);

				// Counter-clockwise, starting at the top left corner of the image.
				constexpr std::array<glm::vec2, 4> corners = { { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } } };
				for (const glm::vec2& uv : corners)
				{
					const glm::vec3 position = normal * 0.5f + right * (uv.x - 0.5f) + up * (0.5f - uv.y);
					vertices[next++] = { position, normal, uv };
				}
			}
		}
		return vertices;
	}

	std::array<uint16_t, 36> CreateIndices()
	{
		std::array<uint16_t, 36> indices;
		size_t next = 0;
		for (uint16_t side = 0; side < 6; side++)
		{
			for (const int corner : { 0, 1, 2, 2, 3, 0 })
				indices[next++] = static_cast<uint16_t>(side * 4 + corner);
		}
		return indices;
	}

	// A checkerboard with a red mark in the top left corner, so a flipped image is easy to see.
	Image CreateCheckerboard()
	{
		constexpr uint32_t size = 128;
		constexpr uint32_t field = size / 8;
		Image image(size, size, 4);
		for (uint32_t y = 0; y < size; y++)
		{
			for (uint32_t x = 0; x < size; x++)
			{
				const bool isBright = (x / field + y / field) % 2 == 0;
				glm::u8vec4 color = isBright ? glm::u8vec4(235, 235, 235, 255) : glm::u8vec4(40, 90, 160, 255);
				if (x < field * 2 && y < field * 2)
					color = { 220, 50, 40, 255 };
				for (int i = 0; i < 4; i++)
					image.GetPixel(x, y)[static_cast<size_t>(i)] = color[i];
			}
		}
		return image;
	}

}

void TexturedCube::OnAttach()
{
	Device& device = Device::Get();
	const std::array<Vertex, 24> vertices = CreateVertices();
	const std::array<uint16_t, 36> indices = CreateIndices();
	m_Vertices = device.CreateBuffer(BufferUsage::Vertex, std::span<const Vertex>(vertices), "Cube vertices");
	m_Indices = device.CreateBuffer(BufferUsage::Index, std::span<const uint16_t>(indices), "Cube indices");

	PipelineDescription pipeline;
	pipeline.Shader = Renderer::GetShaders().Load("sandbox/shaders/TexturedCube.glsl");
	pipeline.VertexBuffers = { { VertexFormat::Float3, VertexFormat::Float3, VertexFormat::Float2 } };
	pipeline.Name = "Cube";
	m_Pipeline = device.CreatePipeline(pipeline);

	const Ref<Texture> image = device.CreateTexture(CreateCheckerboard(), true, "Checkerboard");
	m_Material.SetTexture(8, image, { .Anisotropy = 8.0f });
}

const Ref<Texture>& TexturedCube::Render(uint32_t width, uint32_t height, float angle)
{
	Device& device = Device::Get();
	if (!m_Target || m_Target->GetWidth() != width || m_Target->GetHeight() != height)
	{
		FramebufferDescription target;
		target.Colors = { { device.CreateTexture(
			{ .Format = TextureFormat::SRGBA8, .Width = width, .Height = height, .Name = "Cube color" }) } };
		target.Depth.Target = device.CreateTexture(
			{ .Format = TextureFormat::Depth32F, .Width = width, .Height = height, .Name = "Cube depth" });
		target.Name = "Cube";
		m_Target = device.CreateFramebuffer(target);
	}

	const float aspectRatio = static_cast<float>(width) / static_cast<float>(height);
	const glm::mat4 projection = PerspectiveProjection(glm::radians(45.0f), aspectRatio, 0.1f);
	const glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 1.2f, 2.4f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	ObjectUniforms uniforms;
	uniforms.ViewProjection = projection * view;
	uniforms.Model = glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f));

	CommandList& commands = device.GetCommandList();
	commands.BeginRenderPass({ .Name = "Cube", .Target = m_Target.get(), .ClearColor = { 0.02f, 0.03f, 0.05f, 1.0f } });
	commands.SetPipeline(*m_Pipeline);
	commands.SetBindGroup(m_Material);
	commands.SetUniforms(0, uniforms);
	commands.SetVertexBuffer(0, { m_Vertices });
	commands.SetIndexBuffer({ m_Indices }, IndexFormat::UInt16);
	commands.DrawIndexed({ .IndexCount = 36 });
	commands.EndRenderPass();
	return m_Target->GetColor();
}

void TexturedCube::OnUpdate(Timestep timestep)
{
	m_Angle = glm::mod(m_Angle + timestep * 0.8f, glm::two_pi<float>());
	const Window& window = Application::Get().GetWindow();
	Renderer::DrawToWindow(Render(window.GetFramebufferWidth(), window.GetFramebufferHeight(), m_Angle));
}
