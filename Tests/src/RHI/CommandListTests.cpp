// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestGraphics.h"

#include <doctest/doctest.h>

#include <glm/glm.hpp>

#include <array>
#include <cstring>
#include <format>
#include <functional>

using namespace Engine;
using Tests::GraphicsFixture;

static glm::ivec4 GetColor(const Image& image, uint32_t x, uint32_t y)
{
	const std::span<const uint8_t> pixel = image.GetPixel(x, y);
	return { pixel[0], pixel[1], pixel[2], pixel.size() > 3 ? pixel[3] : 255 };
}

static bool IsNear(const glm::ivec4& a, const glm::ivec4& b, int tolerance = 1)
{
	return glm::all(glm::lessThanEqual(glm::abs(a - b), glm::ivec4(tolerance)));
}

static constexpr glm::ivec4 Black = { 0, 0, 0, 255 };
static constexpr glm::ivec4 Red = { 255, 0, 0, 255 };
static constexpr glm::ivec4 Green = { 0, 255, 0, 255 };

// Vertices with a position and a color.
struct Vertex
{
		glm::vec3 Position;
		glm::vec3 Color;
};

static constexpr const char* VertexColorVertex = R"(
	layout(location = 0) in vec3 a_Position;
	layout(location = 1) in vec3 a_Color;
	layout(location = 0) out vec3 v_Color;
	void main()
	{
		v_Color = a_Color;
		gl_Position = vec4(a_Position, 1.0);
	}
)";
static constexpr const char* VertexColorFragment = R"(
	layout(location = 0) in vec3 v_Color;
	layout(location = 0) out vec4 o_Color;
	void main() { o_Color = vec4(v_Color, 1.0); }
)";

class VertexColorFixture : public GraphicsFixture
{
	protected:
		Ref<Pipeline> CreatePipeline(const std::function<void(PipelineDescription&)>& change = {})
		{
			PipelineDescription description;
			description.Shader = CompileShader(VertexColorVertex, VertexColorFragment);
			description.VertexBuffers = { { VertexFormat::Float3, VertexFormat::Float3 } };
			if (change)
				change(description);
			return m_Device->CreatePipeline(description);
		}

		// A triangle over the whole target. Its corners go counter-clockwise.
		Ref<Buffer> CreateTriangle(const glm::vec3& color, float depth = 0.5f)
		{
			const std::array<Vertex, 3> vertices = { {
				{ { -1.0f, 1.0f, depth }, color },
				{ { -1.0f, -3.0f, depth }, color },
				{ { 3.0f, 1.0f, depth }, color },
			} };
			return m_Device->CreateBuffer(BufferUsage::Vertex, std::span<const Vertex>(vertices), "Triangle");
		}

		Image DrawTriangles(const Pipeline& pipeline, std::initializer_list<Ref<Buffer>> triangles)
		{
			const Ref<Framebuffer> target = CreateTarget();
			m_Device->BeginFrame();
			m_Commands.BeginRenderPass({ .Target = target.get() });
			m_Commands.SetPipeline(pipeline);
			for (const Ref<Buffer>& triangle : triangles)
			{
				m_Commands.SetVertexBuffer(0, { triangle });
				m_Commands.Draw(3);
			}
			m_Commands.EndRenderPass();
			m_Device->EndFrame();
			return ReadImage(*target->GetColor());
		}
};

TEST_CASE_FIXTURE(GraphicsFixture, "Render pass: clears the window")
{
	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .ClearColor = { 0.2f, 0.4f, 0.6f, 1.0f } });
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	const Image image = m_Device->ReadWindow();
	CHECK(IsNear(GetColor(image, 0, 0), { 51, 102, 153, 255 }));
	CHECK(IsNear(GetColor(image, Width - 1, Height - 1), { 51, 102, 153, 255 }));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Render pass: clear, keep and several images")
{
	const auto createColor = [this](TextureFormat format)
	{ return m_Device->CreateTexture({ .Format = format, .Width = 4, .Height = 4 }); };
	const Ref<Framebuffer> target = m_Device->CreateFramebuffer(
		{ .Colors = { { createColor(TextureFormat::RGBA8) }, { createColor(TextureFormat::R32UI) } } });
	REQUIRE(target);

	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .Target = target.get(), .ClearColor = { 1.0f, 0.0f, 0.0f, 1.0f } });
	m_Commands.EndRenderPass();
	m_Commands.BeginRenderPass({ .Target = target.get(), .Color = LoadOperation::Keep });
	m_Commands.EndRenderPass();
	m_Device->EndFrame();

	CHECK(GetColor(ReadImage(*target->GetColor(0)), 2, 2) == Red);
	uint32_t id = 1;
	std::memcpy(&id, target->GetColor(1)->Read().data(), sizeof(id));
	CHECK(id == 0);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Render pass: colors are linear, and sRGB images convert them")
{
	const Ref<Framebuffer> target = CreateTarget(TextureFormat::SRGBA8);
	const Ref<Pipeline> pipeline = CreateFullscreenPipeline(
		"layout(location = 0) out vec4 o_Color; void main() { o_Color = vec4(0.5, 0.5, 0.5, 1.0); }");

	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .Target = target.get(), .ClearColor = { 0.5f, 0.5f, 0.5f, 1.0f } });
	m_Commands.SetPipeline(*pipeline);
	m_Commands.SetViewport(0, 0, Width / 2, Height);
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	Renderer::DrawToWindow(target->GetColor());
	m_Device->EndFrame();

	// 0.5 in linear light is 188 in sRGB.
	const Image image = ReadImage(*target->GetColor());
	CHECK(IsNear(GetColor(image, 10, 10), { 188, 188, 188, 255 }));
	CHECK(IsNear(GetColor(image, Width - 10, 10), { 188, 188, 188, 255 }));
	// The window gets the same values.
	CHECK(IsNear(GetColor(m_Device->ReadWindow(), 10, 10), { 188, 188, 188, 255 }));
}

TEST_CASE_FIXTURE(VertexColorFixture, "Images start at the top left, in textures and in the window")
{
	// Red in the top left corner of the screen, where x = -1 and y = +1.
	const std::array<Vertex, 3> corner = { {
		{ { -1.0f, 1.0f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
		{ { -1.0f, 0.5f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
		{ { -0.5f, 1.0f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
	} };
	const Image image = DrawTriangles(
		*CreatePipeline(), { m_Device->CreateBuffer(BufferUsage::Vertex, std::span<const Vertex>(corner)) });
	CHECK(GetColor(image, 2, 2) == Red);
	CHECK(GetColor(image, 2, Height - 3) == Black);
	CHECK(GetColor(image, Width - 3, 2) == Black);

	// A shader sees the top row of a texture at v = 0.
	const Ref<Texture> texture = m_Device->CreateTexture(image, false);
	m_Device->BeginFrame();
	Renderer::DrawToWindow(texture);
	m_Device->EndFrame();
	const Image window = m_Device->ReadWindow();
	CHECK(GetColor(window, 2, 2) == Red);
	CHECK(GetColor(window, 2, Height - 3) == Black);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Viewport and scissor count from the top left")
{
	const Ref<Framebuffer> target = CreateTarget();
	const Ref<Pipeline> red = CreateFullscreenPipeline(
		"layout(location = 0) out vec4 o_Color; void main() { o_Color = vec4(1.0, 0.0, 0.0, 1.0); }");
	const Ref<Pipeline> green = CreateFullscreenPipeline(
		"layout(location = 0) out vec4 o_Color; void main() { o_Color = vec4(0.0, 1.0, 0.0, 1.0); }");

	const auto draw = [&](const Framebuffer* framebuffer)
	{
		m_Commands.BeginRenderPass({ .Target = framebuffer });
		m_Commands.SetPipeline(*red);
		m_Commands.SetViewport(0, 0, 50, 40);
		m_Commands.Draw(3);
		m_Commands.SetPipeline(*green);
		m_Commands.SetViewport(0, 0, Width, Height);
		m_Commands.SetScissor(100, 20, 30, 10);
		m_Commands.Draw(3);
		m_Commands.EndRenderPass();
	};
	m_Device->BeginFrame();
	draw(target.get());
	draw(nullptr);
	m_Device->EndFrame();

	const std::array<Image, 2> images = { ReadImage(*target->GetColor()), m_Device->ReadWindow() };
	for (const Image& image : images)
	{
		CHECK(GetColor(image, 0, 0) == Red);
		CHECK(GetColor(image, 49, 39) == Red);
		CHECK(GetColor(image, 50, 40) == Black);
		CHECK(GetColor(image, 0, Height - 1) == Black);
		CHECK(GetColor(image, 100, 20) == Green);
		CHECK(GetColor(image, 129, 29) == Green);
		CHECK(GetColor(image, 100, 19) == Black);
		CHECK(GetColor(image, 100, 30) == Black);
	}
}

TEST_CASE_FIXTURE(VertexColorFixture, "Pipeline: only counter-clockwise triangles are visible")
{
	const std::array<Vertex, 3> clockwise = { {
		{ { -1.0f, 1.0f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
		{ { 3.0f, 1.0f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
		{ { -1.0f, -3.0f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
	} };
	const Ref<Buffer> back = m_Device->CreateBuffer(BufferUsage::Vertex, std::span<const Vertex>(clockwise));
	const Ref<Buffer> front = CreateTriangle({ 0.0f, 1.0f, 0.0f });

	const Ref<Pipeline> cullBack = CreatePipeline();
	const Ref<Pipeline> cullFront = CreatePipeline([](PipelineDescription& d) { d.Cull = Cull::Front; });
	const Ref<Pipeline> cullNone = CreatePipeline([](PipelineDescription& d) { d.Cull = Cull::None; });
	CHECK(GetColor(DrawTriangles(*cullBack, { back }), 5, 5) == Black);
	CHECK(GetColor(DrawTriangles(*cullBack, { front }), 5, 5) == Green);
	CHECK(GetColor(DrawTriangles(*cullFront, { back }), 5, 5) == Red);
	CHECK(GetColor(DrawTriangles(*cullFront, { front }), 5, 5) == Black);
	CHECK(GetColor(DrawTriangles(*cullNone, { back }), 5, 5) == Red);

	// The window has another origin, but the same triangles must be visible.
	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({});
	m_Commands.SetPipeline(*cullBack);
	m_Commands.SetVertexBuffer(0, { back });
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	CHECK(GetColor(m_Device->ReadWindow(), 5, 5) == Black);
}

TEST_CASE_FIXTURE(VertexColorFixture, "Pipeline: a greater depth is closer")
{
	const Ref<Buffer> nearRed = CreateTriangle({ 1.0f, 0.0f, 0.0f }, 0.9f);
	const Ref<Buffer> farGreen = CreateTriangle({ 0.0f, 1.0f, 0.0f }, 0.1f);

	const Ref<Pipeline> normal = CreatePipeline();
	CHECK(GetColor(DrawTriangles(*normal, { nearRed, farGreen }), 5, 5) == Red);
	CHECK(GetColor(DrawTriangles(*normal, { farGreen, nearRed }), 5, 5) == Red);

	const Ref<Pipeline> noTest = CreatePipeline([](PipelineDescription& d) { d.DepthTest = false; });
	CHECK(GetColor(DrawTriangles(*noTest, { nearRed, farGreen }), 5, 5) == Green);

	const Ref<Pipeline> noWrite = CreatePipeline([](PipelineDescription& d) { d.DepthWrite = false; });
	CHECK(GetColor(DrawTriangles(*noWrite, { nearRed, farGreen }), 5, 5) == Green);
}

TEST_CASE_FIXTURE(VertexColorFixture, "Pipeline: depth bias moves triangles away from the camera")
{
	const Ref<Buffer> red = CreateTriangle({ 1.0f, 0.0f, 0.0f }, 0.5f);
	const Ref<Buffer> green = CreateTriangle({ 0.0f, 1.0f, 0.0f }, 0.5f);
	const Ref<Pipeline> away = CreatePipeline([](PipelineDescription& d) { d.DepthBias = 4.0f; });
	const Ref<Pipeline> closer = CreatePipeline([](PipelineDescription& d) { d.DepthBias = -4.0f; });
	const Ref<Pipeline> normal = CreatePipeline();

	const auto draw = [&](const Pipeline& second)
	{
		const Ref<Framebuffer> target = CreateTarget();
		m_Device->BeginFrame();
		m_Commands.BeginRenderPass({ .Target = target.get() });
		m_Commands.SetPipeline(*normal);
		m_Commands.SetVertexBuffer(0, { red });
		m_Commands.Draw(3);
		m_Commands.SetPipeline(second);
		m_Commands.SetVertexBuffer(0, { green });
		m_Commands.Draw(3);
		m_Commands.EndRenderPass();
		m_Device->EndFrame();
		return GetColor(ReadImage(*target->GetColor()), 5, 5);
	};
	CHECK(draw(*away) == Red);
	CHECK(draw(*closer) == Green);
}

TEST_CASE_FIXTURE(VertexColorFixture, "Pipeline: depth clamp keeps triangles outside of the depth range")
{
	const Ref<Buffer> tooNear = CreateTriangle({ 1.0f, 0.0f, 0.0f }, 1.5f);
	const Ref<Buffer> tooFar = CreateTriangle({ 0.0f, 1.0f, 0.0f }, -0.5f);
	const Ref<Pipeline> normal = CreatePipeline();
	CHECK(GetColor(DrawTriangles(*normal, { tooNear, tooFar }), 5, 5) == Black);
	const Ref<Pipeline> clamped = CreatePipeline([](PipelineDescription& d) { d.DepthClamp = true; });
	CHECK(GetColor(DrawTriangles(*clamped, { tooNear, tooFar }), 5, 5) == Red);
	CHECK(GetColor(DrawTriangles(*clamped, { tooFar }), 5, 5) == Green);
	CHECK(GetColor(DrawTriangles(*normal, { tooNear }), 5, 5) == Black);
}

TEST_CASE_FIXTURE(VertexColorFixture, "Shadow samplers compare with the depth in one layer of an array")
{
	const Ref<Texture> depth = m_Device->CreateTexture(
		{ .Type = TextureType::Texture2DArray,
		  .Format = TextureFormat::Depth16,
		  .Width = 16,
		  .Height = 16,
		  .Layers = 2 });
	// The first layer is empty, which means infinitely far away. The second one is at 0.5.
	const Ref<Framebuffer> layers[] = { m_Device->CreateFramebuffer({ .Depth = { depth, 0, 0 } }),
										m_Device->CreateFramebuffer({ .Depth = { depth, 0, 1 } }) };
	const Ref<Pipeline> depthOnly = CreatePipeline();
	const Ref<Pipeline> compare = CreateFullscreenPipeline(R"(
		layout(binding = 0) uniform sampler2DArrayShadow u_Depth;
		layout(location = 0) out vec4 o_Color;
		void main()
		{
			o_Color.r = texture(u_Depth, vec4(0.5, 0.5, 0.0, 0.1));
			o_Color.g = texture(u_Depth, vec4(0.5, 0.5, 1.0, 0.4));
			o_Color.b = texture(u_Depth, vec4(0.5, 0.5, 1.0, 0.6));
			o_Color.a = 1.0;
		}
	)");
	const Ref<Framebuffer> target = CreateTarget();
	const Ref<Buffer> triangle = CreateTriangle({ 1.0f, 1.0f, 1.0f }, 0.5f);
	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .Target = layers[0].get() });
	m_Commands.EndRenderPass();
	m_Commands.BeginRenderPass({ .Target = layers[1].get() });
	m_Commands.SetPipeline(*depthOnly);
	m_Commands.SetVertexBuffer(0, { triangle });
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	m_Commands.BeginRenderPass({ .Target = target.get() });
	m_Commands.SetPipeline(*compare);
	m_Commands.SetBindGroup(BindGroup().SetTexture(0, depth, { .IsShadow = true }));
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	// 1 means that the position is not behind the stored depth.
	CHECK(GetColor(ReadImage(*target->GetColor()), 5, 5) == glm::ivec4(255, 0, 255, 255));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Pipeline: blending")
{
	const auto draw = [this](Blend blend, const char* color)
	{
		const Ref<Pipeline> pipeline = CreateFullscreenPipeline(
			std::format("layout(location = 0) out vec4 o_Color; void main() {{ o_Color = vec4({}); }}", color), blend);
		const Ref<Framebuffer> target = CreateTarget();
		m_Device->BeginFrame();
		m_Commands.BeginRenderPass({ .Target = target.get(), .ClearColor = { 0.0f, 0.4f, 0.0f, 1.0f } });
		m_Commands.SetPipeline(*pipeline);
		m_Commands.Draw(3);
		m_Commands.EndRenderPass();
		m_Device->EndFrame();
		return GetColor(ReadImage(*target->GetColor()), 5, 5);
	};
	CHECK(IsNear(draw(Blend::None, "1.0, 0.0, 0.0, 0.5"), { 255, 0, 0, 128 }));
	CHECK(IsNear(draw(Blend::Alpha, "1.0, 0.0, 0.0, 0.5"), { 128, 51, 0, 255 }));
	CHECK(IsNear(draw(Blend::PremultipliedAlpha, "0.5, 0.0, 0.0, 0.5"), { 128, 51, 0, 255 }));
	CHECK(IsNear(draw(Blend::Additive, "1.0, 0.0, 0.0, 0.5"), { 128, 102, 0, 255 }));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Draw: instances, offsets, indices and indirect draws")
{
	// Every instance colors one of four columns. Its number comes from INSTANCE_INDEX and
	// its color from a buffer that advances once per instance.
	PipelineDescription description;
	description.Shader = CompileShader(
		R"(
			layout(location = 0) in vec2 a_Position;
			layout(location = 1) in vec4 a_Color;
			layout(location = 0) out vec4 v_Color;
			void main()
			{
				v_Color = a_Color;
				gl_Position = vec4((a_Position.x + float(INSTANCE_INDEX)) / 2.0 - 1.0, a_Position.y * 2.0 - 1.0, 0.0, 1.0);
			}
		)",
		R"(
			layout(location = 0) in vec4 v_Color;
			layout(location = 0) out vec4 o_Color;
			void main() { o_Color = v_Color; }
		)");
	description.VertexBuffers = { { VertexFormat::Float2 }, { { VertexFormat::UByte4Normalized }, 1, true } };
	description.DepthTest = false;
	const Ref<Pipeline> pipeline = m_Device->CreatePipeline(description);

	// The first corner is not used, to test the offsets.
	const std::array<glm::vec2, 5> corners = { { { 9, 9 }, { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } } };
	const std::array<uint16_t, 9> indices = { 9, 9, 9, 0, 1, 2, 2, 3, 0 };
	const std::array<glm::u8vec4, 4> colors = {
		{ { 255, 0, 0, 255 }, { 0, 255, 0, 255 }, { 0, 0, 255, 255 }, { 255, 255, 255, 255 } }
	};
	const Ref<Buffer> cornerBuffer = m_Device->CreateBuffer(BufferUsage::Vertex, std::span<const glm::vec2>(corners));
	const Ref<Buffer> indexBuffer = m_Device->CreateBuffer(BufferUsage::Index, std::span<const uint16_t>(indices));
	const Ref<Buffer> colorBuffer = m_Device->CreateBuffer(BufferUsage::Vertex, std::span<const glm::u8vec4>(colors));

	const std::array<DrawIndexedArguments, 2> arguments = { { { 6, 1, 3, 1, 1 }, { 6, 2, 3, 1, 2 } } };
	const Ref<Buffer> argumentBuffer =
		m_Device->CreateBuffer(BufferUsage::Indirect, std::span<const DrawIndexedArguments>(arguments));

	const auto draw = [&](const std::function<void()>& function)
	{
		const Ref<Framebuffer> target = CreateTarget();
		m_Device->BeginFrame();
		m_Commands.BeginRenderPass({ .Target = target.get() });
		m_Commands.SetPipeline(*pipeline);
		m_Commands.SetVertexBuffer(0, { cornerBuffer });
		m_Commands.SetVertexBuffer(1, { colorBuffer });
		m_Commands.SetIndexBuffer({ indexBuffer }, IndexFormat::UInt16);
		function();
		m_Commands.EndRenderPass();
		m_Device->EndFrame();
		const Image image = ReadImage(*target->GetColor());
		std::array<glm::ivec4, 4> columns;
		for (uint32_t i = 0; i < 4; i++)
			columns[i] = GetColor(image, Width / 8 + i * Width / 4, Height / 2);
		return columns;
	};
	constexpr glm::ivec4 blue = { 0, 0, 255, 255 };
	constexpr glm::ivec4 white = { 255, 255, 255, 255 };

	CHECK(draw([&] { m_Commands.DrawIndexed({ 6, 4, 3, 1, 0 }); }) == std::array{ Red, Green, blue, white });
	CHECK(m_Device->GetStatistics().Triangles == 8);
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
	CHECK(draw([&] { m_Commands.DrawIndexed({ 6, 2, 3, 1, 1 }); }) == std::array{ Black, Green, blue, Black });
	CHECK(
		draw([&] { m_Commands.DrawIndexedIndirect({ argumentBuffer }, 2, 6); }) ==
		std::array{ Black, Green, blue, white });
	CHECK(m_Device->GetStatistics().Triangles == 6);
	// Half of each square, without indices.
	CHECK(draw([&] { m_Commands.Draw(3, 1, 1, 2); })[2] == blue);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Bind group: textures, uniform and storage buffers")
{
	const Ref<Pipeline> pipeline = CreateFullscreenPipeline(R"(
		layout(binding = 3) uniform sampler2D u_Texture;
		layout(std140, binding = 1) uniform Colors { vec4 u_Green; };
		layout(std430, binding = 2) readonly buffer Numbers { float b_Numbers[]; };
		layout(location = 0) in vec2 v_UV;
		layout(location = 0) out vec4 o_Color;
		void main() { o_Color = vec4(texture(u_Texture, v_UV).r, u_Green.g, b_Numbers[2], 1.0); }
	)");
	Image half(1, 1, 1);
	half.GetPixel(0, 0)[0] = 64;
	const Ref<Texture> texture = m_Device->CreateTexture(half, false);
	const std::array<float, 4> numbers = { 0.0f, 0.0f, 0.75f, 0.0f };
	const Ref<Buffer> storage = m_Device->CreateBuffer(BufferUsage::Storage, std::span<const float>(numbers));

	const Ref<Framebuffer> target = CreateTarget();
	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .Target = target.get() });
	m_Commands.SetPipeline(*pipeline);
	m_Commands.SetBindGroup(BindGroup().SetTexture(3, texture).SetStorageBuffer(2, { storage }));
	m_Commands.SetUniforms(1, glm::vec4(0.0f, 0.5f, 0.0f, 0.0f));
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	CHECK(IsNear(GetColor(ReadImage(*target->GetColor()), 5, 5), { 64, 128, 191, 255 }));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Bind group: empty arrays and small structs")
{
	const Ref<Pipeline> pipeline = CreateFullscreenPipeline(R"(
		layout(std140, binding = 0) uniform Settings { vec4 u_Color; float u_Alpha; };
		layout(std430, binding = 0) readonly buffer Lights { mat4 b_Lights[]; };
		layout(location = 0) out vec4 o_Color;
		void main() { o_Color = vec4(u_Color.r, float(b_Lights.length()), 0.0, u_Alpha); }
	)");
	struct Settings // 20 bytes, but the block in the shader has 32.
	{
			glm::vec4 Color;
			float Alpha;
	};
	const Ref<Framebuffer> target = CreateTarget();
	m_Device->BeginFrame();
	// Something else must be in the memory behind the empty array.
	const std::vector<float> other(1000, 1.0f);
	const BufferRange empty = m_Device->UploadTransient(std::span<const glm::mat4>());
	CHECK(empty.Size == 16);
	(void)m_Device->UploadTransient(std::span<const float>(other));
	m_Commands.BeginRenderPass({ .Target = target.get() });
	m_Commands.SetPipeline(*pipeline);
	m_Commands.SetBindGroup(BindGroup().SetStorageBuffer(0, empty));
	m_Commands.SetUniforms(0, Settings{ glm::vec4(1.0f), 1.0f });
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	CHECK(GetColor(ReadImage(*target->GetColor()), 5, 5) == Red);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Objects that reuse the number of a deleted one are not confused with it")
{
	const Ref<Pipeline> pipeline = CreateFullscreenPipeline(R"(
		layout(binding = 0) uniform sampler2D u_Texture;
		layout(location = 0) in vec2 v_UV;
		layout(location = 0) out vec4 o_Color;
		void main() { o_Color = texture(u_Texture, v_UV); }
	)");
	const auto createPixel = [this](uint8_t red, uint8_t green)
	{
		Image image(1, 1, 4);
		std::ranges::copy(std::array<uint8_t, 4>{ red, green, 0, 255 }, image.GetPixels().begin());
		return m_Device->CreateTexture(image, false);
	};

	const Ref<Framebuffer> target = CreateTarget();
	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .Target = target.get() });
	m_Commands.SetPipeline(*pipeline);
	Ref<Texture> texture = createPixel(255, 0);
	const uint64_t firstHandle = texture->GetNativeHandle();
	m_Commands.SetBindGroup(BindGroup().SetTexture(0, texture));
	m_Commands.Draw(3);

	texture.reset();
	texture = createPixel(0, 255);
	CHECK(texture->GetNativeHandle() == firstHandle); // Otherwise the test proves nothing.
	m_Commands.SetBindGroup(BindGroup().SetTexture(0, texture));
	m_Commands.Draw(3);
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	CHECK(GetColor(ReadImage(*target->GetColor()), 5, 5) == Green);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Transient memory holds new data in every frame")
{
	const Ref<Pipeline> pipeline = CreateFullscreenPipeline(R"(
		layout(std430, binding = 0) readonly buffer Data { vec4 b_Color[]; };
		layout(location = 0) out vec4 o_Color;
		void main() { o_Color = b_Color[b_Color.length() - 1]; }
	)");
	const Ref<Framebuffer> target = CreateTarget();
	for (int frame = 0; frame < 6; frame++)
	{
		const float value = static_cast<float>(frame) / 5.0f;
		m_Device->BeginFrame();
		m_Commands.BeginRenderPass({ .Target = target.get() });
		m_Commands.SetPipeline(*pipeline);
		// More than one block of memory, and the last allocation is larger than a block.
		std::vector<glm::vec4> colors(100'000, glm::vec4(value));
		for (int i = 0; i < 4; i++)
			CHECK(m_Device->UploadTransient(std::span<const glm::vec4>(colors)).Offset % 16 == 0);
		colors.resize(500'000, glm::vec4(value));
		m_Commands.SetBindGroup(
			BindGroup().SetStorageBuffer(0, m_Device->UploadTransient(std::span<const glm::vec4>(colors))));
		m_Commands.Draw(3);
		m_Commands.EndRenderPass();
		m_Device->EndFrame();
		CHECK(IsNear(GetColor(ReadImage(*target->GetColor()), 9, 9), glm::ivec4(glm::round(value * 255.0f))));
	}
	CHECK(m_Device->GetStatistics().TransientBytes > 14'000'000);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Pass timings arrive after a few frames")
{
	const Ref<Pipeline> pipeline =
		CreateFullscreenPipeline("layout(location = 0) out vec4 o_Color; void main() { o_Color = vec4(1.0); }");
	const Ref<Framebuffer> target = CreateTarget(TextureFormat::RGBA8, 2048, 2048);
	for (int i = 0; i < 3; i++)
	{
		m_Device->BeginFrame();
		m_Commands.BeginRenderPass({ .Name = "White", .Target = target.get() });
		m_Commands.SetPipeline(*pipeline);
		m_Commands.Draw(3);
		m_Commands.EndRenderPass();
		m_Device->EndFrame();
	}
	REQUIRE(m_Device->GetPassTimings().size() == 1);
	CHECK(m_Device->GetPassTimings()[0].Name == "White");
	CHECK(m_Device->GetGpuMilliseconds() > 0.0f);
	CHECK(m_Device->GetGpuMilliseconds() < 1000.0f);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Pass timings: passes with the same name count as one")
{
	const Ref<Framebuffer> target = CreateTarget();
	for (int i = 0; i < 3; i++)
	{
		m_Device->BeginFrame();
		for (const char* name : { "Blur", "Blur", "Blur", "Other", "Blur" })
		{
			m_Commands.BeginRenderPass({ .Name = name, .Target = target.get() });
			m_Commands.EndRenderPass();
		}
		m_Device->EndFrame();
	}
	const std::vector<PassTiming>& timings = m_Device->GetPassTimings();
	REQUIRE(timings.size() == 3);
	CHECK(timings[0].Name == "Blur");
	CHECK(timings[1].Name == "Other");
	CHECK(timings[2].Name == "Blur");
	float sum = 0.0f;
	for (const PassTiming& timing : timings)
		sum += timing.Milliseconds;
	CHECK(sum == doctest::Approx(m_Device->GetGpuMilliseconds()));
}
