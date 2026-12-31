// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/GamepadCodes.h"
#include "Engine/Core/KeyCodes.h"
#include "Engine/Core/MouseCodes.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <string>

#include <glm/vec2.hpp>

namespace Engine
{

	class Event;

	// Which part of the frame is asking. Fixed updates do not run once per frame, so they
	// need their own memory of what was "just pressed". Without it, a quick key press
	// could be lost, or seen twice.
	enum class InputPhase : uint8_t
	{
		Frame,
		FixedUpdate
	};

	// The buttons of one device: what is held, and what changed since the last look.
	template <size_t Count>
	class ButtonStates
	{
		public:
			void Set(size_t index, bool down)
			{
				if (index >= Count || m_Down[index] == down)
					return;

				m_Down[index] = down;
				for (Changes& changes : m_Changes)
					(down ? changes.Pressed : changes.Released)[index] = true;
			}

			void ReleaseAll()
			{
				for (size_t i = 0; i < Count; i++)
					Set(i, false);
			}

			void ForgetChanges(InputPhase phase) { m_Changes[static_cast<size_t>(phase)] = {}; }

			[[nodiscard]] bool IsDown(size_t index) const { return index < Count && m_Down[index]; }
			[[nodiscard]] bool IsPressed(size_t index, InputPhase phase) const
			{
				return index < Count && m_Changes[static_cast<size_t>(phase)].Pressed[index];
			}
			[[nodiscard]] bool IsReleased(size_t index, InputPhase phase) const
			{
				return index < Count && m_Changes[static_cast<size_t>(phase)].Released[index];
			}

		private:
			struct Changes
			{
					std::bitset<Count> Pressed;
					std::bitset<Count> Released;
			};

			std::bitset<Count> m_Down;
			std::array<Changes, 2> m_Changes;
	};

	// What a gamepad reports at one moment. Sticks go from -1 to 1 with up positive.
	struct GamepadSnapshot
	{
			static constexpr size_t ButtonCount = 15;
			static constexpr size_t AxisCount = 6;

			bool IsConnected = false;
			std::string Name;
			std::array<bool, ButtonCount> Buttons = {};
			std::array<float, AxisCount> Axes = {};
	};

	// Everything the engine knows about the input devices. Application fills it from
	// events, and games read it through Input. It has no platform code, so it is testable.
	class InputState
	{
		public:
			static constexpr int MaxGamepads = 4;

			// Events for the debug UI only update what must stay correct: a key that goes up, and
			// the position of the mouse. The game sees no press, movement or scrolling from them.
			void OnEvent(const Event& event, bool isForUI = false);
			void SetGamepad(int gamepad, const GamepadSnapshot& snapshot);

			// Releases every key and button, for example when the window loses focus.
			void ReleaseAll();
			// The next mouse position does not count as a movement. Needed when the cursor
			// mode changes, because the system then moves the cursor.
			void ForgetMousePosition() { m_HasMousePosition = false; }

			void BeginPhase(InputPhase phase) { m_Phase = phase; }
			// Forgets what was pressed, released and moved, as seen by the current phase.
			void EndPhase();

			[[nodiscard]] bool IsKeyDown(Key key) const { return m_Keys.IsDown(Index(key)); }
			[[nodiscard]] bool IsKeyPressed(Key key) const { return m_Keys.IsPressed(Index(key), m_Phase); }
			[[nodiscard]] bool IsKeyReleased(Key key) const { return m_Keys.IsReleased(Index(key), m_Phase); }

			[[nodiscard]] bool IsMouseButtonDown(MouseButton button) const { return m_Mouse.IsDown(Index(button)); }
			[[nodiscard]] bool IsMouseButtonPressed(MouseButton button) const
			{
				return m_Mouse.IsPressed(Index(button), m_Phase);
			}
			[[nodiscard]] bool IsMouseButtonReleased(MouseButton button) const
			{
				return m_Mouse.IsReleased(Index(button), m_Phase);
			}
			[[nodiscard]] glm::vec2 GetMousePosition() const { return m_MousePosition; }
			[[nodiscard]] glm::vec2 GetMouseDelta() const { return m_Motion[Index(m_Phase)].Delta; }
			[[nodiscard]] glm::vec2 GetMouseScroll() const { return m_Motion[Index(m_Phase)].Scroll; }

			[[nodiscard]] bool IsGamepadConnected(int gamepad) const;
			[[nodiscard]] const std::string& GetGamepadName(int gamepad) const;
			[[nodiscard]] bool IsGamepadButtonDown(int gamepad, GamepadButton button) const;
			[[nodiscard]] bool IsGamepadButtonPressed(int gamepad, GamepadButton button) const;
			[[nodiscard]] bool IsGamepadButtonReleased(int gamepad, GamepadButton button) const;
			[[nodiscard]] float GetGamepadAxis(int gamepad, GamepadAxis axis) const;

			// Ignores small movements around the center, because worn sticks never rest at
			// exactly zero. Outside this zone the result grows smoothly from 0 to 1.
			[[nodiscard]] static glm::vec2 ApplyDeadzone(glm::vec2 stick, float inner = 0.15f, float outer = 0.95f);

		private:
			struct Gamepad
			{
					bool IsConnected = false;
					std::string Name;
					ButtonStates<GamepadSnapshot::ButtonCount> Buttons;
					std::array<float, GamepadSnapshot::AxisCount> Axes = {};
			};

			struct Motion
			{
					glm::vec2 Delta = { 0.0f, 0.0f };
					glm::vec2 Scroll = { 0.0f, 0.0f };
			};

			template <typename Code>
			static constexpr size_t Index(Code code)
			{
				return static_cast<size_t>(code);
			}

			[[nodiscard]] const Gamepad& GetGamepad(int gamepad) const;

			InputPhase m_Phase = InputPhase::Frame;
			ButtonStates<static_cast<size_t>(Key::Menu) + 1> m_Keys;
			ButtonStates<8> m_Mouse;
			glm::vec2 m_MousePosition = { 0.0f, 0.0f };
			bool m_HasMousePosition = false;
			std::array<Motion, 2> m_Motion;
			std::array<Gamepad, MaxGamepads> m_Gamepads;
	};

}
