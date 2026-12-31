// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorDriver.h"
#include "TestSounds.h"
#include "Widgets.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <imgui.h>

#include <ImGuizmo.h>

#include <array>
#include <cmath>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace Editor;
using namespace Engine;
using namespace Tests;

namespace
{

	// Moves while the game runs, and looks at the keyboard.
	struct TestPlayer
	{
			int Steps = 0;
			bool IsPressed = false;

			void OnFixedUpdate(Entity entity, Timestep)
			{
				Steps++;
				entity.GetTransform().Position.x += 0.1f;
			}
			void OnUpdate(Entity, Timestep) { IsPressed = Input::IsKeyDown(Key::Space); }
			void VisitFields(FieldVisitor& fields)
			{
				fields.Visit("Steps", Steps);
				fields.Visit("IsPressed", IsPressed);
			}
	};

	// Locks the mouse, as games do that look around with it.
	struct TestLooker
	{
			void OnStart(Entity) { Input::SetCursorMode(CursorMode::Locked); }
			void VisitFields(FieldVisitor&) {}
	};

	enum class TestMode : uint8_t
	{
		SlowAndSafe,
		Fast
	};

	// One field of every kind
	struct TestFields
	{
			bool IsOn = false;
			int Count = 3;
			float Speed = 2.0f;
			float Angle = 0.0f;
			std::string Title = "Old";
			TestMode Mode = TestMode::SlowAndSafe;
			glm::vec3 Paint = { 1.0f, 0.0f, 0.0f };
			UUID Target = UUID::Null();
			AssetHandle Look;
			std::vector<float> Times = { 1.0f };

			void VisitFields(FieldVisitor& fields)
			{
				fields.Visit("IsOn", IsOn);
				fields.Visit("Count", Count, { .Min = 0.0f, .Max = 10.0f });
				fields.Visit("Speed", Speed);
				fields.Visit("Angle", Angle, { .IsAngle = true });
				fields.Visit("Title", Title);
				static constexpr std::array<std::string_view, 2> names = { "SlowAndSafe", "Fast" };
				fields.Visit("Mode", Mode, names);
				fields.Visit("Paint", Paint, { .IsColor = true });
				fields.Visit("Target", Target);
				fields.Visit("Look", Look, AssetType::Material);
				fields.Visit("Times", Times);
			}
	};

	// Moves the mouse away from the middle of the arrows or rings until it is over one of them.
	glm::vec2 FindHandle(EditorDriver& driver, const glm::vec2& middle, const glm::vec2& direction)
	{
		for (float distance = 24.0f; distance < 200.0f; distance += 4.0f)
		{
			driver.MoveMouse(middle + direction * distance);
			if (ImGuizmo::IsOver())
				return middle + direction * distance;
		}
		FAIL("There is nothing to drag.");
		return middle;
	}

	// How much of a line in the window has the color of an arrow that is being used
	float GetOrangePart(const Image& picture, const glm::vec2& from, const glm::vec2& to)
	{
		constexpr int count = 20;
		int found = 0;
		for (int i = 0; i < count; i++)
		{
			const glm::vec2 point = glm::mix(from, to, static_cast<float>(i) / static_cast<float>(count - 1));
			const auto pixel = picture.GetPixel(static_cast<uint32_t>(point.x), static_cast<uint32_t>(point.y));
			found += pixel[0] > pixel[1] + 40 && pixel[1] > pixel[2] + 20 ? 1 : 0;
		}
		return static_cast<float>(found) / static_cast<float>(count);
	}

	// A flat scene with a sprite in the middle
	Entity AddSprite(EditorDriver& driver)
	{
		driver.Press(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_N);
		return driver.Add("Sprite");
	}

	// Fails the test if the editor or ImGui reports a problem.
	class LogCheck
	{
		public:
			LogCheck()
			{
				std::vector<LogMessage> old;
				m_Start = Log::CopyMessages(0, old);
			}
			~LogCheck()
			{
				std::vector<LogMessage> messages;
				Log::CopyMessages(m_Start, messages);
				for (const LogMessage& message : messages)
					CHECK_MESSAGE(message.Level < LogLevel::Warn, message.Text);
			}

		private:
			uint64_t m_Start = 0;
	};

}

TEST_CASE("Editor: works at every size and in both themes")
{
	const LogCheck log;
	struct Setup
	{
			uint32_t Width;
			uint32_t Height;
			float Scale;
	};
	for (const Setup& setup : { Setup{ 640, 480, 1.0f }, Setup{ 800, 600, 1.0f }, Setup{ 1024, 600, 1.0f },
								Setup{ 1280, 720, 1.0f }, Setup{ 1920, 1080, 1.0f }, Setup{ 2560, 1440, 1.5f } })
	{
		CAPTURE(setup.Width);
		EditorDriver driver(setup.Width, setup.Height);
		driver.GetEditor().GetSettings().Scale = setup.Scale;
		driver.RunFrames(2);
		driver.Click("View");
		driver.Click("Reset the layout");
		driver.RunFrames(4);
		driver.Add("Box");

		// All panels are there, and the scene still has the most space.
		for (const char* name : { "Play", "Move", "Settings", "Name", "Search" })
			CHECK_MESSAGE(driver.Has(name), name);
		const glm::vec2 view = driver.GetEditor().GetViewport().GetSize();
		CHECK(view.x > static_cast<float>(setup.Width) * 0.45f);
		CHECK(view.y > static_cast<float>(setup.Height) * 0.45f);

		driver.SavePicture("Editor " + std::to_string(setup.Width) + " dark");
		driver.Click("Light theme");
		CHECK(driver.GetEditor().GetSettings().Theme == ThemeType::Light);
		driver.SavePicture("Editor " + std::to_string(setup.Width) + " light");
	}
}

TEST_CASE("Editor: adds an entity, changes it, and undoes that")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	driver.Add("Sphere");
	const glm::vec3 start = document.GetSelected().GetTransform().Position;
	CHECK(start.y == doctest::Approx(0.5f)); // It stands on the ground.

	driver.SetNumber("Position X", "2.5");
	CHECK(document.GetSelected().GetTransform().Position.x == 2.5f);
	CHECK(document.GetUndoName() == "Change Position of Sphere");
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(document.GetSelected().GetTransform().Position == start);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Y);
	CHECK(document.GetSelected().GetTransform().Position.x == 2.5f);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK_FALSE(document.GetScene().FindEntity("Sphere"));
	CHECK_FALSE(document.HasChanges());
}

// ---- The view -----------------------------------------------------------------------------------

TEST_CASE("Editor: a click selects, and dragging an arrow moves")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const UUID box = driver.Add("Box").GetId();
	const glm::vec3 start = document.GetSelected().GetTransform().Position;

	driver.ClickAt(driver.GetViewportPoint(0.15f, 0.8f)); // The empty ground
	CHECK(document.GetSelection().empty());
	driver.ClickAt(driver.GetScreenPoint(start + glm::vec3(0.0f, 0.2f, 0.0f)));
	REQUIRE(document.IsSelected(box));

	// The green arrow only goes up.
	const uint32_t revision = document.GetRevision();
	driver.Drag(
		driver.GetScreenPoint(start + glm::vec3(0.0f, 0.55f, 0.0f)),
		driver.GetScreenPoint(start + glm::vec3(0.0f, 1.55f, 0.0f)));
	const glm::vec3 end = document.GetSelected().GetTransform().Position;
	CHECK(end.x == doctest::Approx(start.x));
	CHECK(end.y == doctest::Approx(start.y + 1.0f).epsilon(0.05));
	CHECK(end.z == doctest::Approx(start.z));
	CHECK(document.GetRevision() == revision + 1); // Many small moves, but one step
	CHECK(document.GetUndoName() == "Move Box");
	CHECK(document.IsSelected(box));
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(document.GetSelected().GetTransform().Position == start);

	// The other tools, with their keys
	driver.Press(ImGuiKey_R);
	CHECK(driver.GetEditor().GetViewport().GetTool() == Tool::Scale);
	driver.Drag(
		driver.GetScreenPoint(start + glm::vec3(0.0f, 0.55f, 0.0f)),
		driver.GetScreenPoint(start + glm::vec3(0.0f, 1.0f, 0.0f)));
	CHECK(document.GetSelected().GetTransform().Scale.y > 1.2f);
	CHECK(document.GetSelected().GetTransform().Scale.x == 1.0f);
	CHECK(document.GetUndoName() == "Scale Box");
	driver.Press(ImGuiKey_Q);
	CHECK(driver.GetEditor().GetViewport().GetTool() == Tool::Select);
}

TEST_CASE("Editor: moves in steps")
{
	const LogCheck log;
	EditorDriver driver;
	driver.Add("Box");
	driver.SetNumber("Position X", "0");
	driver.SetNumber("Position Z", "0");
	driver.Click("Move in steps");
	const glm::vec3 start = driver.GetDocument().GetSelected().GetTransform().Position;
	driver.Drag(
		driver.GetScreenPoint(start + glm::vec3(0.0f, 0.55f, 0.0f)),
		driver.GetScreenPoint(start + glm::vec3(0.0f, 1.4f, 0.0f)));
	const float y = driver.GetDocument().GetSelected().GetTransform().Position.y;
	CHECK(y > start.y);
	CHECK(y * 2.0f == doctest::Approx(std::round(y * 2.0f)));
}

TEST_CASE("Editor: the size follows the mouse")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	driver.Add("Box");
	const glm::vec3 position = document.GetSelected().GetTransform().Position;
	driver.Press(ImGuiKey_R);
	const glm::vec2 from = driver.GetScreenPoint(position + glm::vec3(0.0f, 0.55f, 0.0f));
	const glm::vec2 to = driver.GetScreenPoint(position + glm::vec3(0.0f, 1.0f, 0.0f));
	const auto getHeight = [&] { return document.GetSelected().GetTransform().Scale.y; };
	const auto moveSlowly = [&](const glm::vec2& start, const glm::vec2& end)
	{
		for (int i = 1; i <= 20; i++)
			driver.MoveMouse(glm::mix(start, end, static_cast<float>(i) / 20.0f));
	};

	// How many frames it takes does not matter.
	driver.MoveMouse(from);
	driver.RunFrames(1);
	driver.SetMouseButton(MouseButton::Left, true);
	driver.MoveMouse(to);
	const float height = getHeight();
	CHECK(height > 1.2f);
	driver.RunFrames(5);
	CHECK(getHeight() == height);
	moveSlowly(to, from);
	CHECK(getHeight() == doctest::Approx(1.0f).epsilon(0.001));
	moveSlowly(from, to);
	CHECK(getHeight() == doctest::Approx(height).epsilon(0.001));
	driver.SetMouseButton(MouseButton::Left, false);
	driver.RunFrames(2);

	// A click without a movement is no step for undo.
	const uint32_t revision = document.GetRevision();
	driver.ClickAt(from);
	CHECK(document.GetRevision() == revision);
	CHECK(getHeight() == doctest::Approx(height).epsilon(0.001));
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(getHeight() == 1.0f);
}

TEST_CASE("Editor: the arrow stays visible while it is dragged")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const glm::vec3 up(0.0f, 1.0f, 0.0f);
	const glm::vec3 start = driver.Add("Box").GetTransform().Position;
	for (const ImGuiKey tool : { ImGuiKey_W, ImGuiKey_R })
	{
		CAPTURE(ImGui::GetKeyName(tool));
		driver.Press(tool);
		driver.MoveMouse(driver.GetScreenPoint(start + up * 0.55f));
		driver.RunFrames(1);
		driver.SetMouseButton(MouseButton::Left, true);
		driver.MoveMouse(driver.GetScreenPoint(start + up * 0.75f));
		driver.MoveMouse(driver.GetScreenPoint(start + up * 0.95f));
		const glm::vec3 place = document.GetSelected().GetTransform().Position;
		const Image picture = driver.TakePicture();
		CHECK(
			GetOrangePart(picture, driver.GetScreenPoint(place + up * 0.2f), driver.GetScreenPoint(place + up * 0.5f)) >
			0.8f);
		driver.SetMouseButton(MouseButton::Left, false);
		driver.RunFrames(2);
		driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	}
}

TEST_CASE("Editor: something mirrored can be turned and scaled")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const glm::vec3 scale(1.0f, -2.0f, 1.0f); // Upside down
	AddSprite(driver).GetTransform().Scale = scale;
	document.Commit("Turn it over");
	const glm::vec2 middle = driver.GetScreenPoint({});

	driver.Press(ImGuiKey_E);
	const glm::vec2 ring = FindHandle(driver, middle, { 1.0f, 0.0f });
	driver.SetMouseButton(MouseButton::Left, true);
	for (const float degrees : { 10.0f, 25.0f, 40.0f, 55.0f, 60.0f })
	{
		const float angle = glm::radians(degrees);
		driver.MoveMouse(middle + glm::vec2(std::cos(angle), -std::sin(angle)) * (ring.x - middle.x));
		const TransformComponent& turned = document.GetSelected().GetTransform();
		CHECK(turned.Scale == scale);
		CHECK(turned.GetRight().x == doctest::Approx(std::cos(angle)).epsilon(0.03)); // Counter-clockwise
		CHECK(turned.GetRight().y == doctest::Approx(std::sin(angle)).epsilon(0.03));
	}
	driver.SetMouseButton(MouseButton::Left, false);
	driver.RunFrames(2);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);

	driver.Press(ImGuiKey_R);
	const glm::vec2 arrow = FindHandle(driver, middle, { 1.0f, 0.0f });
	driver.Drag(arrow, middle + (arrow - middle) * 1.5f);
	const TransformComponent wider = document.GetSelected().GetTransform();
	CHECK(wider.Scale.x == doctest::Approx(1.5f).epsilon(0.02));
	CHECK(wider.Scale.y == scale.y);
	CHECK(wider.Rotation == glm::identity<glm::quat>());
	const glm::vec2 upwards = FindHandle(driver, middle, { 0.0f, -1.0f });
	driver.Drag(upwards, middle + (upwards - middle) * 1.5f);
	CHECK(document.GetSelected().GetTransform().Scale.y == doctest::Approx(-3.0f).epsilon(0.02));
	CHECK(document.GetSelected().GetTransform().Scale.x == wider.Scale.x);

	// The same with something that is turned. The other axes keep every digit.
	const float angle = glm::radians(25.0f);
	const glm::vec2 direction(std::cos(angle), -std::sin(angle));
	document.GetSelected().GetTransform().Rotation = glm::angleAxis(angle, glm::vec3(0.0f, 0.0f, 1.0f));
	document.GetSelected().GetTransform().Scale = scale;
	document.Commit("Turn it");
	const glm::quat rotation = document.GetSelected().GetTransform().Rotation;
	const glm::vec2 end = FindHandle(driver, middle, direction);
	driver.Drag(end, middle + (end - middle) * 1.5f);
	CHECK(document.GetSelected().GetTransform().Scale.x == doctest::Approx(1.5f).epsilon(0.02));
	CHECK(document.GetSelected().GetTransform().Scale.y == scale.y);
	CHECK(document.GetSelected().GetTransform().Rotation == rotation);
}

TEST_CASE("Editor: several things turn and grow around the last one")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const UUID last = AddSprite(driver).GetId();
	const Entity first = document.GetScene().CreateEntity("First");
	const UUID other = first.GetId();
	document.GetScene().FindEntity(other).GetTransform().Position = { 0.0f, 2.0f, 0.0f };
	document.Commit("Add another one");
	document.Select(document.GetScene().FindEntity(other));
	document.AddToSelection(document.GetScene().FindEntity(last));
	driver.RunFrames(2);
	const glm::vec2 middle = driver.GetScreenPoint({});
	const auto get = [&](UUID id) -> const TransformComponent&
	{ return document.GetScene().FindEntity(id).GetTransform(); };

	driver.Press(ImGuiKey_E);
	const glm::vec2 ring = FindHandle(driver, middle, { 1.0f, 0.0f });
	driver.Drag(ring, middle + glm::vec2(0.0f, middle.x - ring.x)); // A quarter
	CHECK(get(last).Position == glm::vec3(0.0f));
	CHECK(glm::distance(get(other).Position, glm::vec3(-2.0f, 0.0f, 0.0f)) < 0.1f);
	for (const UUID id : { last, other })
		CHECK(glm::degrees(glm::angle(get(id).Rotation)) == doctest::Approx(90.0f).epsilon(0.03));
	CHECK(document.GetUndoName() == "Rotate entities");
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(get(other).Position == glm::vec3(0.0f, 2.0f, 0.0f));

	driver.Press(ImGuiKey_R);
	const glm::vec2 arrow = FindHandle(driver, middle, { 0.0f, -1.0f });
	driver.Drag(arrow, middle + (arrow - middle) * 1.5f);
	for (const UUID id : { last, other })
		CHECK(get(id).Scale.y == doctest::Approx(1.5f).epsilon(0.02));
	CHECK(get(other).Position.y == doctest::Approx(3.0f).epsilon(0.02));
	CHECK(get(last).Position == glm::vec3(0.0f));
}

TEST_CASE("Editor: flies through the scene without using shortcuts")
{
	const LogCheck log;
	EditorDriver driver;
	driver.Add("Box");
	const EditorCamera& camera = driver.GetEditor().GetViewport().GetCamera();
	const glm::vec3 start = camera.GetView().Position;
	const glm::vec3 direction = camera.GetView().GetForward();

	driver.MoveMouse(driver.GetViewportPoint(0.7f, 0.7f));
	driver.SetMouseButton(MouseButton::Right, true);
	CHECK(camera.IsFlying());
	driver.SetKey(ImGuiKey_W, true);
	driver.RunFrames(18);
	driver.SetKey(ImGuiKey_W, false);
	driver.SetKey(ImGuiKey_E, true);
	driver.RunFrames(5);
	driver.SetKey(ImGuiKey_E, false);
	CHECK(driver.GetEditor().GetViewport().GetTool() == Tool::Move); // E is a direction now.
	CHECK(glm::dot(camera.GetView().Position - start, direction) > 0.5f);
	driver.SetMouseButton(MouseButton::Right, false);
	driver.RunFrames(36);
	CHECK_FALSE(camera.IsFlying());
	CHECK_FALSE(camera.IsMoving());
	CHECK(driver.GetApplication().GetWindow().GetCursorMode() == CursorMode::Normal);

	// F brings the selection back.
	driver.Press(ImGuiKey_F);
	driver.RunFrames(48);
	CHECK(
		glm::distance(
			driver.GetScreenPoint(driver.GetDocument().GetSelected().GetTransform().Position),
			driver.GetViewportPoint(0.5f, 0.5f)) < 5.0f);
	// The wheel goes closer.
	const glm::vec3 far = camera.GetView().Position;
	driver.MoveMouse(driver.GetViewportPoint(0.5f, 0.5f));
	driver.Scroll(3.0f);
	driver.RunFrames(36);
	CHECK(glm::length(camera.GetView().Position) < glm::length(far));
	CHECK_FALSE(driver.GetDocument().GetSelection().empty()); // Looking around does not select.
}

TEST_CASE("Editor: the middle moves and scales a sprite in both directions")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	AddSprite(driver).GetTransform().Position.z = 0.5f; // Decides what is in front.
	document.Commit("Move it to the front");
	const glm::vec2 middle = driver.GetScreenPoint({});
	const auto get = [&]() -> const TransformComponent& { return document.GetSelected().GetTransform(); };

	driver.Drag(middle, driver.GetScreenPoint({ -1.5f, 1.0f, 0.0f }));
	CHECK(glm::distance(get().Position, glm::vec3(-1.5f, 1.0f, 0.5f)) < 0.05f);
	CHECK(get().Position.z == 0.5f);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);

	driver.Press(ImGuiKey_R);
	driver.Drag(middle, middle + glm::vec2(100.0f, 0.0f));
	CHECK(get().Scale.x > 1.5f);
	CHECK(get().Scale.y == doctest::Approx(get().Scale.x));
	CHECK(get().Scale.z == 1.0f);
	CHECK(get().Position == glm::vec3(0.0f, 0.0f, 0.5f));
}

TEST_CASE("Editor: works with flat scenes")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	driver.Press(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_N);
	CHECK(driver.GetEditor().GetViewport().IsFlat());
	driver.Click("Add an entity");
	CHECK_FALSE(driver.Has("Box")); // Only what makes sense in 2D
	driver.Click("Sprite");
	REQUIRE(document.GetSelected());
	CHECK(document.GetSelected().GetName() == "Sprite");

	// Move it with the arrow to the right.
	driver.Drag(driver.GetScreenPoint({ 0.7f, 0.0f, 0.0f }), driver.GetScreenPoint({ 2.7f, 0.0f, 0.0f }));
	const glm::vec3 position = document.GetSelected().GetTransform().Position;
	CHECK(position.x == doctest::Approx(2.0f).epsilon(0.05));
	CHECK(position.y == doctest::Approx(0.0f));
	driver.ClickAt(driver.GetViewportPoint(0.1f, 0.9f));
	CHECK(document.GetSelection().empty());
	driver.ClickAt(driver.GetScreenPoint(position + glm::vec3(0.3f, 0.3f, 0.0f)));
	REQUIRE(document.GetSelected());
	CHECK(document.GetSelected().GetName() == "Sprite");
	driver.SavePicture("Editor flat");
}

// ---- The scene tree -----------------------------------------------------------------------------

TEST_CASE("Editor: the scene tree moves, renames, copies and deletes")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	driver.Add("Empty");
	driver.Add("Box");
	driver.Add("Cone");

	driver.Click("Box", "Scene");
	driver.Drag("Box", "Empty");
	CHECK(document.GetScene().FindEntity("Box").GetParent() == document.GetScene().FindEntity("Empty"));
	CHECK(driver.Has("Box", "Scene")); // The branch is open, so people see where it went.

	driver.Click("Box", "Scene");
	driver.Press(ImGuiKey_F2);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
	driver.Type("Crate");
	driver.Press(ImGuiKey_Enter);
	CHECK(document.GetScene().FindEntity("Crate"));
	CHECK(document.GetUndoName() == "Rename Crate");
	driver.Press(ImGuiKey_F2);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
	driver.Type("Wrong");
	driver.Press(ImGuiKey_Escape); // Keeps the old name.
	CHECK(document.GetScene().FindEntity("Crate"));

	driver.RightClick("Crate", "Scene");
	driver.Click("Duplicate");
	CHECK(
		document.GetScene().FindEntity("Empty").GetChildren().begin() !=
		document.GetScene().FindEntity("Empty").GetChildren().end());
	CHECK(document.GetScene().GetEntityCount() == 6);
	driver.RightClick("Empty", "Scene");
	driver.Click("Add below");
	driver.Click("Sphere");
	CHECK(document.GetSelected().GetName() == "Sphere");
	CHECK(document.GetSelected().GetParent() == document.GetScene().FindEntity("Empty"));

	// Several at once
	driver.Click("Cone", "Scene");
	driver.SetKey(ImGuiMod_Ctrl, true);
	driver.Click("Empty", "Scene");
	driver.SetKey(ImGuiMod_Ctrl, false);
	CHECK(document.GetSelection().size() == 2);
	driver.Press(ImGuiKey_Delete);
	CHECK(document.GetScene().GetEntityCount() == 2);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(document.GetScene().GetEntityCount() == 7);

	driver.Click("Search", "Scene");
	driver.Type("con");
	CHECK(driver.Has("Cone", "Scene"));
	CHECK_FALSE(driver.Has("Empty", "Scene"));
	driver.Click("Clear the search");
	CHECK(driver.Has("Empty", "Scene"));
}

// ---- The inspector ------------------------------------------------------------------------------

TEST_CASE("Editor: the names of values become readable")
{
	CHECK(Widgets::ToReadable("CastsShadow") == "Casts shadow");
	CHECK(Widgets::ToReadable("IsActive") == "Active");
	CHECK(Widgets::ToReadable("Island") == "Island");
	CHECK(Widgets::ToReadable("UVScale") == "UV scale");
	CHECK(Widgets::ToReadable("RigidBody2D") == "Rigid body 2D");
	CHECK(Widgets::ToReadable("Layer12") == "Layer 12");
}

TEST_CASE("Editor: the inspector changes every kind of value")
{
	const LogCheck log;
	ComponentRegistry::Register<TestFields>("TestFields");
	const TemporaryAssets assets;
	MaterialFile material;
	REQUIRE(SaveFields(assets.GetPath("assets/Gold.material"), material));
	EditorDriver driver(1280, 1000);
	Document& document = driver.GetDocument();
	driver.Add("Empty");
	driver.Click("Add a component");
	driver.Type("test fi");
	driver.Press(ImGuiKey_Enter);
	REQUIRE(document.GetSelected().Has<TestFields>());
	CHECK(document.GetUndoName() == "Add Test fields");
	const auto get = [&]() -> const TestFields& { return document.GetSelected().Get<TestFields>(); };

	driver.Click("On");
	CHECK(get().IsOn);
	driver.SetNumber("Count", "50");
	CHECK(get().Count == 10); // The limit
	driver.SetNumber("Speed", "7.25");
	CHECK(get().Speed == 7.25f);
	driver.SetNumber("Angle", "90");
	CHECK(get().Angle == doctest::Approx(glm::radians(90.0f)));
	driver.Click("Title");
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
	driver.Type("New title");
	driver.Press(ImGuiKey_Enter);
	CHECK(get().Title == "New title");
	CHECK(document.GetUndoName() == "Change Title of Empty");
	driver.Click("Mode");
	driver.Click("Fast");
	CHECK(get().Mode == TestMode::Fast);
	driver.Click("Target");
	driver.Click("Sun", "##Popup");
	CHECK(get().Target == document.GetScene().FindEntity("Sun").GetId());
	driver.Click("Look");
	driver.Type("gold");
	driver.Press(ImGuiKey_Enter);
	CHECK(AssetManager::GetName(get().Look) == "Gold.material");
	driver.Click("Add an item");
	CHECK(get().Times.size() == 2);
	driver.SetNumber("Times 2", "4");
	CHECK(get().Times[1] == 4.0f);
	driver.SavePicture("Editor fields");
	driver.Click("Remove the last item");
	CHECK(get().Times.size() == 1);

	driver.Click("Options of Test fields");
	driver.Click("Reset");
	CHECK(get().Speed == 2.0f);
	driver.Click("Options of Test fields");
	driver.Click("Remove");
	CHECK_FALSE(document.GetSelected().Has<TestFields>());
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(get().Speed == 7.25f);
}

TEST_CASE("Editor: physics gets the shape of what an entity shows")
{
	using ShapeType = ColliderComponent::ShapeType;
	const LogCheck log;
	EditorDriver driver(1280, 1000);
	Document& document = driver.GetDocument();
	const auto add = [&](std::string_view name)
	{
		driver.Click("Add a component");
		driver.Type(name);
		driver.Press(ImGuiKey_Enter);
	};
	driver.Add("Sphere");
	add("rigid body");
	REQUIRE(document.GetSelected().Has<RigidBodyComponent>());
	// Without a collider, it would fall through everything.
	REQUIRE(document.GetSelected().Has<ColliderComponent>());
	CHECK(document.GetSelected().Get<ColliderComponent>().Shape == ShapeType::Sphere);
	CHECK(driver.Has("Radius"));
	CHECK_FALSE(driver.Has("Size X")); // Only what this shape uses
	driver.Click("Shape");
	driver.Click("Box", "##Combo");
	CHECK(document.GetSelected().Get<ColliderComponent>().Shape == ShapeType::Box);
	CHECK(driver.Has("Size X"));
	CHECK_FALSE(driver.Has("Radius"));
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK_FALSE(document.GetSelected().Has<RigidBodyComponent>());
	CHECK_FALSE(document.GetSelected().Has<ColliderComponent>());

	// A flat floor gets a shape below its surface.
	driver.Add("Plane");
	add("collider");
	const ColliderComponent& floor = document.GetSelected().Get<ColliderComponent>();
	CHECK(floor.Center.y + floor.Size.y * 0.5f == doctest::Approx(0.0f));
	CHECK(floor.Size.y > 0.05f);
	CHECK(floor.Size.x == doctest::Approx(1.0f));

	// A body that already has shapes below it keeps them.
	const Entity parent = driver.Add("Empty");
	Entity child = document.GetScene().CreateEntity("Child", parent);
	child.Add<ColliderComponent>();
	document.Commit("Add a child");
	add("rigid body");
	CHECK(document.GetSelected().Has<RigidBodyComponent>());
	CHECK_FALSE(document.GetSelected().Has<ColliderComponent>());

	driver.Press(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_N);
	driver.Click("Don't save");
	driver.Add("Sprite");
	add("rigid body 2D");
	REQUIRE(document.GetSelected().Has<Collider2DComponent>());
	CHECK(document.GetSelected().Get<Collider2DComponent>().Size == glm::vec2(1.0f));
}

TEST_CASE("Editor: colliders can be seen and clicked")
{
	const LogCheck log;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	Scene& scene = document.GetScene();
	Entity wall = scene.CreateEntity("Wall");
	wall.Add<ColliderComponent>({ .Size = { 3.0f, 2.0f, 0.2f } });
	wall.GetTransform().Position = { 0.0f, 1.0f, -1.0f };
	const auto addShape = [&](float x, const ColliderComponent& collider, AssetHandle mesh)
	{
		Entity entity = scene.CreateEntity("Shape");
		entity.Add<ColliderComponent>(collider);
		if (mesh.IsValid())
			entity.Add<MeshComponent>({ .Mesh = mesh });
		entity.GetTransform().Position = { x, 1.0f, 1.0f };
	};
	addShape(-3.0f, { .Shape = ColliderComponent::ShapeType::Capsule, .Height = 2.0f }, BasicShapes::Capsule);
	addShape(-1.5f, { .Shape = ColliderComponent::ShapeType::Cylinder }, {});
	addShape(1.5f, { .Shape = ColliderComponent::ShapeType::Hull }, BasicShapes::Cone);
	addShape(3.0f, { .Shape = ColliderComponent::ShapeType::Mesh, .IsTrigger = true }, BasicShapes::Sphere);
	document.Commit("Add colliders");
	driver.RunFrames();

	const glm::vec2 point = driver.GetScreenPoint({ 0.0f, 1.0f, -1.0f });
	driver.ClickAt(point);
	CHECK(document.GetSelection().empty()); // Nobody can see it.
	driver.Click("Show all colliders");
	driver.ClickAt(point);
	REQUIRE(document.GetSelected());
	CHECK(document.GetSelected().GetName() == "Wall");
	driver.SavePicture("Editor colliders");
}

TEST_CASE("Editor: the angles of a rotation stay as they were typed")
{
	const LogCheck log;
	EditorDriver driver;
	driver.Add("Box");
	driver.SetNumber("Rotation X", "90");
	driver.SetNumber("Rotation Y", "30");
	driver.SetNumber("Rotation X", "100"); // More than 90 degrees has another way to write it.
	const glm::quat rotation = driver.GetDocument().GetSelected().GetTransform().Rotation;
	const glm::quat expected = glm::angleAxis(glm::radians(30.0f), glm::vec3(0, 1, 0)) *
							   glm::angleAxis(glm::radians(100.0f), glm::vec3(1, 0, 0));
	CHECK(std::abs(glm::dot(rotation, expected)) == doctest::Approx(1.0f));
}

// ---- Files --------------------------------------------------------------------------------------

TEST_CASE("Editor: saves, opens, and asks before changes are lost")
{
	const LogCheck log;
	const TemporaryAssets assets;
	std::filesystem::create_directories(assets.GetPath("assets/levels"));
	EditorDriver driver;
	Document& document = driver.GetDocument();
	driver.Add("Box");

	driver.Press(ImGuiMod_Ctrl | ImGuiKey_S);
	CHECK_FALSE(driver.Has("Box", "Inspector")); // The dialog has the focus.
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
	driver.Type("../Evil");
	driver.Press(ImGuiKey_Enter);
	CHECK(document.HasChanges()); // This name does not work.
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
	driver.Type("Level 1");
	driver.Click("Folder");
	driver.Click("assets/levels");
	driver.Click("Save");
	CHECK(document.GetFileName() == "levels/Level 1.scene");
	CHECK(std::filesystem::exists(assets.GetPath("assets/levels/Level 1.scene")));
	CHECK_FALSE(document.HasChanges());

	// Another scene, with changes
	driver.Add("Cone");
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_N);
	REQUIRE(driver.Has("Don't save"));
	driver.SavePicture("Editor question");
	driver.Press(ImGuiKey_Escape);
	CHECK(document.GetScene().FindEntity("Cone"));
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_N);
	driver.Click("Don't save");
	CHECK(document.GetFileName().empty());
	CHECK_FALSE(document.GetScene().FindEntity("Cone"));

	driver.Press(ImGuiMod_Ctrl | ImGuiKey_O);
	driver.Type("level");
	driver.Press(ImGuiKey_Enter);
	CHECK(document.GetFileName() == "levels/Level 1.scene");
	CHECK(document.GetScene().FindEntity("Box"));
	CHECK_FALSE(document.GetScene().FindEntity("Cone")); // It was not saved.

	// Closing the window asks too.
	driver.Add("Sphere");
	driver.CloseWindow();
	CHECK(driver.GetApplication().IsRunning());
	driver.Click("Save");
	CHECK_FALSE(driver.GetApplication().IsRunning());
	const std::optional<std::string> file = FileSystem::ReadText(assets.GetPath("assets/levels/Level 1.scene"));
	REQUIRE(file);
	CHECK(file->find("Sphere") != std::string::npos);
}

TEST_CASE("Editor: a scene that cannot be saved stays open")
{
	const TemporaryAssets assets;
	std::filesystem::create_directories(assets.GetPath("assets/levels"));
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const auto breakFolder = [&]
	{
		std::filesystem::remove_all(assets.GetPath("assets/levels"));
		REQUIRE(FileSystem::WriteText(assets.GetPath("assets/levels"), "A file with the name of the folder"));
	};
	const auto repairFolder = [&]
	{
		std::filesystem::remove(assets.GetPath("assets/levels"));
		std::filesystem::create_directories(assets.GetPath("assets/levels"));
	};
	driver.Add("Box");

	SUBCASE("with a name")
	{
		REQUIRE(document.SaveAs("levels/Level.scene"));
		driver.Add("Cone");
		breakFolder();
		driver.CloseWindow();
		driver.Click("Save");
	}
	SUBCASE("without a name")
	{
		driver.CloseWindow();
		driver.Click("Save");
		driver.Click("Folder");
		driver.Click("assets/levels");
		breakFolder();
		driver.Click("Save");
	}
	CHECK(driver.GetApplication().IsRunning());
	CHECK(document.HasChanges());

	// The next time, the person only wants to save. Closing the window was long ago.
	repairFolder();
	REQUIRE(document.SaveAs("levels/Level.scene"));
	driver.Add("Sphere");
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_S);
	CHECK_FALSE(document.HasChanges());
	CHECK(driver.GetApplication().IsRunning());
}

TEST_CASE("Editor: a closed window without changes does not ask")
{
	EditorDriver driver;
	driver.CloseWindow();
	CHECK_FALSE(driver.GetApplication().IsRunning());
}

TEST_CASE("Editor: files can be added, made, used and deleted")
{
	const LogCheck log;
	const TemporaryAssets assets;
	EditorDriver driver;
	Document& document = driver.GetDocument();

	driver.Click("New file");
	driver.Click("Folder");
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
	driver.Type("stones");
	driver.Press(ImGuiKey_Enter);
	CHECK(std::filesystem::is_directory(assets.GetPath("assets/stones")));
	driver.DoubleClick("stones", "Assets");
	driver.Click("New file");
	driver.Click("Material");
	driver.Press(ImGuiKey_Enter);
	CHECK(std::filesystem::exists(assets.GetPath("assets/stones/New material.material")));
	CHECK(document.GetSelectedAsset().IsValid());

	// A material changes on the disk too, and undo works for it.
	driver.SetNumber("Roughness", "0.3");
	const AssetHandle material = document.GetSelectedAsset();
	REQUIRE(AssetManager::GetMaterialFile(material));
	CHECK(AssetManager::GetMaterialFile(material)->Values.Roughness == 0.3f);
	CHECK(
		FileSystem::ReadText(assets.GetPath("assets/stones/New material.material"))->find("Roughness: 0.3") !=
		std::string::npos);
	driver.Press(ImGuiMod_Ctrl | ImGuiKey_Z);
	CHECK(AssetManager::GetMaterialFile(material)->Values.Roughness != 0.3f);

	// From the panel on a mesh in the view
	const Entity box = driver.Add("Box");
	const std::optional<ImGuiItem> tile = driver.Find("New material.material", "Assets");
	REQUIRE(tile);
	driver.Drag(tile->GetCenter(), driver.GetScreenPoint(box.GetTransform().Position + glm::vec3(0.0f, 0.2f, 0.0f)));
	REQUIRE(document.GetSelected().Get<MeshComponent>().Materials.size() == 1);
	CHECK(document.GetSelected().Get<MeshComponent>().Materials[0] == material);

	// Files from the desktop go to the folder that is open.
	Image picture(4, 4, 4);
	REQUIRE(picture.SavePng(assets.GetPath("Leaf.png")));
	FilesDroppedEvent dropped({ assets.GetPath("Leaf.png").string() });
	driver.GetApplication().OnEvent(dropped);
	driver.RunFrames(3);
	CHECK(std::filesystem::exists(assets.GetPath("assets/stones/Leaf.png")));
	REQUIRE(driver.Has("Leaf.png", "Assets"));
	driver.SavePicture("Editor assets");

	driver.Click("Leaf.png", "Assets");
	driver.Press(ImGuiKey_Delete);
	driver.Click("Delete");
	CHECK_FALSE(std::filesystem::exists(assets.GetPath("assets/stones/Leaf.png")));
	CHECK(std::filesystem::exists(assets.GetPath(".editor/trash/Leaf.png")));
	CHECK(document.GetScene().FindEntity("Box")); // The key was for the file, not for the box.
}

// ---- The game -----------------------------------------------------------------------------------

TEST_CASE("Editor: plays the game and gives it the keyboard")
{
	const LogCheck log;
	ComponentRegistry::Register<TestPlayer>("TestPlayer");
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const UUID id = driver.Add("Empty").GetId();
	document.GetSelected().Add<TestPlayer>();
	document.Commit("Add a player");
	const auto get = [&]() -> const TestPlayer& { return document.GetScene().FindEntity(id).Get<TestPlayer>(); };

	driver.Press(ImGuiKey_F5);
	REQUIRE(document.IsPlaying());
	driver.SetKey(ImGuiKey_Space, true);
	driver.RunFrames(30);
	CHECK(get().Steps > 0);
	CHECK(get().IsPressed);
	driver.SetKey(ImGuiKey_Space, false);
	driver.SavePicture("Editor playing");

	// While paused, the keyboard belongs to the editor again.
	driver.Press(ImGuiKey_F6);
	CHECK(document.GetPlayState() == PlayState::Paused);
	const int steps = get().Steps;
	driver.RunFrames(10);
	CHECK(get().Steps == steps);
	driver.Press(ImGuiKey_F7);
	driver.RunFrames(10);
	CHECK(get().Steps == steps + 1);
	driver.SetKey(ImGuiKey_Space, true);
	CHECK_FALSE(get().IsPressed);
	driver.SetKey(ImGuiKey_Space, false);

	driver.Press(ImGuiKey_F5);
	CHECK_FALSE(document.IsPlaying());
	CHECK(get().Steps == 0); // Everything is as it was before.
	CHECK(document.GetUndoName() == "Add a player");
	driver.Click("Play");
	CHECK(document.IsPlaying());
	driver.Click("Stop");
	CHECK_FALSE(document.IsPlaying());
}

TEST_CASE("Editor: the mouse is free when the game stops or asks something")
{
	const LogCheck log;
	const TemporaryAssets assets;
	ComponentRegistry::Register<TestLooker>("TestLooker");
	EditorDriver driver;
	Document& document = driver.GetDocument();
	driver.Add("Empty");
	document.GetSelected().Add<TestLooker>();
	document.Commit("Add a camera");
	const auto getMode = [&] { return driver.GetApplication().GetWindow().GetCursorMode(); };
	driver.Press(ImGuiKey_F5);
	REQUIRE(document.IsPlaying());
	REQUIRE(getMode() == CursorMode::Locked);

	SUBCASE("a key stops it")
	{
		driver.Press(ImGuiKey_F5);
		CHECK_FALSE(document.IsPlaying());
	}
	SUBCASE("another scene is opened")
	{
		document.NewScene(false);
		driver.RunFrames(2);
		CHECK_FALSE(document.IsPlaying());
	}
	SUBCASE("the window is closed")
	{
		driver.CloseWindow();
		REQUIRE(driver.Has("Don't save"));
		CHECK(getMode() == CursorMode::Normal); // To click on an answer
		CHECK(document.GetPlayState() == PlayState::Paused);
		driver.Click("Cancel");
		driver.Press(ImGuiKey_F6);
		CHECK(document.GetPlayState() == PlayState::Playing);
		CHECK(getMode() == CursorMode::Locked);
		driver.CloseWindow();
		driver.Click("Save");
		CHECK_FALSE(document.IsPlaying());
		CHECK(driver.Has("Folder")); // The scene has no name yet.
	}
	CHECK(getMode() == CursorMode::Normal);
}

// ---- Settings -----------------------------------------------------------------------------------

TEST_CASE("Editor: the sample scene plays")
{
	const LogCheck log;
	EditorDriver driver(1280, 720, { .Scene = "sandbox/Windmills.scene", .KeepsFiles = false });
	Document& document = driver.GetDocument();
	REQUIRE(document.GetScene().FindEntity("Prize"));
	const float start = document.GetScene().FindEntity("Prize").GetTransform().Position.y;
	driver.Press(ImGuiKey_F5);
	driver.RunFrames(60); // One second
	const auto getHeight = [&] { return document.GetScene().FindEntity("Prize").GetTransform().Position.y; };
	CHECK(getHeight() == doctest::Approx(start).epsilon(0.001)); // The crates stand still.
	driver.RunFrames(240);
	CHECK(getHeight() < start - 1.0f); // The ball has hit them.
	driver.Press(ImGuiKey_F5);
	CHECK(getHeight() == start);
}

TEST_CASE("Editor: remembers its settings, the layout and the last scene")
{
	const LogCheck log;
	const TemporaryAssets assets;
	{
		EditorDriver driver(1280, 720, {});
		driver.Click("Settings");
		REQUIRE(driver.Has("Dark"));
		driver.Click("Light");
		driver.SavePicture("Editor settings");
		driver.Press(ImGuiKey_Escape);
		CHECK_FALSE(driver.Has("Dark"));
		driver.Click("View");
		driver.Click("Log", "View###Menu");
		driver.Press(ImGuiMod_Ctrl | ImGuiKey_S);
		driver.Press(ImGuiMod_Ctrl | ImGuiKey_A);
		driver.Type("First");
		driver.Press(ImGuiKey_Enter);
		CHECK(std::filesystem::exists(assets.GetPath(".editor/Settings.yaml")));
	}
	CHECK(std::filesystem::exists(assets.GetPath(".editor/Layout.ini")));
	EditorDriver driver(1280, 720, {});
	CHECK(driver.GetEditor().GetSettings().Theme == ThemeType::Light);
	CHECK_FALSE(driver.GetEditor().GetSettings().ShowsLog);
	CHECK(driver.GetDocument().GetFileName() == "First.scene");
	CHECK(driver.GetEditor().GetViewport().GetSize().x > 400.0f);
}

TEST_CASE("Editor: restores work after a crash")
{
	const LogCheck log;
	const TemporaryAssets assets;
	{
		EditorDriver driver(1280, 720, {});
		driver.Add("Box");
		driver.Press(ImGuiKey_F5); // The game could crash, so the work is protected before it starts.
		CHECK(std::filesystem::exists(assets.GetPath(".editor/Unsaved.scene")));
		// As if the program had ended here
		std::filesystem::copy(assets.GetPath(".editor"), assets.GetPath("copy"));
	}
	CHECK_FALSE(std::filesystem::exists(assets.GetPath(".editor/Unsaved.scene"))); // A normal end
	std::filesystem::remove_all(assets.GetPath(".editor"));
	std::filesystem::rename(assets.GetPath("copy"), assets.GetPath(".editor"));

	EditorDriver driver(1280, 720, {});
	CHECK_FALSE(driver.GetDocument().GetScene().FindEntity("Box"));
	driver.Click("Restore");
	CHECK(driver.GetDocument().GetScene().FindEntity("Box"));
	CHECK(driver.GetDocument().HasChanges());
}

TEST_CASE("Editor: work that cannot be restored is not deleted")
{
	const TemporaryAssets assets;
	const std::string text = "Entities: [this is damaged";
	std::filesystem::create_directories(assets.GetPath(".editor"));
	// It happens twice, and the second time must not replace the first one.
	for (const char* kept : { ".editor/Damaged.scene", ".editor/Damaged 2.scene" })
	{
		REQUIRE(FileSystem::WriteText(assets.GetPath(".editor/Unsaved.scene"), text + kept));
		{
			EditorDriver driver(1280, 720, {});
			driver.Click("Restore");
			CHECK_FALSE(driver.Has("Restore"));
		}
		CHECK(FileSystem::ReadText(assets.GetPath(kept)) == text + kept);
		CHECK_FALSE(std::filesystem::exists(assets.GetPath(".editor/Unsaved.scene")));
	}
	// Nobody asks again.
	EditorDriver driver(1280, 720, {});
	CHECK_FALSE(driver.Has("Restore"));
}

TEST_CASE("Editor: the panels keep their part of the window")
{
	const LogCheck log;
	EditorDriver driver(1280, 720);
	const glm::vec2 before = driver.GetEditor().GetViewport().GetSize() / glm::vec2(1280.0f, 720.0f);
	driver.Resize(1920, 1080);
	const glm::vec2 large = driver.GetEditor().GetViewport().GetSize() / glm::vec2(1920.0f, 1080.0f);
	CHECK(large.x == doctest::Approx(before.x).epsilon(0.03));
	CHECK(large.y == doctest::Approx(before.y).epsilon(0.05));
	driver.Resize(700, 500);
	const glm::vec2 small = driver.GetEditor().GetViewport().GetSize() / glm::vec2(700.0f, 500.0f);
	CHECK(small.x == doctest::Approx(before.x).epsilon(0.06));
	CHECK(small.y == doctest::Approx(before.y).epsilon(0.12));
	driver.SavePicture("Editor resized");
	driver.Resize(1280, 720);
	const glm::vec2 after = driver.GetEditor().GetViewport().GetSize() / glm::vec2(1280.0f, 720.0f);
	CHECK(after.x == doctest::Approx(before.x).epsilon(0.03));
	CHECK(after.y == doctest::Approx(before.y).epsilon(0.03));
}

TEST_CASE("Editor: sound files can be tried out, placed and played")
{
	const LogCheck log;
	const TemporaryAssets assets;
	SaveWave(assets.GetPath("assets/Beep.wav"), CreateTone(1.0f));
	EditorDriver driver;
	Document& document = driver.GetDocument();
	const size_t count = document.GetScene().GetEntityCount();
	const auto isLoud = [&]
	{
		driver.RunFrames(6);
		return Listen().GetSum() > 0.1f;
	};

	// Listening to a file, with the button of the inspector or a double click
	driver.Click("Beep.wav", "Assets");
	CHECK_FALSE(isLoud());
	driver.Click("Play", "Inspector");
	CHECK(isLoud());
	driver.SavePicture("Editor sound file");
	driver.Click("Stop", "Inspector");
	CHECK_FALSE(isLoud());
	driver.DoubleClick("Beep.wav", "Assets");
	CHECK(isLoud());
	driver.RunFrames(80);
	CHECK(Audio::GetPlayingCount() == 0);
	CHECK(driver.Has("Play", "Inspector"));
	CHECK(document.GetScene().GetEntityCount() == count);

	// In the scene it is silent until the game runs.
	driver.Drag(driver.Find("Beep.wav", "Assets")->GetCenter(), driver.GetViewportPoint(0.5f, 0.6f));
	const Entity placed = document.GetSelected();
	REQUIRE(placed);
	CHECK(placed.GetName() == "Beep");
	CHECK(placed.Get<SoundSourceComponent>().Sound == AssetManager::GetHandle("Beep.wav"));
	CHECK_FALSE(isLoud());
	driver.SavePicture("Editor sound in the scene");
	driver.ClickAt(driver.GetViewportPoint(0.1f, 0.9f));
	CHECK_FALSE(document.GetSelected());
	driver.ClickAt(driver.GetScreenPoint(placed.GetTransform().Position)); // Its icon
	CHECK(document.GetSelected() == placed);

	driver.Press(ImGuiKey_F5);
	CHECK(isLoud());
	driver.Press(ImGuiKey_F6);
	CHECK_FALSE(isLoud());
	CHECK(Audio::GetPlayingCount() == 1);
	driver.DoubleClick("Beep.wav", "Assets"); // Works during a pause too.
	CHECK(isLoud());
	driver.RunFrames(20); // Four fast clicks would not be two double clicks.
	CHECK(isLoud());
	driver.DoubleClick("Beep.wav", "Assets");
	CHECK_FALSE(isLoud());
	driver.Press(ImGuiKey_F6);
	CHECK(isLoud());

	// The next game does not start with the settings of the last one.
	Audio::SetPaused(SoundGroup::Music, true);
	driver.Press(ImGuiKey_F6);
	driver.Press(ImGuiKey_F6);
	CHECK(Audio::IsPaused(SoundGroup::Music));
	CHECK_FALSE(Audio::IsPaused(SoundGroup::Effects));
	Audio::SetVolume(0.0f);
	driver.Press(ImGuiKey_F5);
	CHECK_FALSE(isLoud());
	CHECK(Audio::GetPlayingCount() == 0);
	CHECK_FALSE(Audio::IsPaused(SoundGroup::Music));
	CHECK(Audio::GetVolume() == 1.0f);
}

TEST_CASE("Editor: selected particles fly without starting the game")
{
	const LogCheck log;
	const TemporaryAssets assets;
	EditorDriver driver;
	Document& document = driver.GetDocument();
	Entity fire = document.GetScene().CreateEntity("Fire");
	fire.Add<ParticleEmitterComponent>();
	Entity bang = document.GetScene().CreateEntity("Bang", fire);
	bang.Add<ParticleEmitterComponent>({ .Rate = 0.0f, .Burst = 20, .Lifetime = 0.2f, .IsRemovedAtEnd = true });
	document.Commit("Create Fire");
	const UUID fireId = fire.GetId();
	const UUID bangId = bang.GetId();
	const auto count = [&](UUID id)
	{
		const Entity entity = document.GetScene().FindEntity(id);
		REQUIRE(entity);
		return entity.Get<ParticleEmitterComponent>().Cloud.Particles.size();
	};
	document.ClearSelection();
	driver.RunFrames(10);
	CHECK(count(fireId) == 0);

	document.Select(document.GetScene().FindEntity(fireId));
	driver.RunFrames(6);
	CHECK(count(fireId) > 0);
	CHECK(count(bangId) == 20);
	CHECK(driver.Has("Burst", "Inspector"));
	driver.SavePicture("Editor particles");
	driver.RunFrames(40);
	CHECK(count(bangId) == 0); // It is over, but still a part of the scene.
	document.ClearSelection();
	driver.RunFrames(2);
	CHECK(count(fireId) == 0);

	driver.Press(ImGuiKey_F5);
	driver.RunFrames(6);
	CHECK(count(fireId) > 0);
	driver.Press(ImGuiKey_F5); // Stops it
	driver.RunFrames(2);
	CHECK(count(fireId) == 0);
}
