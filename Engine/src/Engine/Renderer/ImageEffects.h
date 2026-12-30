#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/CommandList.h"

#include <array>
#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

namespace Engine
{

	// How light turns into the colors of the final image.
	enum class ToneMapping : uint8_t
	{
		None, // Cuts off everything that is brighter than 1
		Film, // Strong contrast, and very bright colors become white
		Neutral // Keeps the colors of the materials
	};

	// Everything that happens to the image after the scene is drawn: glow around bright things,
	// tone mapping and smooth edges.
	class ImageEffects
	{
		public:
			struct Settings
			{
					float Exposure = 1.0f;
					float Bloom = 0.0f; // From 0 to 1
					Engine::ToneMapping ToneMapping = ToneMapping::Film;
					bool HasSmoothEdges = true;
			};

			ImageEffects();

			// The scene holds linear light and may have another size than the target. Null draws
			// to the window.
			void Draw(
				CommandList& commands, const Ref<Texture>& scene, const Framebuffer* target, const Settings& settings);

		private:
			void DrawBloom(CommandList& commands, const Ref<Texture>& scene);

			std::vector<Ref<Framebuffer>> m_BloomLevels; // Each one has half the size of the one before.
			Ref<Framebuffer> m_Colors; // The image before its edges are smoothed

			// The second one of each pair writes sRGB values.
			std::array<Ref<Pipeline>, 2> m_ToneMapPipelines;
			std::array<Ref<Pipeline>, 2> m_EdgePipelines;
			std::array<Ref<Pipeline>, 2> m_BloomDownPipelines; // The second one is for the first step.
			Ref<Pipeline> m_BloomUpPipeline;
	};

}
