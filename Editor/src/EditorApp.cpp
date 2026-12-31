// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorLayer.h"

#include <Engine.h>
#include <Engine/Core/EntryPoint.h>

Engine::Scope<Engine::Application> Engine::CreateApplication(const CommandLine& arguments)
{
	ApplicationSpecification specification;
	specification.Name = "Engine Editor";
	specification.Width = 1440;
	specification.Height = 860;
	specification.Maximized = !arguments.Has("--size");
	specification.Arguments = arguments;
	specification.ArgumentHelp = "  --scene FILE       open a scene, for example mygame/Level1.scene\n"
								 "  --light            use the light theme\n";

	Editor::EditorOptions options;
	options.Scene = arguments.GetValue("--scene").value_or("");
	// Automated runs always look the same, and do not change the files of the user.
	options.KeepsFiles = !arguments.Has("--headless") && !arguments.Has("--frames");

	auto application = CreateScope<Application>(std::move(specification));
	auto& editor = application->PushLayer<Editor::EditorLayer>(std::move(options));
	if (arguments.Has("--light"))
		editor.GetSettings().Theme = Editor::ThemeType::Light;
	return application;
}
