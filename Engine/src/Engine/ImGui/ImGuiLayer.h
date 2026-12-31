// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Timestep.h"

namespace Engine
{

	class Event;
	class Window;

	// Runs Dear ImGui for the application. Other layers draw their windows in
	// Layer::OnImGuiRender, which the application calls between Begin and End.
	class ImGuiLayer
	{
		public:
			explicit ImGuiLayer(const Window& window);
			~ImGuiLayer();

			ImGuiLayer(const ImGuiLayer&) = delete;
			ImGuiLayer& operator=(const ImGuiLayer&) = delete;

			void Begin(Timestep timestep);
			void End();

			// True if the event belongs to the UI, for example a click on one of its windows.
			// The game must not react to it.
			[[nodiscard]] bool WantsEvent(const Event& event) const;

			// For an editor that shows the game in one of its windows. Without this, such a window
			// keeps the input for itself. While the game has the keyboard, the UI ignores it.
			void SetGameInput(bool hasKeyboard, bool hasMouse)
			{
				m_GameHasKeyboard = hasKeyboard;
				m_GameHasMouse = hasMouse;
			}

		private:
			// A locked cursor belongs to the game, for example to its camera.
			[[nodiscard]] bool IsMouseLocked() const;

			const Window& m_Window;
			bool m_GameHasKeyboard = false;
			bool m_GameHasMouse = false;
	};

}
