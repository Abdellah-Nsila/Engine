// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "EditorSettings.h"

#include <Engine.h>

// Windows that open only when somebody needs them.
namespace Editor::Windows
{

	// Every change has an effect at once.
	void DrawSettings(EditorSettings& settings, bool& isOpen);
	void DrawShortcuts(bool& isOpen);
	void DrawAbout(const Engine::Ref<Engine::Texture>& logo, bool& isOpen);

}
