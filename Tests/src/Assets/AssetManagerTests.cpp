// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/BasicShapes.h"
#include "Engine/Assets/MaterialFile.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Timer.h"
#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Physics/PhysicsWorld.h"
#include "Engine/Renderer/Environment.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/Image.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/FieldFile.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneSerializer.h"
#include "TestFiles.h"
#include "TestGraphics.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <thread>

using namespace Engine;

static const std::string Features = std::string(ENGINE_TEST_DIRECTORY) + "/models/Features.glb";

static void SaveImage(const std::filesystem::path& path, uint32_t size, uint8_t red)
{
	Image image(size, size, 3);
	for (uint32_t i = 0; i < size * size; i++)
		image.GetPixel(i % size, i / size)[0] = red;
	REQUIRE(image.SavePng(path));
}

// Files are only checked every half second, and a new time must be there twice.
template <typename Condition>
static bool UpdateUntil(const Condition& condition)
{
	const Timer timer;
	while (!condition() && timer.GetSeconds() < 10.0f)
	{
		AssetManager::Update();
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	return condition();
}

TEST_CASE("AssetManager: names and handles")
{
	const AssetHandle handle = AssetManager::GetHandle("mygame/Car.glb");
	CHECK(handle.IsValid());
	CHECK(handle == AssetHandle::FromName("mygame/Car.glb"));
	CHECK(handle == AssetManager::GetHandle("mygame\\other/..\\Car.glb"));
	CHECK(handle == AssetManager::GetHandle("./mygame//Car.glb"));
	CHECK(AssetManager::GetName(handle) == "mygame/Car.glb");
	CHECK(AssetManager::GetPath(handle) == FileSystem::GetAssetPath("mygame/Car.glb"));
	CHECK_FALSE(AssetManager::GetHandle("").IsValid());
	CHECK(AssetManager::GetName(AssetHandle(UUID(12345))).empty());

	CHECK(AssetManager::GetType("a/B.PNG") == AssetType::Texture);
	CHECK(AssetManager::GetType("a/b.glb") == AssetType::Scene);
	CHECK(AssetManager::GetType("a/b.scene") == AssetType::Scene);
	CHECK(AssetManager::GetType("a/b.glb/meshes/x.png") == AssetType::Mesh);
	CHECK(AssetManager::GetType("a/b.glb/materials/x") == AssetType::Material);
	CHECK(AssetManager::GetType("engine/Box") == AssetType::Mesh);
	CHECK(AssetManager::GetType("a/meshes/b") == AssetType::None);
	CHECK(AssetManager::GetType("a/b.wav") == AssetType::Sound);
	const AssetHandle image = AssetManager::GetHandle("a/b.png");
	const AssetHandle data = AssetManager::GetDataImage(image);
	CHECK(data != image);
	CHECK(AssetManager::GetDataImage(data) == data);
	CHECK(AssetManager::GetPath(data) == AssetManager::GetPath(image));
	CHECK(AssetManager::GetType(AssetManager::GetName(data)) == AssetType::Texture);
	CHECK_FALSE(AssetManager::GetDataImage({}).IsValid());
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: files load in the background, once")
{
	const TemporaryFolder folder("assets");
	SaveImage(folder / "Red.png", 16, 200);
	const AssetHandle handle = AssetManager::GetHandle((folder / "Red.png").string());
	CHECK(AssetManager::GetState(handle) == AssetState::Waiting);
	CHECK(AssetManager::Get<Texture>(handle) == nullptr);
	CHECK(AssetManager::GetState(handle) == AssetState::Loading);
	CHECK(AssetManager::IsLoading());
	AssetManager::WaitForAll();
	CHECK_FALSE(AssetManager::IsLoading());
	const Ref<Texture> texture = AssetManager::Get<Texture>(handle);
	REQUIRE(texture);
	CHECK(texture->GetWidth() == 16);
	CHECK(texture->GetFormat() == TextureFormat::SRGBA8);
	CHECK(AssetManager::Load<Texture>(handle) == texture);
	const Ref<Texture> data = AssetManager::Load<Texture>(AssetManager::GetDataImage(handle));
	REQUIRE(data);
	CHECK(data->GetFormat() == TextureFormat::RGBA8);

	CHECK(AssetManager::Get<Texture>(AssetHandle()) == nullptr);
	REQUIRE(AssetManager::Load<Mesh>(BasicShapes::Sphere));
	CHECK(AssetManager::Load<Mesh>(BasicShapes::Sphere)->GetName() == "Sphere");
	CHECK(AssetManager::Load<Font>("engine/fonts/Roboto-Medium.ttf")->MeasureLine("Hello") > 1.0f);
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: missing and damaged files become pink")
{
	const TemporaryFolder folder("assets");
	REQUIRE(FileSystem::WriteText(folder / "Broken.png", "This is no image."));
	REQUIRE(FileSystem::WriteText(folder / "Broken.glb", "This is no model."));
	REQUIRE(FileSystem::WriteText(folder / "Broken.hdr", "This is no sky."));
	REQUIRE(FileSystem::WriteText(folder / "Broken.ttf", "This is no font."));
	REQUIRE(FileSystem::WriteText(folder / "Broken.material", "[1, 2"));
	REQUIRE(FileSystem::WriteText(folder / "Broken.scene", "nothing"));
	REQUIRE(FileSystem::WriteText(folder / "Strange.xyz", "?"));
	const auto path = [&](std::string_view name) { return (folder / name).string(); };

	const Ref<Texture> pink = AssetManager::Load<Texture>(path("Missing.png"));
	REQUIRE(pink);
	CHECK(AssetManager::GetState(AssetManager::GetHandle(path("Missing.png"))) == AssetState::Failed);
	CHECK(AssetManager::Load<Texture>(path("Broken.png")) == pink);
	CHECK(AssetManager::Load<Texture>(path("Strange.xyz")) == pink);
	CHECK(AssetManager::Load<Texture>(AssetHandle(UUID(987654321))) == pink);
	const Ref<Mesh> pinkMesh = AssetManager::Load<Mesh>(path("Broken.glb/meshes/Wheel"));
	REQUIRE(pinkMesh);
	CHECK(AssetManager::Load<Mesh>(path("Missing.glb/meshes/Wheel")) == pinkMesh);
	CHECK(AssetManager::Load<Mesh>(Features + "/meshes/Nothing") == pinkMesh);
	CHECK(AssetManager::Load<Material>(path("Broken.material"))->IsUnlit);
	CHECK(AssetManager::Load<Material>(Features + "/materials/Nothing")->IsUnlit);
	CHECK(AssetManager::Load<Scene>(path("Broken.glb")) == nullptr);
	CHECK(AssetManager::Load<Scene>(path("Broken.scene")) == nullptr);
	CHECK(AssetManager::Load<Environment>(path("Broken.hdr")) == nullptr);
	CHECK(AssetManager::Load<Font>(path("Broken.ttf")) == Renderer::GetDefaultFont());
	// The right name in the wrong place
	CHECK(AssetManager::Load<Mesh>(path("Missing.png")) == pinkMesh);
	CHECK(AssetManager::Load<Texture>(BasicShapes::Box) == pink);
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: models have parts")
{
	// Asking for a part loads the whole file.
	const AssetHandle wheel = AssetManager::GetHandle(Features + "/meshes/WheelMesh");
	const Ref<Mesh> wheelMesh = AssetManager::Load<Mesh>(wheel);
	REQUIRE(wheelMesh);
	CHECK(wheelMesh->GetName() == "WheelMesh");
	REQUIRE(wheelMesh->Materials.size() == 1);
	const Ref<Material> rubber = AssetManager::Load<Material>(Features + "/materials/Rubber");
	CHECK(wheelMesh->Materials[0] == rubber);
	const Ref<Material> plate = AssetManager::Load<Material>(Features + "/materials/Plate");
	REQUIRE(plate->NormalImage);
	CHECK(plate->NormalImage->GetFormat() == TextureFormat::RGBA8);

	const Ref<Scene> model = AssetManager::Get<Scene>(AssetManager::GetHandle(Features));
	REQUIRE(model);
	CHECK(model->Name == "Features");
	const Entity left = model->FindEntity("Wheel L");
	REQUIRE(left);
	CHECK(left.Get<MeshComponent>().Mesh == wheel);
	CHECK(left.GetParent() == model->FindEntity("Body"));
	CHECK(model->FindEntity("Lamp").Has<PointLightComponent>());
	CHECK(model->FindEntity("Spot").Has<SpotLightComponent>());
	CHECK(model->FindEntity("Sun").Has<SunLightComponent>());
	CHECK(model->FindActiveCamera() == model->FindEntity("Camera"));
	// The custom properties
	CHECK(model->FindEntity("Body").Get<PointLightComponent>().Range == 7.5f);
	CHECK(model->FindEntity("Body").Get<TextComponent>().Text == "Hello");
	CHECK(model->FindEntity("Body").Get<TextComponent>().Layer == 3);

	Scene level;
	const Entity copy = level.Instantiate(*model);
	CHECK(copy.GetName() == "Features");
	CHECK(level.GetEntityCount() == model->GetEntityCount() + 1);

	const std::vector<std::string> meshes = AssetManager::FindAll(AssetType::Mesh);
	CHECK(std::ranges::is_sorted(meshes));
	CHECK(std::ranges::count(meshes, "engine/Box") == 1);
	CHECK(std::ranges::count(meshes, AssetManager::GetName(wheel)) == 1);
	const std::vector<std::string> fonts = AssetManager::FindAll(AssetType::Font);
	CHECK(std::ranges::count(fonts, "engine/fonts/Roboto-Medium.ttf") == 1);
}

TEST_CASE_FIXTURE(
	Tests::GraphicsFixture, "AssetManager: objects with the names of colliders are only shapes for physics")
{
	using ShapeType = ColliderComponent::ShapeType;
	const Ref<Scene> model = AssetManager::Load<Scene>(std::string(ENGINE_TEST_DIRECTORY) + "/models/Colliders.glb");
	REQUIRE(model);
	const auto getCollider = [&](std::string_view name) -> const ColliderComponent&
	{
		const Entity entity = model->FindEntity(name);
		REQUIRE(entity);
		CHECK_FALSE(entity.Has<MeshComponent>());
		REQUIRE(entity.Has<ColliderComponent>());
		return entity.Get<ColliderComponent>();
	};
	// The size is the one of the mesh. The scale of the object stays in its transform.
	const ColliderComponent& box = getCollider("COL_box_crate");
	CHECK(box.Shape == ShapeType::Box);
	CHECK(glm::distance(box.Size, { 1.0f, 1.0f, 1.0f }) < 0.001f);
	CHECK(glm::distance(box.Center, { 0.0f, 0.5f, 0.0f }) < 0.001f);
	CHECK(box.Friction == 0.25f); // A custom property
	CHECK(getCollider("COL_hull_stone").Shape == ShapeType::Hull);
	CHECK(getCollider("COL_mesh_ramp").Shape == ShapeType::Mesh);
	CHECK(getCollider("COL_box_goal").IsTrigger);
	CHECK(model->FindEntity("Crate").Has<MeshComponent>());
	CHECK(model->FindEntity("Crate").Get<RigidBodyComponent>().Mass == 12.0f);
	REQUIRE(model->FindEntity("SPAWN_player"));

	// A game can use the model without doing anything else.
	Scene level;
	level.Instantiate(*model);
	level.CreateEntity("Ground").Add<ColliderComponent>(
		{ .Center = { 0.0f, -0.5f, 0.0f }, .Size = { 40.0f, 1.0f, 40.0f } });
	for (int i = 0; i < 240; i++)
		level.FixedUpdate(1.0f / 120.0f);
	CHECK(level.FindEntity("Crate").GetTransform().Position.y == doctest::Approx(0.0f).epsilon(0.02));
	const auto getHeight = [&](float x, float z)
	{
		const auto hit = level.GetPhysics().CastRay({ { x, 5.0f, z }, { 0.0f, -1.0f, 0.0f } }, 10.0f);
		return hit ? hit->Position.y : -1.0f;
	};
	CHECK(getHeight(5.0f, 0.0f) == doctest::Approx(1.0f).epsilon(0.03)); // The top of the pyramid
	CHECK(getHeight(5.5f, 0.0f) == doctest::Approx(0.5f).epsilon(0.03));
	CHECK(getHeight(-5.0f, -1.0f) == doctest::Approx(0.75f).epsilon(0.01)); // The ramp goes up along +Y of Blender.
	CHECK(getHeight(-5.0f, 1.0f) == doctest::Approx(0.25f).epsilon(0.01));
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: material files")
{
	const TemporaryFolder folder("assets");
	SaveImage(folder / "Color.png", 8, 100);
	SaveImage(folder / "Normal.png", 8, 128);
	MaterialFile file;
	file.Values.BaseColor = { 0.5f, 0.25f, 1.0f, 1.0f };
	file.Values.Metallic = 0.75f;
	file.Values.Emissive = { 4.0f, 0.0f, 0.0f };
	file.Values.Alpha = AlphaMode::Mask;
	file.BaseColorImage = AssetManager::GetHandle((folder / "Color.png").string());
	file.NormalImage = AssetManager::GetHandle((folder / "Normal.png").string());
	REQUIRE(SaveFields(folder / "Metal.material", file));

	const AssetHandle handle = AssetManager::GetHandle((folder / "Metal.material").string());
	const Ref<Material> material = AssetManager::Get<Material>(handle);
	REQUIRE(material); // The values are there at once, and the images follow.
	CHECK(material->Name == "Metal");
	CHECK(material->BaseColor == file.Values.BaseColor);
	CHECK(material->Metallic == 0.75f);
	CHECK(material->Alpha == AlphaMode::Mask);
	CHECK_FALSE(material->BaseColorImage);
	AssetManager::WaitForAll();
	REQUIRE(material->BaseColorImage);
	CHECK(material->BaseColorImage->GetFormat() == TextureFormat::SRGBA8);
	REQUIRE(material->NormalImage);
	CHECK(material->NormalImage->GetFormat() == TextureFormat::RGBA8);

	// Changes reach everything that uses the material.
	const MaterialFile* current = AssetManager::GetMaterialFile(handle);
	REQUIRE(current);
	MaterialFile changed = *current;
	changed.Values.Roughness = 0.125f;
	changed.NormalImage = {};
	AssetManager::SetMaterialFile(handle, changed);
	CHECK(AssetManager::Get<Material>(handle) == material);
	CHECK(material->Roughness == 0.125f);
	CHECK_FALSE(material->NormalImage);
	CHECK(material->BaseColorImage);
	CHECK(AssetManager::GetMaterialFile(BasicShapes::Box) == nullptr);
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: changed files load again")
{
	const TemporaryFolder folder("assets");
	const std::filesystem::path path = folder / "Image.png";
	const AssetHandle handle = AssetManager::GetHandle(path.string());
	const Ref<Texture> pink = AssetManager::Load<Texture>(handle);
	// The file appears after somebody has asked for it.
	SaveImage(path, 16, 50);
	CHECK(UpdateUntil([&] { return AssetManager::Load<Texture>(handle)->GetWidth() == 16; }));
	const Ref<Texture> first = AssetManager::Load<Texture>(handle);

	SaveImage(path, 32, 50);
	std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(2));
	// The old image stays until the new one is there.
	CHECK(UpdateUntil([&] { return AssetManager::Get<Texture>(handle) != first; }));
	REQUIRE(AssetManager::Get<Texture>(handle));
	CHECK(AssetManager::Get<Texture>(handle)->GetWidth() == 32);

	// A broken file does not replace a good one.
	const Ref<Texture> second = AssetManager::Get<Texture>(handle);
	REQUIRE(FileSystem::WriteText(path, "broken"));
	std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(4));
	const Timer timer;
	(void)UpdateUntil([&] { return timer.GetSeconds() > 1.5f; });
	CHECK(AssetManager::Get<Texture>(handle) == second);
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: objects of the program")
{
	Scene prefab("Rock");
	prefab.CreateEntity("Rock").Add<MeshComponent>({ .Mesh = BasicShapes::Sphere });
	const AssetHandle handle = AssetManager::Add("mygame/Rock", Ref<Scene>(prefab.Copy()));
	REQUIRE(AssetManager::Get<Scene>(handle));
	CHECK(AssetManager::Get<Scene>(handle)->FindEntity("Rock"));
	const std::vector<std::string> scenes = AssetManager::FindAll(AssetType::Scene);
	CHECK(std::ranges::count(scenes, "mygame/Rock") == 1);
	CHECK(std::ranges::count(AssetManager::FindAll(AssetType::Mesh), "mygame/Rock") == 0);

	const TemporaryFolder folder("assets");
	REQUIRE(SceneSerializer::Save(prefab, folder / "Rock.scene"));
	const Ref<Scene> loaded = AssetManager::Get<Scene>(AssetManager::GetHandle((folder / "Rock.scene").string()));
	REQUIRE(loaded);
	CHECK(loaded->FindEntity("Rock").Get<MeshComponent>().Mesh == BasicShapes::Sphere);
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: a damaged image makes its material pink")
{
	const TemporaryFolder folder("assets");
	REQUIRE(FileSystem::WriteText(folder / "Broken.png", "This is no image."));
	MaterialFile file;
	file.BaseColorImage = AssetManager::GetHandle((folder / "Broken.png").string());
	REQUIRE(SaveFields(folder / "Wall.material", file));
	const Ref<Material> wall =
		AssetManager::Load<Material>(AssetManager::GetHandle((folder / "Wall.material").string()));
	REQUIRE(wall);
	AssetManager::WaitForAll();
	CHECK(wall->BaseColorImage != nullptr);
	CHECK(wall->BaseColorImage == AssetManager::Load<Texture>((folder / "Missing.png").string()));
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "AssetManager: a model with an image that is too large")
{
	const TemporaryFolder folder("assets");
	const uint32_t size = m_Device->GetInfo().MaxTextureSize + 1;
	REQUIRE(Image(size, 1, 4).SavePng(folder / "Wide.png"));
	REQUIRE(FileSystem::WriteText(folder / "Model.gltf", R"({"asset": {"version": "2.0"},
		"materials": [{"name": "Wide", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
		"textures": [{"source": 0}], "images": [{"uri": "Wide.png"}]})"));
	const std::string name = (folder / "Model.gltf").string();
	REQUIRE(AssetManager::Load<Scene>(name));
	const Ref<Material> material = AssetManager::Load<Material>(name + "/materials/Wide");
	CHECK(material->BaseColorImage == AssetManager::Load<Texture>((folder / "Missing.png").string()));
}
