// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameLayer.h"

#include <Engine/Core/EntryPoint.h>

#include <algorithm>

using namespace Engine;

// The arguments go straight into a match, so tests need no menu.
static std::optional<CarBall::MatchOptions> ReadMatch(const CommandLine& arguments)
{
	const std::string_view mode = arguments.GetValue("--play").value_or("");
	if (mode.empty())
		return {};
	CarBall::MatchOptions options;
	options.TeamSize = std::clamp(arguments.GetInt("--team-size", 1), 1, 3);
	options.Skill = std::clamp(arguments.GetInt("--skill", 1), 0, 2);
	options.Seconds = static_cast<float>(arguments.GetInt("--seconds", 300));
	options.IsPractice = mode == "practice";
	options.HumanCount = mode == "split" ? 2 : 1;
	options.HasAutopilot = arguments.Has("--autopilot");
	if (mode != "match" && mode != "split" && mode != "practice")
		ENGINE_ERROR("There is nothing called '{}' to play. Use match, split or practice.", mode);
	return options;
}

Scope<Application> Engine::CreateApplication(const CommandLine& arguments)
{
	ApplicationSpecification specification;
	specification.Name = "CarBall";
	specification.Width = 1600;
	specification.Height = 900;
	specification.EnableImGui = false;
	specification.Arguments = arguments;
	specification.ArgumentHelp = R"(  --play MODE        start with a match, split or practice instead of the menu
  --page NAME        start with the menu page setup, settings or controls
  --team-size N      1 to 3 cars in each team
  --skill N          how good the bots are, from 0 to 2
  --seconds N        the length of the match
  --autopilot        bots drive the cars of the players too
  --skip SECONDS     play this long before the first image
  --settings FILE    another file for the settings, or "none")";

	CarBall::GameLayer::Start start;
	const std::optional<std::string_view> path = arguments.GetValue("--settings");
	if (path)
		start.SettingsPath = *path == "none" ? "" : *path;
	else if (!arguments.Has("--headless"))
		start.SettingsPath = CarBall::GameSettings::GetPath();
	start.Match = ReadMatch(arguments);
	start.Page = arguments.GetValue("--page").value_or("");
	start.SecondsToSkip = static_cast<float>(arguments.GetInt("--skip", 0));

	auto application = CreateScope<Application>(specification);
	application->PushLayer<CarBall::GameLayer>(std::move(start));
	return application;
}
