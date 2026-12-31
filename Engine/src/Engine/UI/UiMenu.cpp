// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/UI/UiMenu.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Input.h"
#include "Engine/Core/Window.h"

#include <glm/common.hpp>

namespace Engine
{

	// Seconds that a direction must be held until it repeats, and between two repeats
	static constexpr float RepeatDelay = 0.4f;
	static constexpr float RepeatTime = 0.09f;

	UiInput UiInput::Read(const UiCanvas& canvas)
	{
		UiInput input = {
			.Up = Input::IsKeyDown(Key::Up) || Input::IsKeyDown(Key::W),
			.Down = Input::IsKeyDown(Key::Down) || Input::IsKeyDown(Key::S),
			.Left = Input::IsKeyDown(Key::Left) || Input::IsKeyDown(Key::A),
			.Right = Input::IsKeyDown(Key::Right) || Input::IsKeyDown(Key::D),
			.Accept = Input::IsKeyDown(Key::Enter) || Input::IsKeyDown(Key::Space),
			.Back = Input::IsKeyDown(Key::Escape),
			.MouseButton = Input::IsMouseButtonDown(MouseButton::Left),
		};
		for (int gamepad = 0; gamepad < 4; gamepad++)
		{
			if (!Input::IsGamepadConnected(gamepad))
				continue;
			const auto isDown = [&](GamepadButton button) { return Input::IsGamepadButtonDown(gamepad, button); };
			const float x = Input::GetGamepadAxis(gamepad, GamepadAxis::LeftX);
			const float y = Input::GetGamepadAxis(gamepad, GamepadAxis::LeftY);
			input.Up = input.Up || isDown(GamepadButton::Up) || y > 0.6f;
			input.Down = input.Down || isDown(GamepadButton::Down) || y < -0.6f;
			input.Left = input.Left || isDown(GamepadButton::Left) || x < -0.6f;
			input.Right = input.Right || isDown(GamepadButton::Right) || x > 0.6f;
			input.Accept = input.Accept || isDown(GamepadButton::A);
			input.Back = input.Back || isDown(GamepadButton::B);
		}
		const Window& window = Application::Get().GetWindow();
		input.Mouse = canvas.FromWindow(Input::GetMousePosition(), { window.GetWidth(), window.GetHeight() });
		return input;
	}

	void UiMenu::Begin(
		UiCanvas& canvas, const UiInput& input, const glm::vec2& position, float width, Timestep timestep)
	{
		// The key that opened a page is still down. It must not close the page again.
		if (std::exchange(m_IsNewPage, false))
			m_LastInput = input;
		m_Canvas = &canvas;
		m_Input = input;
		m_Start = position;
		m_Next = position;
		m_Width = width;
		m_FocusText.reset();
		m_Count = 0;
		m_HasMoved = false;
		m_HasChosen = false;
		m_IsBackPressed = input.Back && !m_LastInput.Back;
		m_IsMouseUsed = input.Mouse != m_LastInput.Mouse || input.MouseButton;
		if (!input.MouseButton)
			m_Dragged = -1;

		const int vertical = int(input.Down) - int(input.Up);
		const int horizontal = int(input.Right) - int(input.Left);
		const int lastVertical = int(m_LastInput.Down) - int(m_LastInput.Up);
		const int lastHorizontal = int(m_LastInput.Right) - int(m_LastInput.Left);
		m_Vertical = 0;
		m_Horizontal = 0;
		if (vertical != lastVertical || horizontal != lastHorizontal)
		{
			m_Vertical = vertical != lastVertical ? vertical : 0;
			m_Horizontal = horizontal != lastHorizontal ? horizontal : 0;
			m_TimeToRepeat = RepeatDelay;
		}
		else if (vertical != 0 || horizontal != 0)
		{
			m_TimeToRepeat -= timestep;
			if (m_TimeToRepeat <= 0.0f)
			{
				m_Vertical = vertical;
				m_Horizontal = horizontal;
				m_TimeToRepeat = RepeatTime;
			}
		}
		if (m_Vertical != 0 && m_LastCount > 0)
		{
			m_Focus = (m_Focus + m_Vertical + m_LastCount) % m_LastCount;
			m_HasMoved = true;
		}
	}

	UiMenu::Item UiMenu::AddItem(std::string_view label, bool isCentered)
	{
		const int index = m_Count++;
		Item item;
		item.Rect = { m_Next, { m_Width, Style.ItemHeight } };
		m_Next.y += Style.ItemHeight + Style.Spacing;

		const bool isHovered = item.Rect.Contains(m_Input.Mouse);
		if (isHovered && m_IsMouseUsed && m_Dragged < 0 && m_Focus != index)
		{
			m_Focus = index;
			m_HasMoved = true;
		}
		item.HasFocus = m_Focus == index;
		item.IsClicked = isHovered && m_Input.MouseButton && !m_LastInput.MouseButton;
		item.IsAccepted = item.HasFocus && m_Input.Accept && !m_LastInput.Accept;
		item.Direction = item.HasFocus ? m_Horizontal : 0;

		m_Canvas->DrawRectangle(
			item.Rect, { .Color = item.HasFocus ? Style.Focus : Style.Item, .CornerRadius = Style.CornerRadius });
		const float width = isCentered ? m_Canvas->MeasureText(label, Style.TextSize) : 0.0f;
		const float left =
			isCentered ? item.Rect.GetCenter().x - width * 0.5f : item.Rect.Position.x + Style.TextSize * 0.8f;
		m_Canvas->DrawText(
			label, { left, item.Rect.GetCenter().y },
			{ .Color = item.HasFocus ? Style.FocusText : Style.Text, .Size = Style.TextSize, .Weight = 0.02f });
		if (isCentered && item.HasFocus)
			m_FocusText = { { left, item.Rect.GetCenter().y - Style.TextSize * 0.5f }, { width, Style.TextSize } };
		return item;
	}

	void UiMenu::DrawValue(const Item& item, std::string_view text)
	{
		m_Canvas->DrawText(
			text, { item.Rect.GetEnd().x - Style.TextSize * 0.8f, item.Rect.GetCenter().y },
			{ .Color = item.HasFocus ? Style.FocusText : Style.Text,
			  .Size = Style.TextSize,
			  .Alignment = TextAlignment::Right });
	}

	bool UiMenu::Button(std::string_view label)
	{
		const Item item = AddItem(label, Style.IsCentered);
		const bool isChosen = item.IsAccepted || item.IsClicked;
		m_HasChosen = m_HasChosen || isChosen;
		return isChosen;
	}

	bool UiMenu::Button(std::string_view label, std::string_view value)
	{
		const Item item = AddItem(label);
		const bool isChosen = item.IsAccepted || item.IsClicked;
		m_HasChosen = m_HasChosen || isChosen;
		DrawValue(item, value);
		return isChosen;
	}

	bool UiMenu::Toggle(std::string_view label, bool& value)
	{
		const Item item = AddItem(label);
		const bool isChanged = item.IsAccepted || item.IsClicked || item.Direction != 0;
		if (isChanged)
			value = !value;
		m_HasChosen = m_HasChosen || isChanged;
		DrawValue(item, value ? "On" : "Off");
		return isChanged;
	}

	bool UiMenu::Choice(std::string_view label, int& value, std::span<const std::string_view> names)
	{
		const Item item = AddItem(label);
		const int count = static_cast<int>(names.size());
		if (count == 0)
			return false;
		int step = item.Direction;
		if (item.IsAccepted)
			step = 1;
		if (item.IsClicked) // The left end goes back.
			step = m_Input.Mouse.x < item.Rect.Position.x + m_Width * 0.5f ? -1 : 1;
		if (step != 0)
			value = (value + step + count) % count;
		m_HasChosen = m_HasChosen || step != 0;
		value = std::clamp(value, 0, count - 1);
		const std::string_view name = names[static_cast<size_t>(value)];
		DrawValue(item, item.HasFocus ? std::format("<  {}  >", name) : std::string(name));
		return step != 0;
	}

	bool UiMenu::Slider(std::string_view label, float& value, const Range& range)
	{
		const Item item = AddItem(label);
		const float before = value;
		// The bar takes the middle, between the label and the number, which may be as long as "270 cm".
		const float numberWidth = Style.TextSize * 5.2f;
		const UiRect bar = { { item.Rect.Position.x + m_Width * 0.42f, item.Rect.GetCenter().y - 4.0f },
							 { m_Width * 0.58f - numberWidth, 8.0f } };
		const float steps = range.Step > 0.0f ? (range.Max - range.Min) / range.Step : 0.0f;
		const auto snap = [&](float part)
		{
			part = std::clamp(part, 0.0f, 1.0f);
			return range.Min + (steps > 0.0f ? std::round(part * steps) / steps : part) * (range.Max - range.Min);
		};
		if (item.IsClicked)
			m_Dragged = m_Count - 1;
		if (m_Dragged == m_Count - 1)
			value = snap((m_Input.Mouse.x - bar.Position.x) / bar.Size.x);
		else if (item.Direction != 0)
			value = snap((value - range.Min) / (range.Max - range.Min) + static_cast<float>(item.Direction) / steps);

		const float part = std::clamp((value - range.Min) / (range.Max - range.Min), 0.0f, 1.0f);
		const glm::vec4 color = item.HasFocus ? Style.FocusText : Style.Text;
		m_Canvas->DrawRectangle(bar, { .Color = color * glm::vec4(1.0f, 1.0f, 1.0f, 0.25f), .CornerRadius = 4.0f });
		m_Canvas->DrawRectangle(
			{ bar.Position, { bar.Size.x * part, bar.Size.y } }, { .Color = color, .CornerRadius = 4.0f });
		m_Canvas->DrawCircle({ bar.Position.x + bar.Size.x * part, bar.GetCenter().y }, 11.0f, { .Color = color });
		DrawValue(item, std::format("{:.0f}{}", value * range.Factor, range.Unit));
		return value != before;
	}

	void UiMenu::End()
	{
		m_LastCount = m_Count;
		m_Focus = std::clamp(m_Focus, 0, std::max(m_Count - 1, 0));
		m_LastInput = m_Input;
	}

	void UiMenu::SetFocus(int item)
	{
		m_Focus = item;
		m_LastCount = 0;
		m_Dragged = -1;
		m_IsNewPage = true;
	}

}
