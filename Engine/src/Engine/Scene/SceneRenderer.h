#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Renderer/DebugLines.h"
#include "Engine/Renderer/RenderSettings.h"

#include <cstdint>
#include <functional>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	class Camera;
	class Camera2D;
	class Framebuffer;
	class ImageEffects;
	struct Material;
	class Renderer2D;
	class Renderer3D;
	struct Renderer3DStatistics;
	class Scene;
	struct SpriteComponent;
	struct TextComponent;

	// Draws scenes. Use one for every view that has its own size, such as each half of a split
	// screen.
	//
	//   scene.Update(timestep);
	//   renderer.Render(scene);
	class SceneRenderer
	{
		public:
			SceneRenderer();
			~SceneRenderer();

			RenderSettings Settings;
			// Drawn with the next image of a 3D scene.
			DebugLines Lines;
			// Draws things that are not in the scene, such as the grid of an editor. Only for 3D.
			std::function<void(Renderer3D&)> DrawMore;

			// Shows what the active camera of the scene sees. Returns false if there is none. Null
			// draws to the window, other targets must have one RGBA8 or SRGBA8 image.
			bool Render(Scene& scene, const Framebuffer* target = nullptr);
			// From another place, for example for an editor.
			void Render(Scene& scene, const Camera& camera, const Framebuffer* target = nullptr);
			// Only sprites and text. Scenes for this have no light.
			void Render(
				Scene& scene, const Camera2D& camera, const glm::vec4& backgroundColor,
				const Framebuffer* target = nullptr);

			// About the last 3D image.
			[[nodiscard]] const Renderer3DStatistics& GetStatistics() const;

		private:
			// A sprite or a text. The order decides what covers what.
			struct FlatItem
			{
					int Layer;
					float Depth; // Smaller ones are covered.
					uint32_t Order;
					const glm::mat4* Transform;
					const SpriteComponent* Sprite;
					const TextComponent* Text;
			};

			template <typename Function>
			void CollectFlatItems(Scene& scene, const Function& getDepth);
			template <typename Renderer>
			void DrawFlatItems(Renderer& renderer, bool isFlatScene);

			Scope<Renderer3D> m_Renderer3D; // Created when they are needed
			Scope<Renderer2D> m_Renderer2D;
			Scope<ImageEffects> m_Effects;
			Ref<Framebuffer> m_FlatTarget;

			std::vector<FlatItem> m_FlatItems;
			std::vector<Ref<const Material>> m_Materials;
	};

}
