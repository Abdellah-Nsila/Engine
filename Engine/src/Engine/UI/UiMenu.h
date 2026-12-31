// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Timestep.h"
#include "Engine/UI/UiCanvas.h"

#include <optional>
#include <span>
#include <string_view>

namespace Engine
{

	// What a menu needs to know from the player: which directions and buttons are held right now.
	struct UiInput
	{
			bool Up = false;
			bool Down = false;
			bool Left = false;
			bool Right = false;
			bool Accept = false;
			bool Back = false;
			glm::vec2 Mouse = { -1.0f, -1.0f }; // On the canvas
			bool MouseButton = false;

			// From the keyboard, all gamepads and the mouse. Set the part of the canvas before.
			[[nodiscard]] static UiInput Read(const UiCanvas& canvas);
	};

	struct UiMenuStyle
	{
			glm::vec4 Item = Color::Hex(0x101826, 0.80f);
			glm::vec4 Focus = Color::Hex(0x2F7DFF);
			glm::vec4 Text = Color::White;
			glm::vec4 FocusText = Color::White;
			float ItemHeight = 62.0f;
			float Spacing = 8.0f;
			float TextSize = 28.0f;
			float CornerRadius = 8.0f;
			// Buttons with their text in the middle. With transparent colors for Item and Focus, only text is
			// left, and GetFocusText tells where to draw something beside the chosen one.
			bool IsCentered = false;
	};

	// A list of buttons and settings that works with the keyboard, a gamepad and the mouse. It keeps
	// no copy of your values: call the same functions in every frame.
	//
	//   menu.Begin(canvas, UiInput::Read(canvas), { 120.0f, 400.0f }, 420.0f, timestep);
	//   if (menu.Button("Play"))
	//       StartGame();
	//   menu.Slider("Volume", volume, { .Min = 0.0f, .Max = 1.0f, .Step = 0.1f });
	//   menu.End();
	class UiMenu
	{
		public:
			struct Range
			{
					float Min = 0.0f;
					float Max = 1.0f;
					float Step = 0.1f;
					float Factor = 100.0f; // The number that the player sees is the value times this,
					std::string_view Unit = "%"; // with this behind it.
			};

			UiMenuStyle Style;

			void Begin(
				UiCanvas& canvas, const UiInput& input, const glm::vec2& position, float width, Timestep timestep);
			// True when somebody has chosen it
			bool Button(std::string_view label);
			// With something at its right end, for example the key that does what the label says
			bool Button(std::string_view label, std::string_view value);
			// The others are true when the value has changed.
			bool Toggle(std::string_view label, bool& value);
			bool Choice(std::string_view label, int& value, std::span<const std::string_view> names);
			bool Slider(std::string_view label, float& value, const Range& range);
			void End();

			// Escape, or B on a gamepad
			[[nodiscard]] bool IsBackPressed() const { return m_IsBackPressed; }
			// For the first frame of another page. Buttons that are still held do nothing.
			void SetFocus(int item);
			[[nodiscard]] int GetFocus() const { return m_Focus; }
			// Where the text of the button with the focus is. Nothing if another item has it.
			[[nodiscard]] const std::optional<UiRect>& GetFocusText() const { return m_FocusText; }
			// The height of the list so far
			[[nodiscard]] float GetUsedHeight() const { return m_Next.y - m_Start.y; }

			// Something happened in this frame, for example to play sounds
			[[nodiscard]] bool HasMoved() const { return m_HasMoved; }
			[[nodiscard]] bool HasChosen() const { return m_HasChosen; }

		private:
			struct Item
			{
					UiRect Rect;
					bool HasFocus = false;
					bool IsClicked = false; // With the mouse
					bool IsAccepted = false; // With a key or a gamepad
					int Direction = 0; // -1 for left, 1 for right
			};

			Item AddItem(std::string_view label, bool isCentered = false);
			void DrawValue(const Item& item, std::string_view text);

			UiCanvas* m_Canvas = nullptr;
			UiInput m_Input;
			UiInput m_LastInput;
			glm::vec2 m_Start = { 0.0f, 0.0f };
			glm::vec2 m_Next = { 0.0f, 0.0f };
			float m_Width = 0.0f;
			float m_TimeToRepeat = 0.0f;
			int m_Vertical = 0; // The steps of this frame
			int m_Horizontal = 0;
			int m_Focus = 0;
			int m_Count = 0; // In this frame so far
			int m_LastCount = 0;
			std::optional<UiRect> m_FocusText; // In this frame
			int m_Dragged = -1; // The slider that the mouse holds
			bool m_IsNewPage = true;
			bool m_IsMouseUsed = false;
			bool m_IsBackPressed = false;
			bool m_HasMoved = false;
			bool m_HasChosen = false;
	};

}
