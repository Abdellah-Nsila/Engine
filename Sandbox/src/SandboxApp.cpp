// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Bricks.h"
#include "Demos/Lighting.h"
#include "Demos/Materials.h"
#include "Demos/Particles.h"
#include "Demos/Sounds.h"
#include "Demos/Sprites.h"
#include "Demos/TexturedCube.h"
#include "Demos/Windmills.h"

#include <Engine.h>
#include <Engine/Core/EntryPoint.h>

#include <imgui.h>

#include <array>
#include <format>

using namespace Engine;

// A small program that shows one feature of the engine. Every demo is a layer.
struct Demo
{
		std::string_view Name;
		Layer& (*Start)(Application& application);
};

template <typename T>
static Layer& Start(Application& application)
{
	return application.PushLayer<T>();
}

static Layer& StartLighting(Application& application, float sunHeight)
{
	Lighting& demo = application.PushLayer<Lighting>(sunHeight);
	const std::string_view quality = application.GetSpecification().Arguments.GetValue("--quality").value_or("medium");
	if (quality == "low" || quality == "high")
		demo.SetQuality(quality == "low" ? 0 : 2);
	else if (quality != "medium")
		ENGINE_ERROR("There is no quality called '{}'. Use low, medium or high.", quality);
	return demo;
}

static constexpr std::array Demos = {
	Demo{ "cube", Start<TexturedCube> },
	Demo{ "sprites", Start<Sprites> },
	Demo{ "materials", Start<Materials> },
	Demo{ "lighting", [](Application& application) -> Layer& { return StartLighting(application, 40.0f); } },
	Demo{ "night", [](Application& application) -> Layer& { return StartLighting(application, 0.0f); } },
	Demo{ "windmills", Start<Windmills> },
	Demo{ "entities", [](Application& application) -> Layer& { return application.PushLayer<Windmills>(10000); } },
	Demo{ "sounds", Start<Sounds> },
	Demo{ "particles", Start<Particles> },
	Demo{ "bricks", Start<Bricks> },
	Demo{ "bricks-1000", [](Application& application) -> Layer& { return application.PushLayer<Bricks>(56); } },
};

// Lets the user choose a demo. The argument "--demo NAME" does the same.
class DemoMenu : public Layer
{
	public:
		explicit DemoMenu(std::string_view firstDemo) : Layer("Demo menu"), m_Current(FindDemo(firstDemo)) {}

		void OnAttach() override
		{
			ENGINE_INFO("Keys: F3 shows the speed, F11 changes to fullscreen, Escape quits.");
			m_Demo = &Demos[m_Current].Start(Application::Get());
		}

		void OnImGuiRender() override
		{
			const ImGuiViewport* viewport = ImGui::GetMainViewport();
			const ImVec2 corner = { viewport->WorkPos.x + viewport->WorkSize.x, viewport->WorkPos.y };
			ImGui::SetNextWindowPos(corner, ImGuiCond_FirstUseEver, { 1.0f, 0.0f });
			if (ImGui::Begin("Demos", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			{
				for (size_t i = 0; i < Demos.size(); i++)
				{
					if (ImGui::RadioButton(Demos[i].Name.data(), i == m_Current) && i != m_Current)
						ChangeDemo(i);
				}
			}
			ImGui::End();
		}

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

	private:
		static size_t FindDemo(std::string_view name)
		{
			for (size_t i = 0; i < Demos.size(); i++)
			{
				if (Demos[i].Name == name)
					return i;
			}
			if (!name.empty())
				ENGINE_ERROR("There is no demo called '{}'.", name);
			return 0;
		}

		void ChangeDemo(size_t index)
		{
			Application& application = Application::Get();
			application.PopLayer(*m_Demo);
			m_Current = index;
			m_Demo = &Demos[index].Start(application);
		}

		size_t m_Current;
		Layer* m_Demo = nullptr;
};

Scope<Application> Engine::CreateApplication(const CommandLine& arguments)
{
	ApplicationSpecification specification;
	specification.Name = "Sandbox";
	specification.Arguments = arguments;
	specification.ArgumentHelp = "  --demo NAME        start with this demo:";
	for (const Demo& demo : Demos)
		specification.ArgumentHelp += std::format(" {}", demo.Name);
	specification.ArgumentHelp += "\n  --quality NAME     low, medium or high, for the lighting demos\n";

	auto application = CreateScope<Application>(specification);
	application->PushOverlay<DemoMenu>(arguments.GetValue("--demo").value_or(""));
	return application;
}
