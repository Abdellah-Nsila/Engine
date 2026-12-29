#include "TestGraphics.h"

#include <doctest/doctest.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>

using namespace Engine;

namespace Tests
{

	const char* const FullscreenVertex = R"(
		layout(location = 0) out vec2 v_UV;
		void main()
		{
			v_UV = vec2(gl_VertexID & 2, (gl_VertexID << 1) & 2);
			gl_Position = vec4(v_UV.x * 2.0 - 1.0, 1.0 - v_UV.y * 2.0, 0.0, 1.0);
		}
	)";

	static Scope<Window> CreateTestWindow()
	{
		WindowSpecification specification;
		specification.Width = GraphicsFixture::Width;
		specification.Height = GraphicsFixture::Height;
		specification.Headless = true;
		specification.VSync = false;
		specification.GraphicsDebug = true; // Also in release builds
		return Window::Create(specification);
	}

	GraphicsFixture::GraphicsFixture()
		: m_Window(CreateTestWindow()), m_Device(Device::Create(*m_Window)), m_Commands(m_Device->GetCommandList())
	{
		Renderer::Init();
	}

	GraphicsFixture::~GraphicsFixture()
	{
		CHECK(m_Device->GetErrorCount() == m_ExpectedErrors);
		Renderer::Shutdown();
	}

	Ref<Framebuffer> GraphicsFixture::CreateTarget(TextureFormat color, uint32_t width, uint32_t height)
	{
		FramebufferDescription description;
		description.Colors.push_back(
			{ Device::Get().CreateTexture({ .Format = color, .Width = width, .Height = height, .Name = "Color" }) });
		description.Depth.Target = Device::Get().CreateTexture(
			{ .Format = TextureFormat::Depth32F, .Width = width, .Height = height, .Name = "Depth" });
		description.Name = "Target";
		return Device::Get().CreateFramebuffer(description);
	}

	Ref<Shader> GraphicsFixture::CompileShader(const std::string& vertex, const std::string& fragment)
	{
		return Device::Get().CreateShader(
			{ .Name = "Test", .Vertex = vertex, .Fragment = fragment, .Files = { "Test.glsl" } });
	}

	Ref<Pipeline> GraphicsFixture::CreateFullscreenPipeline(const std::string& fragment, Blend blend)
	{
		PipelineDescription description;
		description.Shader = CompileShader(FullscreenVertex, fragment);
		description.DepthTest = false;
		description.DepthWrite = false;
		description.Blend = blend;
		return Device::Get().CreatePipeline(description);
	}

	Image GraphicsFixture::ReadImage(const Texture& texture)
	{
		Image image(texture.GetWidth(), texture.GetHeight(), 4);
		const std::vector<std::byte> pixels = texture.Read();
		std::memcpy(image.GetPixels().data(), pixels.data(), pixels.size());
		return image;
	}

	bool MatchesReference(const Image& image, const std::string& name)
	{
		const std::filesystem::path folder = ENGINE_TEST_DIRECTORY;
		const std::filesystem::path referencePath = folder / "references" / (name + ".png");
		if (std::getenv("ENGINE_UPDATE_REFERENCES"))
		{
			MESSAGE("Saved a new reference image: " << referencePath.string());
			return image.SavePng(referencePath);
		}

		const std::filesystem::path outputPath = folder / "output" / (name + ".png");
		const std::optional<Image> reference = Image::Load(referencePath, image.GetChannels());
		if (!reference || reference->GetWidth() != image.GetWidth() || reference->GetHeight() != image.GetHeight())
		{
			image.SavePng(outputPath);
			MESSAGE("The reference is missing or has another size. See " << outputPath.string());
			return false;
		}

		// Graphics cards filter textures and round edges in slightly different ways, so single
		// pixels may differ a lot. The average of a small block must stay the same.
		constexpr uint32_t blockSize = 4;
		constexpr double tolerance = 10.0;
		constexpr double allowedPart = 0.002;
		Image difference(image.GetWidth() / blockSize, image.GetHeight() / blockSize, 3);
		uint32_t wrongBlocks = 0;
		for (uint32_t y = 0; y < difference.GetHeight(); y++)
		{
			for (uint32_t x = 0; x < difference.GetWidth(); x++)
			{
				double largest = 0.0;
				for (uint32_t channel = 0; channel < image.GetChannels(); channel++)
				{
					int sum = 0;
					for (uint32_t i = 0; i < blockSize * blockSize; i++)
					{
						const uint32_t pixelX = x * blockSize + i % blockSize;
						const uint32_t pixelY = y * blockSize + i / blockSize;
						sum += int(image.GetPixel(pixelX, pixelY)[channel]) -
							   int(reference->GetPixel(pixelX, pixelY)[channel]);
					}
					largest = std::max(largest, std::abs(sum) / double(blockSize * blockSize));
				}
				wrongBlocks += largest > tolerance ? 1 : 0;
				difference.GetPixel(x, y)[0] = static_cast<uint8_t>(std::min(largest * 8.0, 255.0));
			}
		}

		const double part = double(wrongBlocks) / (difference.GetWidth() * difference.GetHeight());
		if (part <= allowedPart)
			return true;
		image.SavePng(outputPath);
		difference.SavePng(folder / "output" / (name + ".difference.png"));
		const std::string message =
			std::format("{:.2f}% of the image is different. See {}", part * 100.0, outputPath.string());
		MESSAGE(message);
		return false;
	}

}
