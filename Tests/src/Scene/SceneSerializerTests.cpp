// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/FieldFile.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneSerializer.h"
#include "TestFiles.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <limits>

using namespace Engine;

namespace
{

	enum class Mood
	{
		Calm,
		Angry
	};

	struct EverythingComponent
	{
			bool Flag = false;
			int Number = 0;
			float Real = 0.0f;
			glm::vec2 Two = {};
			glm::vec3 Three = {};
			glm::vec4 Four = {};
			glm::quat Turn = glm::identity<glm::quat>();
			std::string Text;
			UUID Friend = UUID::Null();
			AssetHandle Picture;
			Mood Feeling = Mood::Calm;
			std::vector<float> Reals;
			std::vector<UUID> Friends;

			void VisitFields(FieldVisitor& fields)
			{
				static constexpr std::array<std::string_view, 2> moods = { "Calm", "Angry" };
				fields.Visit("Flag", Flag);
				fields.Visit("Number", Number);
				fields.Visit("Real", Real);
				fields.Visit("Two", Two);
				fields.Visit("Three", Three);
				fields.Visit("Four", Four);
				fields.Visit("Turn", Turn);
				fields.Visit("Text", Text);
				fields.Visit("Friend", Friend);
				fields.Visit("Picture", Picture, AssetType::Texture);
				fields.Visit("Feeling", Feeling, moods);
				fields.Visit("Reals", Reals);
				fields.Visit("Friends", Friends);
			}

			bool operator==(const EverythingComponent&) const = default;
	};

	const char* const Header = "Scene: Test\nVersion: 1\nEntities:\n";

}

TEST_CASE("SceneSerializer: save then load gives the same scene")
{
	ComponentRegistry::Register<EverythingComponent>("Everything");
	Scene scene("A \"strange\" name: # 1");
	scene.Settings.Exposure = 0.1f;
	scene.Settings.Sky.Clouds = 0.3f;
	scene.Settings.SkyPhoto = AssetManager::GetHandle("test/Sky.hdr");
	scene.Settings.ToneMapping = ToneMapping::Neutral;

	Entity car = scene.CreateEntity("Car");
	Entity wheel = scene.CreateEntity("Wheel", car);
	const Entity bolt = scene.CreateEntity("Bolt", wheel);
	Entity other = scene.CreateEntity("");
	car.GetTransform().Position = { 0.1f, -1.0e-7f, 123456.789f };
	car.GetTransform().Rotation = glm::normalize(glm::quat(0.3f, 0.1f, -0.7f, 0.2f));
	wheel.GetTransform().Scale = { 1.0f / 3.0f, 2.0f, -1.0f };
	car.Add<EverythingComponent>({
		.Flag = true,
		.Number = -2147483647,
		.Real = std::numeric_limits<float>::min(),
		.Two = { 1.0f, 2.0f },
		.Three = { 0.1f, 0.2f, 0.3f },
		.Four = { 1.0e30f, -1.0e-30f, 0.0f, 16777217.0f },
		.Turn = glm::normalize(glm::quat(0.1f, 0.2f, 0.3f, 0.4f)),
		.Text = "Line 1\nLine 2: \"quotes\", 'more', # no comment, \t tab, \xC3\xA9\xE2\x82\xAC, true, 12",
		.Friend = bolt.GetId(),
		.Picture = AssetManager::GetHandle("test/Picture.png"),
		.Feeling = Mood::Angry,
		.Reals = { 1.5f, -2.5f },
		.Friends = { car.GetId(), other.GetId() },
	});
	wheel.Add<EverythingComponent>();
	wheel.Add<MeshComponent>(
		{ .Mesh = AssetManager::GetHandle("test/Car.glb/meshes/Wheel"), .Materials = { {}, AssetHandle(UUID(77)) } });
	other.Add<CameraComponent>({ .View = CameraComponent::ViewType::Flat, .IsActive = false });
	other.Add<PointLightComponent>({ .Color = { 1.0f, 0.5f, 0.0f }, .Intensity = 3.0f });
	other.Add<SpotLightComponent>();
	other.Add<SunLightComponent>();
	other.Add<SpriteComponent>({ .Columns = 4, .Layer = -3 });
	other.Add<TextComponent>({ .Text = "", .Align = TextComponent::Alignment::Right });

	const std::string text = SceneSerializer::ToText(scene);
	const Scope<Scene> loaded = SceneSerializer::FromText(text, "Test");
	REQUIRE(loaded);
	// Every digit survives, so a second file is the same as the first one.
	CHECK(SceneSerializer::ToText(*loaded) == text);
	CHECK(loaded->Name == scene.Name);
	CHECK(loaded->Settings == scene.Settings);
	CHECK(loaded->GetEntityCount() == 4);
	const Entity newCar = loaded->FindEntity(car.GetId());
	const Entity newWheel = loaded->FindEntity(wheel.GetId());
	const Entity newOther = loaded->FindEntity(other.GetId());
	REQUIRE(newCar);
	REQUIRE(newWheel);
	REQUIRE(newOther);
	CHECK(newCar.GetName() == "Car");
	CHECK(newOther.GetName().empty());
	CHECK(newWheel.GetParent() == newCar);
	CHECK(loaded->FindEntity(bolt.GetId()).GetParent() == newWheel);
	CHECK_FALSE(newOther.GetParent());
	CHECK(newCar.GetTransform() == car.GetTransform());
	CHECK(newWheel.GetTransform() == wheel.GetTransform());
	CHECK(newCar.Get<EverythingComponent>() == car.Get<EverythingComponent>());
	CHECK(newWheel.Get<EverythingComponent>() == EverythingComponent());
	CHECK(newWheel.Get<MeshComponent>() == wheel.Get<MeshComponent>());
	CHECK(newOther.Get<CameraComponent>() == other.Get<CameraComponent>());
	CHECK(newOther.Get<PointLightComponent>() == other.Get<PointLightComponent>());
	CHECK(newOther.Get<SpotLightComponent>() == other.Get<SpotLightComponent>());
	CHECK(newOther.Get<SunLightComponent>() == other.Get<SunLightComponent>());
	CHECK(newOther.Get<SpriteComponent>() == other.Get<SpriteComponent>());
	CHECK(newOther.Get<TextComponent>() == other.Get<TextComponent>());
	// People can read which file is used.
	CHECK(text.find("test/Car.glb/meshes/Wheel") != std::string::npos);
}

TEST_CASE("SceneSerializer: files")
{
	const TemporaryFolder folder("scene");
	Scene scene("Level");
	scene.CreateEntity("Ball");
	CHECK(SceneSerializer::Save(scene, folder / "new/Level.scene"));
	const Scope<Scene> loaded = SceneSerializer::Load(folder / "new/Level.scene");
	REQUIRE(loaded);
	CHECK(loaded->FindEntity("Ball"));
	CHECK(SceneSerializer::Load(folder / "Missing.scene") == nullptr);

	const std::string empty = SceneSerializer::ToText(Scene("Empty"));
	REQUIRE(SceneSerializer::FromText(empty, "Empty"));
	CHECK(SceneSerializer::FromText(empty, "Empty")->GetEntityCount() == 0);
}

TEST_CASE("SceneSerializer: damaged files give no scene")
{
	for (const char* text : { "", "Scene", "[1, 2", "Scene: A\nEntities: []", "Scene: A\nVersion: 99\nEntities: []",
							  "Scene: A\nVersion: x\nEntities: []", "Scene: {A: 1}\nVersion: [1]\nEntities: 5",
							  "a: b\nc: d", "Scene: &a [*a]\nVersion: 1\nEntities: [*b]" })
	{
		CAPTURE(text);
		CHECK(SceneSerializer::FromText(text, "Damaged") == nullptr);
	}
	// Nothing that ends early may crash.
	Scene scene("Level");
	scene.CreateEntity("Child", scene.CreateEntity("Parent")).Add<TextComponent>();
	const std::string text = SceneSerializer::ToText(scene);
	for (size_t length = 0; length < text.size(); length += 7)
		(void)SceneSerializer::FromText(text.substr(0, length), "Cut off");
}

TEST_CASE("SceneSerializer: single mistakes do not lose the rest")
{
	SUBCASE("Wrong and unknown values")
	{
		const Scope<Scene> scene = SceneSerializer::FromText(
			std::string(Header) + R"(
  - Id: 1
    Name: Lamp
    Components:
      Transform: {Position: [1, 2], Rotation: [0, 0, 0, 2], Scale: [2, 2, nan]}
      PointLight: {Intensity: bright, Range: 4, Colour: [1, 1, 1]}
      Camera: {View: Sideways, IsActive: perhaps}
      Text: nothing
  - 5
  - {}
)",
			"Mistakes");
		REQUIRE(scene);
		CHECK(scene->GetEntityCount() == 2);
		const Entity lamp = scene->FindEntity(UUID(1));
		REQUIRE(lamp);
		CHECK(lamp.GetTransform() == TransformComponent());
		CHECK(lamp.Get<PointLightComponent>() == PointLightComponent{ .Range = 4.0f });
		CHECK(lamp.Get<CameraComponent>() == CameraComponent());
		CHECK(lamp.Get<TextComponent>() == TextComponent());
	}
	SUBCASE("Entities with the same id, and parents that do not exist or form a circle")
	{
		const Scope<Scene> scene = SceneSerializer::FromText(
			std::string(Header) + R"(
  - {Id: 1, Name: A, Parent: 2}
  - {Id: 2, Name: B, Parent: 1}
  - {Id: 2, Name: C}
  - {Id: 3, Name: D, Parent: 99}
  - {Id: 4, Name: E, Parent: 4}
  - {Id: 5, Name: F, Parent: 6}
  - {Id: 6, Name: G}
)",
			"Parents");
		REQUIRE(scene);
		CHECK(scene->GetEntityCount() == 7);
		CHECK(scene->FindEntity("A").GetParent() == scene->FindEntity("B"));
		CHECK_FALSE(scene->FindEntity("B").GetParent());
		CHECK_FALSE(scene->FindEntity("D").GetParent());
		CHECK_FALSE(scene->FindEntity("E").GetParent());
		CHECK(scene->FindEntity("F").GetParent() == scene->FindEntity("G")); // The parent may come later.
	}
	SUBCASE("Components of another program stay in the file")
	{
		const std::string text = std::string(Header) + R"(
  - Id: 1
    Name: Door
    Components:
      LockOfAnotherGame: {Key: 5, Opens: [1, 2, 3], Note: "a: b"}
)";
		const Scope<Scene> scene = SceneSerializer::FromText(text, "Unknown");
		REQUIRE(scene);
		const Scope<Scene> copy = scene->Copy();
		const std::string saved = SceneSerializer::ToText(*copy);
		CHECK(saved.find("LockOfAnotherGame") != std::string::npos);
		CHECK(saved.find("[1, 2, 3]") != std::string::npos);
		CHECK(saved.find("a: b") != std::string::npos);
		// And once more
		const Scope<Scene> again = SceneSerializer::FromText(saved, "Unknown");
		REQUIRE(again);
		CHECK(SceneSerializer::ToText(*again) == saved);
	}
}

TEST_CASE("SceneSerializer: custom properties from Blender")
{
	ComponentRegistry::Register<EverythingComponent>("Everything");
	Scene scene;
	Entity entity = scene.CreateEntity();
	SceneSerializer::ReadProperties(
		R"({"PointLight.Range": 5.5, "PointLight.Color": [1.0, 0.5, 0], "Everything": true, "Everything.Number": 3,
			"Camera": {"NearPlane": 0.5}, "cycles": {"a": 1}, "Text": 1})",
		entity);
	CHECK(entity.Get<PointLightComponent>() == PointLightComponent{ .Color = { 1.0f, 0.5f, 0.0f }, .Range = 5.5f });
	CHECK(entity.Get<EverythingComponent>().Number == 3);
	CHECK(entity.Get<CameraComponent>().NearPlane == 0.5f);
	CHECK(entity.Get<TextComponent>() == TextComponent());
	SceneSerializer::ReadProperties("{broken", entity);
	SceneSerializer::ReadProperties("[1, 2]", entity);
}

TEST_CASE("FieldVisitor: values without a meaning are hidden, but not from files")
{
	struct NameList : FieldVisitor
	{
			explicit NameList(UnusedValues unused) : FieldVisitor(unused) {}
			static NameList ForEditor() { return NameList(UnusedValues::Hidden); }
			static NameList ForFiles() { return NameList(UnusedValues::Shown); }
			void OnBool(std::string_view name, bool&) override { Names += std::string(name) + " "; }
			void OnFloats(std::string_view name, std::span<float>, const FieldOptions&) override
			{
				Names += std::string(name) + " ";
			}
			std::string Names;
	};
	struct Lamp
	{
			bool IsOn = false;
			float Power = 1.0f;
			std::vector<float> Times = { 1.0f, 2.0f };
			bool IsLoud = false;

			void VisitFields(FieldVisitor& fields)
			{
				fields.Visit("IsOn", IsOn);
				fields.When(IsOn).Visit("Power", Power);
				fields.When(IsOn).Visit("Times", Times);
				fields.Visit("IsLoud", IsLoud);
			}
	};
	const auto getNames = [](NameList list, Lamp lamp)
	{
		lamp.VisitFields(list);
		return list.Names;
	};
	CHECK(getNames(NameList::ForEditor(), {}) == "IsOn IsLoud ");
	CHECK(getNames(NameList::ForEditor(), { .IsOn = true }) == "IsOn Power   IsLoud ");
	CHECK(getNames(NameList::ForFiles(), {}) == "IsOn Power   IsLoud ");
}

TEST_CASE("FieldFile: settings in a file")
{
	const TemporaryFolder folder("fields");
	EverythingComponent settings;
	settings.Text = "Hello";
	settings.Number = 5;
	CHECK(SaveFields(folder / "Settings.yaml", settings));
	EverythingComponent loaded;
	CHECK(LoadFields(folder / "Settings.yaml", loaded));
	CHECK(loaded == settings);

	CHECK_FALSE(LoadFields(folder / "Missing.yaml", loaded));
	CHECK(FileSystem::WriteText(folder / "Broken.yaml", "Text: [1"));
	CHECK_FALSE(LoadFields(folder / "Broken.yaml", loaded));
	CHECK(loaded == settings);
}
