// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"
#include "Engine/Core/InputState.h"

using namespace Engine;

TEST_CASE("Input: pressed is true once, down stays true")
{
	InputState input;
	input.OnEvent(KeyPressedEvent(Key::W));
	CHECK(input.IsKeyPressed(Key::W));
	CHECK(input.IsKeyDown(Key::W));

	input.EndPhase();
	CHECK_FALSE(input.IsKeyPressed(Key::W));
	CHECK(input.IsKeyDown(Key::W));

	// The system repeats the event while the key is held.
	input.OnEvent(KeyPressedEvent(Key::W, true));
	CHECK_FALSE(input.IsKeyPressed(Key::W));

	input.OnEvent(KeyReleasedEvent(Key::W));
	CHECK(input.IsKeyReleased(Key::W));
	CHECK_FALSE(input.IsKeyDown(Key::W));
	input.EndPhase();
	CHECK_FALSE(input.IsKeyReleased(Key::W));
}

TEST_CASE("Input: fixed updates see every press exactly once")
{
	InputState input;

	// Frame 1: the key goes down and up, but no fixed update runs.
	input.OnEvent(KeyPressedEvent(Key::Space));
	input.OnEvent(KeyReleasedEvent(Key::Space));
	input.BeginPhase(InputPhase::Frame);
	CHECK(input.IsKeyPressed(Key::Space));
	input.EndPhase();

	// Frame 2: two fixed updates run. Only the first one sees the press.
	input.BeginPhase(InputPhase::FixedUpdate);
	CHECK(input.IsKeyPressed(Key::Space));
	CHECK(input.IsKeyReleased(Key::Space));
	input.EndPhase();
	CHECK_FALSE(input.IsKeyPressed(Key::Space));
	input.EndPhase();

	input.BeginPhase(InputPhase::Frame);
	CHECK_FALSE(input.IsKeyPressed(Key::Space));
}

TEST_CASE("Input: mouse movement adds up during a frame")
{
	InputState input;
	input.OnEvent(MouseMovedEvent(100.0f, 50.0f));
	CHECK(input.GetMouseDelta() == glm::vec2(0.0f)); // The first position is not a movement.

	input.OnEvent(MouseMovedEvent(110.0f, 45.0f));
	input.OnEvent(MouseMovedEvent(115.0f, 45.0f));
	input.OnEvent(MouseScrolledEvent(0.0f, 1.0f));
	input.OnEvent(MouseScrolledEvent(0.0f, 1.0f));
	CHECK(input.GetMousePosition() == glm::vec2(115.0f, 45.0f));
	CHECK(input.GetMouseDelta() == glm::vec2(15.0f, -5.0f));
	CHECK(input.GetMouseScroll() == glm::vec2(0.0f, 2.0f));

	input.EndPhase();
	CHECK(input.GetMouseDelta() == glm::vec2(0.0f));
	CHECK(input.GetMouseScroll() == glm::vec2(0.0f));
}

TEST_CASE("Input: a repeated key is not a new press")
{
	// The first press went to the debug UI. When the game gets the keyboard back, the
	// repeats of the held key must not start an action.
	InputState input;
	input.OnEvent(KeyPressedEvent(Key::Space), true);
	input.OnEvent(KeyPressedEvent(Key::Space, true));
	CHECK_FALSE(input.IsKeyPressed(Key::Space));
	CHECK_FALSE(input.IsKeyDown(Key::Space));
}

TEST_CASE("Input: the debug UI keeps its events, but releases get through")
{
	InputState input;
	input.OnEvent(KeyPressedEvent(Key::W));
	input.OnEvent(MouseButtonPressedEvent(MouseButton::Left));
	input.OnEvent(KeyPressedEvent(Key::A), true);
	input.OnEvent(MouseButtonPressedEvent(MouseButton::Right), true);
	input.OnEvent(MouseScrolledEvent(0.0f, 1.0f), true);
	input.OnEvent(KeyReleasedEvent(Key::W), true);
	input.OnEvent(MouseButtonReleasedEvent(MouseButton::Left), true);

	CHECK_FALSE(input.IsKeyDown(Key::W));
	CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Left));
	CHECK_FALSE(input.IsKeyDown(Key::A));
	CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Right));
	CHECK(input.GetMouseScroll() == glm::vec2(0.0f));
}

TEST_CASE("Input: crossing a debug window does not make the camera jump")
{
	InputState input;
	input.OnEvent(MouseMovedEvent(100.0f, 0.0f));
	input.OnEvent(MouseMovedEvent(400.0f, 0.0f), true);
	input.OnEvent(MouseMovedEvent(700.0f, 0.0f), true);
	CHECK(input.GetMousePosition().x == 700.0f);
	CHECK(input.GetMouseDelta().x == 0.0f);

	input.OnEvent(MouseMovedEvent(705.0f, 0.0f));
	CHECK(input.GetMouseDelta().x == 5.0f);
}

TEST_CASE("Input: a new cursor mode does not make the camera jump")
{
	InputState input;
	input.OnEvent(MouseMovedEvent(5000.0f, 0.0f));
	input.ForgetMousePosition();
	input.OnEvent(MouseMovedEvent(640.0f, 0.0f));
	CHECK(input.GetMouseDelta().x == 0.0f);
	input.OnEvent(MouseMovedEvent(641.0f, 0.0f));
	CHECK(input.GetMouseDelta().x == 1.0f);
}

TEST_CASE("Input: losing focus releases everything")
{
	InputState input;
	input.OnEvent(KeyPressedEvent(Key::W));
	input.OnEvent(MouseButtonPressedEvent(MouseButton::Left));
	input.OnEvent(WindowLostFocusEvent());

	CHECK_FALSE(input.IsKeyDown(Key::W));
	CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Left));
	CHECK(input.IsKeyReleased(Key::W));
}

TEST_CASE("Input: gamepad buttons and disconnection")
{
	InputState input;
	GamepadSnapshot snapshot;
	snapshot.IsConnected = true;
	snapshot.Name = "Test pad";
	snapshot.Buttons[static_cast<size_t>(GamepadButton::A)] = true;
	snapshot.Axes[static_cast<size_t>(GamepadAxis::RightTrigger)] = 0.75f;

	input.SetGamepad(1, snapshot);
	CHECK_FALSE(input.IsGamepadConnected(0));
	CHECK(input.IsGamepadConnected(1));
	CHECK(input.GetGamepadName(1) == "Test pad");
	CHECK(input.IsGamepadButtonPressed(1, GamepadButton::A));
	CHECK(input.GetGamepadAxis(1, GamepadAxis::RightTrigger) == 0.75f);

	input.EndPhase();
	input.SetGamepad(1, snapshot);
	CHECK(input.IsGamepadButtonDown(1, GamepadButton::A));
	CHECK_FALSE(input.IsGamepadButtonPressed(1, GamepadButton::A));

	input.SetGamepad(1, {});
	CHECK_FALSE(input.IsGamepadConnected(1));
	CHECK_FALSE(input.IsGamepadButtonDown(1, GamepadButton::A));
	CHECK(input.IsGamepadButtonReleased(1, GamepadButton::A));
	CHECK(input.GetGamepadAxis(1, GamepadAxis::RightTrigger) == 0.0f);

	// Numbers that do not exist read as "not there".
	CHECK_FALSE(input.IsGamepadConnected(-1));
	CHECK_FALSE(input.IsGamepadButtonDown(99, GamepadButton::A));
}

TEST_CASE("Input: the deadzone removes drift and keeps the full range")
{
	CHECK(InputState::ApplyDeadzone({ 0.1f, 0.05f }) == glm::vec2(0.0f));
	CHECK(InputState::ApplyDeadzone({ 1.0f, 0.0f }).x == doctest::Approx(1.0f));
	CHECK(InputState::ApplyDeadzone({ 0.0f, -1.0f }).y == doctest::Approx(-1.0f));

	// No jump at the edge of the zone, and the direction does not change.
	CHECK(InputState::ApplyDeadzone({ 0.16f, 0.0f }).x < 0.02f);
	const glm::vec2 diagonal = InputState::ApplyDeadzone({ 0.4f, 0.4f });
	CHECK(diagonal.x == doctest::Approx(diagonal.y));
	CHECK(diagonal.x > 0.0f);
}
