// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "PlayerInput.h"

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace Wickling
{

	const ActionInfo& GetInfo(Action action)
	{
		static constexpr std::array<ActionInfo, ActionCount> infos = { {
			{ "left", "Left", Key::Left, "Left stick" },
			{ "right", "Right", Key::Right, "Left stick" },
			{ "up", "Up, use", Key::Up, "Left stick" },
			{ "down", "Down", Key::Down, "Left stick" },
			{ "jump", "Jump", Key::Z, "A" },
			{ "strike", "Strike", Key::X, "X" },
			{ "dash", "Dash", Key::C, "Right trigger" },
			{ "heal", "Mend, flare", Key::A, "B" },
			{ "cast", "Quick flare", Key::F, "Right bumper" },
		} };
		return infos[static_cast<size_t>(action)];
	}

	KeyBindings::KeyBindings()
	{
		for (size_t i = 0; i < ActionCount; i++)
			Keys[i] = static_cast<int>(GetInfo(static_cast<Action>(i)).Key);
	}

	void KeyBindings::Set(Action action, Key key)
	{
		int& target = Keys[static_cast<size_t>(action)];
		if (const auto other = std::ranges::find(Keys, static_cast<int>(key)); other != Keys.end())
			*other = target;
		target = static_cast<int>(key);
	}

	std::string GetKeyName(Key key)
	{
		const int code = static_cast<int>(key);
		if (code > 32 && code < 97)
			return std::string(1, static_cast<char>(code));
		if (code >= static_cast<int>(Key::F1) && code <= static_cast<int>(Key::F25))
			return std::format("F{}", code - static_cast<int>(Key::F1) + 1);
		if (code >= static_cast<int>(Key::Keypad0) && code <= static_cast<int>(Key::Keypad9))
			return std::format("Pad {}", code - static_cast<int>(Key::Keypad0));
		switch (key)
		{
			case Key::Space: return "Space";
			case Key::Enter: return "Enter";
			case Key::Tab: return "Tab";
			case Key::Backspace: return "Backspace";
			case Key::Insert: return "Insert";
			case Key::Delete: return "Delete";
			case Key::Left: return "Left";
			case Key::Right: return "Right";
			case Key::Up: return "Up";
			case Key::Down: return "Down";
			case Key::PageUp: return "Page Up";
			case Key::PageDown: return "Page Down";
			case Key::Home: return "Home";
			case Key::End: return "End";
			case Key::LeftShift: return "Left Shift";
			case Key::LeftControl: return "Left Ctrl";
			case Key::LeftAlt: return "Left Alt";
			case Key::RightShift: return "Right Shift";
			case Key::RightControl: return "Right Ctrl";
			case Key::RightAlt: return "Right Alt";
			case Key::KeypadEnter: return "Pad Enter";
			default: return std::format("Key {}", code);
		}
	}

	std::optional<Key> FindPressedKey(const InputState& input)
	{
		for (int code = static_cast<int>(Key::Space); code < static_cast<int>(Key::Menu); code++)
		{
			const Key key = static_cast<Key>(code);
			// The engine and the menu need these.
			const bool isTaken = key == Key::Escape || key == Key::F3 || key == Key::F11 || key == Key::LeftSuper ||
								 key == Key::RightSuper || key == Key::PrintScreen;
			if (!isTaken && input.IsKeyPressed(key))
				return key;
		}
		return {};
	}

	HeroControls ReadControls(const InputState& input, const KeyBindings& bindings)
	{
		const auto isDown = [&](Action action) { return input.IsKeyDown(bindings.Get(action)); };
		const auto getAxis = [](bool negative, bool positive)
		{ return (positive ? 1.0f : 0.0f) - (negative ? 1.0f : 0.0f); };
		HeroControls controls = {
			.Move = getAxis(isDown(Action::Left), isDown(Action::Right)),
			.Look = getAxis(isDown(Action::Down), isDown(Action::Up)),
			.Jump = isDown(Action::Jump),
			.Strike = isDown(Action::Strike),
			.Dash = isDown(Action::Dash),
			.Heal = isDown(Action::Heal),
			.Cast = isDown(Action::Cast),
		};
		for (int i = 0; i < InputState::MaxGamepads; i++)
		{
			if (!input.IsGamepadConnected(i))
				continue;
			const auto isHeld = [&](GamepadButton button) { return input.IsGamepadButtonDown(i, button); };
			float x = input.GetGamepadAxis(i, GamepadAxis::LeftX);
			float y = input.GetGamepadAxis(i, GamepadAxis::LeftY);
			// The hero runs or stands. Half speed would make every jump different.
			x = std::abs(x) > 0.35f ? std::copysign(1.0f, x)
									: getAxis(isHeld(GamepadButton::Left), isHeld(GamepadButton::Right));
			y = std::abs(y) > 0.55f ? std::copysign(1.0f, y)
									: getAxis(isHeld(GamepadButton::Down), isHeld(GamepadButton::Up));
			controls.Move = x != 0.0f ? x : controls.Move;
			controls.Look = y != 0.0f ? y : controls.Look;
			controls.Jump |= isHeld(GamepadButton::A);
			controls.Strike |= isHeld(GamepadButton::X);
			controls.Dash |= input.GetGamepadAxis(i, GamepadAxis::RightTrigger) > 0.4f;
			controls.Heal |= isHeld(GamepadButton::B);
			controls.Cast |= isHeld(GamepadButton::RightBumper);
		}
		return controls;
	}

	bool IsPausePressed(const InputState& input)
	{
		bool isPressed = input.IsKeyPressed(Key::Escape);
		for (int i = 0; i < InputState::MaxGamepads; i++)
			isPressed |= input.IsGamepadButtonPressed(i, GamepadButton::Start);
		return isPressed;
	}

}
