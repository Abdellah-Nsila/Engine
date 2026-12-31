// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Window.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Image.h"
#include "Engine/Renderer/Renderer.h"

#include <string>

namespace Tests
{

	// A graphics device with a window that nobody sees. A test fails if the driver reports
	// an error while the fixture exists.
	class GraphicsFixture
	{
		public:
			static constexpr uint32_t Width = 320;
			static constexpr uint32_t Height = 200;

			GraphicsFixture();
			~GraphicsFixture();

		protected:
			// Color and depth images of the size above.
			[[nodiscard]] static Engine::Ref<Engine::Framebuffer> CreateTarget(
				Engine::TextureFormat color = Engine::TextureFormat::RGBA8, uint32_t width = Width,
				uint32_t height = Height);
			// Compiles code instead of a file. Both stages see the shared part.
			[[nodiscard]] static Engine::Ref<Engine::Shader> CompileShader(
				const std::string& vertex, const std::string& fragment);
			// A pipeline without vertex buffers and depth, for shaders that create their own triangles.
			[[nodiscard]] static Engine::Ref<Engine::Pipeline> CreateFullscreenPipeline(
				const std::string& fragment, Engine::Blend blend = Engine::Blend::None);

			// The pixels of an RGBA8 or SRGBA8 image.
			[[nodiscard]] static Engine::Image ReadImage(const Engine::Texture& texture);

			// The number of errors that the test expects, for tests that cause them.
			uint32_t m_ExpectedErrors = 0;

		private:
			Engine::Scope<Engine::Window> m_Window;

		protected:
			Engine::Scope<Engine::Device> m_Device;
			Engine::CommandList& m_Commands;
	};

	// The vertex stage of one triangle that covers everything, with v_UV from the top left.
	extern const char* const FullscreenVertex;

	// Compares two images. Graphics cards filter textures and round edges in slightly different
	// ways, so single pixels may differ a lot, but the average of a small block must stay the
	// same. The part of wrong blocks goes from 0 to 1. The difference shows where they are.
	struct ImageComparison
	{
			double WrongPart = 1.0;
			Engine::Image Difference;

			[[nodiscard]] bool IsSame() const { return WrongPart <= 0.002; }
	};
	[[nodiscard]] ImageComparison CompareImages(const Engine::Image& a, const Engine::Image& b);

	// Compares an image with Tests/references/<name>.png. If the test fails, Tests/output/ has
	// the new image and the difference. To accept new images, look at them and run the test
	// with ENGINE_UPDATE_REFERENCES=1.
	[[nodiscard]] bool MatchesReference(const Engine::Image& image, const std::string& name);

}
