// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "EditorSettings.h"

#include <imgui.h>

namespace Editor
{

	// The colors of the editor. All of them have enough contrast to their background.
	struct ThemeColors
	{
			ImVec4 Background; // Behind the panels
			ImVec4 Panel;
			ImVec4 Popup;
			ImVec4 Field;
			ImVec4 FieldHovered;
			ImVec4 FieldActive;
			ImVec4 Border;
			ImVec4 Text;
			ImVec4 TextDim;
			ImVec4 Accent; // The color that the user has chosen
			ImVec4 AccentText; // On top of the accent color
			ImVec4 ActiveIcon; // The accent color, but dark enough for a light background
			ImVec4 Selection;
			ImVec4 Good;
			ImVec4 Warning;
			ImVec4 Error;
	};

	namespace Theme
	{

		// Loads the font for texts and the one for icons. Call it once.
		void LoadFonts();
		// Sets all colors and sizes. The display scale is 2 on a screen with very small pixels.
		void Apply(const EditorSettings& settings, float displayScale);

		[[nodiscard]] const ThemeColors& GetColors();
		// A length that grows with the size of the texts. Use it for every fixed size.
		[[nodiscard]] float Scaled(float pixels);

	}

	// Names for the sizes of texts
	namespace FontSize
	{

		inline constexpr float Normal = 15.0f;
		inline constexpr float Large = 20.0f;
		inline constexpr float Icon = 36.0f;

	}

}
