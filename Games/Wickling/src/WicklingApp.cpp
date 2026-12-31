// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameLayer.h"

#include <Engine/Core/EntryPoint.h>

#include <charconv>

using namespace Engine;

// "12.5,3" is a place in a room.
static std::optional<glm::vec2> ReadPlace(std::string_view text)
{
	glm::vec2 place(0.0f);
	const size_t comma = text.find(',');
	if (comma == std::string_view::npos)
		return {};
	std::from_chars(text.data(), text.data() + comma, place.x);
	std::from_chars(text.data() + comma + 1, text.data() + text.size(), place.y);
	return place;
}

Scope<Application> Engine::CreateApplication(const CommandLine& arguments)
{
	ApplicationSpecification specification;
	specification.Name = "Wickling";
	specification.Width = 1600;
	specification.Height = 900;
	specification.EnableImGui = false;
	specification.Arguments = arguments;
	specification.ArgumentHelp =
		R"(  --room NAME        start in a room: hearth, chimney, garden, windhall, bridge or throne
  --place X,Y        with the feet of the hero at this place of the map
  --everything       with the wind and a full vessel of wax
  --after-queen      when she is dead already
  --script STEPS     holds buttons, for example "right+jump:0.5,strike:0.1"
  --page NAME        start with a menu page: games, options, game, sound, video, keyboard, gamepad, credits or pause
  --skip SECONDS     play this long before the first image
  --saves FOLDER     another folder for settings and saved games, or "none")";

	Wickling::GameLayer::Start start;
	const std::optional<std::string_view> folder = arguments.GetValue("--saves");
	if (folder)
		start.Folder = *folder == "none" ? "" : *folder;
	else if (!arguments.Has("--headless"))
		start.Folder = Wickling::SaveGames::GetFolder();
	start.Room = arguments.GetValue("--room").value_or("");
	start.Place = ReadPlace(arguments.GetValue("--place").value_or(""));
	start.HasEverything = arguments.Has("--everything");
	start.IsQueenDead = arguments.Has("--after-queen");
	if (const std::optional<std::string_view> script = arguments.GetValue("--script"))
		start.Script = Wickling::ReadScript(*script);
	start.Page = arguments.GetValue("--page").value_or("");
	const std::string_view skip = arguments.GetValue("--skip").value_or("0");
	std::from_chars(skip.data(), skip.data() + skip.size(), start.SecondsToSkip);

	auto application = CreateScope<Application>(specification);
	application->PushLayer<Wickling::GameLayer>(std::move(start));
	return application;
}
