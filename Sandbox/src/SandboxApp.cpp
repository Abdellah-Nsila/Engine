#include <Engine.h>
#include <Engine/Core/EntryPoint.h>

#include <imgui.h>

using namespace Engine;

class ExampleLayer : public Layer
{
	public:
		ExampleLayer() : Layer("Example") {}

		void OnAttach() override { ENGINE_INFO("Press Tab for a message, F11 for fullscreen, Escape to quit."); }

		void OnUpdate(Timestep) override
		{
			if (Input::IsKeyPressed(Key::Tab))
				ENGINE_INFO("The mouse is at {:.0f}, {:.0f}", Input::GetMousePosition().x, Input::GetMousePosition().y);
			if (Input::IsGamepadButtonPressed(0, GamepadButton::A))
				ENGINE_INFO("Gamepad button A");
		}

		void OnImGuiRender() override { ImGui::ShowDemoWindow(); }

		void OnEvent(Event& event) override
		{
			EventDispatcher dispatcher(event);
			dispatcher.Dispatch<KeyPressedEvent>(
				[](KeyPressedEvent& e)
				{
					Application& application = Application::Get();
					if (e.GetKey() == Key::Escape)
						application.Close();
					else if (e.GetKey() == Key::F11 && !e.IsRepeat())
						application.GetWindow().SetFullscreen(!application.GetWindow().IsFullscreen());
					else
						return false;
					return true;
				});
		}
};

Scope<Application> Engine::CreateApplication(const CommandLine& arguments)
{
	ApplicationSpecification specification;
	specification.Name = "Sandbox";
	specification.Arguments = arguments;

	auto application = CreateScope<Application>(specification);
	application->PushLayer<ExampleLayer>();
	return application;
}
