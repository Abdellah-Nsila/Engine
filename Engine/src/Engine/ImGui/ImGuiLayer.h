#pragma once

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

			void Begin();
			void End();

			// True if the event belongs to the UI, for example a click on one of its windows.
			// The game must not react to it.
			[[nodiscard]] bool WantsEvent(const Event& event) const;

		private:
			// A locked cursor belongs to the game, for example to its camera.
			[[nodiscard]] bool IsMouseLocked() const;

			const Window& m_Window;
	};

}
