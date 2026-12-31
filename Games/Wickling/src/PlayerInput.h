// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Hero.h"

#include <Engine/Core/InputState.h>

namespace Wickling
{

	enum class Action : uint8_t
	{
		Left,
		Right,
		Up,
		Down,
		Jump,
		Strike,
		Dash,
		Heal,
		Cast
	};
	inline constexpr size_t ActionCount = 9;

	struct ActionInfo
	{
			std::string_view Name; // In files and hints
			std::string_view Label; // In the menu
			Engine::Key Key;
			std::string_view Gamepad;
	};
	[[nodiscard]] const ActionInfo& GetInfo(Action action);

	// Which key does what. The player can change it. Gamepads always work the same way.
	struct KeyBindings
	{
			std::array<int, ActionCount> Keys;

			KeyBindings();
			[[nodiscard]] Engine::Key Get(Action action) const { return Engine::Key(Keys[size_t(action)]); }
			// If another action has the key already, both change places.
			void Set(Action action, Engine::Key key);
			bool operator==(const KeyBindings&) const = default;
	};

	[[nodiscard]] std::string GetKeyName(Engine::Key key);
	// A key that went down in this frame, except for those that a game cannot use
	[[nodiscard]] std::optional<Engine::Key> FindPressedKey(const Engine::InputState& input);
	// From the keyboard and all gamepads together
	[[nodiscard]] HeroControls ReadControls(const Engine::InputState& input, const KeyBindings& bindings);
	[[nodiscard]] bool IsPausePressed(const Engine::InputState& input);

}
