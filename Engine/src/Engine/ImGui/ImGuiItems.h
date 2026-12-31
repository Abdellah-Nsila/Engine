// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace Engine
{

	// Every button, field and menu item of the last frame, so a test can find one by its name and
	// click on it. This exists only in builds with tests.
	struct ImGuiItem
	{
			std::string Window;
			std::string Label;
			glm::vec2 Min; // The part that is visible
			glm::vec2 Max;

			[[nodiscard]] glm::vec2 GetCenter() const { return (Min + Max) * 0.5f; }
			[[nodiscard]] bool IsVisible() const { return Max.x - Min.x >= 2.0f && Max.y - Min.y >= 2.0f; }
	};

	namespace ImGuiItems
	{

		// Recording costs time, so it starts here. Needs a running ImGuiLayer.
		void SetRecording(bool isOn);
		// Call it before a frame.
		void Clear();
		[[nodiscard]] const std::vector<ImGuiItem>& Get();

	}

}
