#pragma once

#include "Engine/Layer.h"

namespace Engine
{

	// Draws Dear ImGui on top of the application. The official GLFW backend
	// listens to the window itself, so this layer forwards no events.
	class ImGuiLayer : public Layer
	{
		public:
			ImGuiLayer();

			void	OnAttach() override;
			void	OnDetach() override;
			void	OnUpdate() override;
	};

}
