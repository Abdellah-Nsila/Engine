// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/BasicShapes.h"
#include "Engine/Renderer/Color.h"
#include "Engine/Renderer/Material.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Renderer/MeshShapes.h"
#include "Engine/Renderer/Renderer3D.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneRenderer.h"
#include "TestGraphics.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>

using namespace Engine;

namespace
{

	class SceneRendererFixture : public Tests::GraphicsFixture
	{
		protected:
			Image Draw(Scene& scene, uint32_t width = Width, uint32_t height = Height)
			{
				const Ref<Framebuffer> target = CreateTarget(TextureFormat::RGBA8, width, height);
				for (int i = 0; i < 2; i++) // The first image starts to load the files.
				{
					m_Device->BeginFrame();
					CHECK(m_Renderer.Render(scene, target.get()));
					m_Device->EndFrame();
					AssetManager::WaitForAll();
				}
				return ReadImage(*target->GetColor());
			}

			static glm::ivec3 GetColor(const Image& image, uint32_t x, uint32_t y)
			{
				const std::span<const uint8_t> pixel = image.GetPixel(x, y);
				return { pixel[0], pixel[1], pixel[2] };
			}

			static bool IsNear(const glm::ivec3& a, const glm::ivec3& b, int tolerance = 3)
			{
				return glm::all(glm::lessThanEqual(glm::abs(a - b), glm::ivec3(tolerance)));
			}

			SceneRenderer m_Renderer;
	};

}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: a model from Blender looks right")
{
	const Ref<Scene> model = AssetManager::Load<Scene>(std::string(ENGINE_TEST_DIRECTORY) + "/models/Features.glb");
	REQUIRE(model);
	const Image image = Draw(*model, 640, 360);
	CHECK(Tests::MatchesReference(image, "Features"));
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: needs an active camera")
{
	Scene scene;
	const Ref<Framebuffer> target = CreateTarget();
	m_Device->BeginFrame();
	CHECK_FALSE(m_Renderer.Render(scene, target.get()));
	Entity camera = scene.CreateEntity("Camera");
	camera.Add<CameraComponent>({ .IsActive = false });
	CHECK_FALSE(m_Renderer.Render(scene, target.get()));
	camera.Get<CameraComponent>().IsActive = true;
	CHECK(m_Renderer.Render(scene, target.get()));
	m_Device->EndFrame();
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: flat scenes show the exact colors, sorted by layer")
{
	Scene scene;
	scene.Settings.Bloom = 0.0f; // Glow would mix the colors a little.
	Entity camera = scene.CreateEntity("Camera");
	camera.Add<CameraComponent>(
		{ .View = CameraComponent::ViewType::Flat, .Height = 10.0f, .BackgroundColor = Color::Hex(0x204060) });
	camera.GetTransform().Position.x = 100.0f;
	const auto addSquare = [&](float x, uint32_t color, int layer, float z)
	{
		Entity square = scene.CreateEntity();
		square.GetTransform().Position = { x, 0.0f, z };
		square.GetTransform().Scale = glm::vec3(4.0f);
		square.Add<SpriteComponent>({ .Color = Color::Hex(color), .Layer = layer });
		return square;
	};
	addSquare(100.0f, 0xFF8000, 1, 0.0f);
	addSquare(101.0f, 0x00FF00, 0, 5.0f); // A lower layer is covered, no matter how near it is.
	addSquare(99.0f, 0x0000FF, 1, -1.0f); // Within a layer, the near one covers the others.
	const Image image = Draw(scene);
	CHECK(IsNear(GetColor(image, 5, 5), { 0x20, 0x40, 0x60 }));
	CHECK(IsNear(GetColor(image, Width / 2, Height / 2), { 0xFF, 0x80, 0x00 }));
	CHECK(IsNear(GetColor(image, Width / 2 + 50, Height / 2), { 0x00, 0xFF, 0x00 }));
	CHECK(IsNear(GetColor(image, Width / 2 - 50, Height / 2), { 0x00, 0x00, 0xFF }));

	// Things outside of the image are left out, but only those.
	camera.GetTransform().Position.x = 107.9f + float(Width) / float(Height) * 5.0f - 5.0f;
	const Image edge = Draw(scene);
	CHECK(IsNear(GetColor(edge, 0, Height / 2), { 0x00, 0xFF, 0x00 }));
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: sprites, text and meshes cover each other in 3D")
{
	Scene scene;
	scene.Settings.ToneMapping = ToneMapping::None;
	scene.Settings.Bloom = 0.0f;
	scene.CreateEntity("Camera").Add<CameraComponent>();
	const auto place = [&](float x, float z)
	{
		Entity entity = scene.CreateEntity();
		entity.GetTransform().Position = { x, 0.0f, z };
		return entity;
	};
	// Without light the box is black. It covers one of the two sprites.
	place(0.0f, -5.0f).Add<MeshComponent>({ .Mesh = BasicShapes::Box });
	Entity behind = place(0.0f, -7.0f);
	behind.GetTransform().Scale = glm::vec3(4.0f);
	behind.Add<SpriteComponent>({ .Color = Color::Hex(0x00FF00) });
	Entity front = place(0.3f, -4.0f);
	front.GetTransform().Scale = glm::vec3(0.2f);
	front.Add<SpriteComponent>({ .Color = Color::Hex(0xFF0000) });
	const Image image = Draw(scene);
	const uint32_t centerX = Width / 2;
	const uint32_t centerY = Height / 2;
	CHECK(IsNear(GetColor(image, centerX, centerY), { 0, 0, 0 }, 10));
	CHECK(IsNear(GetColor(image, centerX + 30, centerY + 30), { 0, 255, 0 }, 10));
	CHECK(IsNear(GetColor(image, centerX + 13, centerY), { 255, 0, 0 }, 10));
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: materials of an entity replace those of the mesh")
{
	const auto addMaterial = [](std::string_view name, uint32_t color)
	{
		return AssetManager::Add(
			name, CreateRef<Material>(Material{ .BaseColor = Color::Hex(color), .IsUnlit = true }));
	};
	const AssetHandle red = addMaterial("test/Red", 0xFF0000);
	const AssetHandle blue = addMaterial("test/Blue", 0x0000FF);
	Scene scene;
	scene.Settings.ToneMapping = ToneMapping::None;
	scene.Settings.Bloom = 0.0f;
	scene.CreateEntity("Camera").Add<CameraComponent>();
	Entity box = scene.CreateEntity("Box");
	box.GetTransform().Position.z = -2.0f;
	box.Add<MeshComponent>({ .Mesh = BasicShapes::Box, .Materials = { red } });
	CHECK(IsNear(GetColor(Draw(scene), Width / 2, Height / 2), { 255, 0, 0 }));
	box.Get<MeshComponent>().Materials = { blue, red, red };
	CHECK(IsNear(GetColor(Draw(scene), Width / 2, Height / 2), { 0, 0, 255 }));
	box.Get<MeshComponent>().Mesh = AssetManager::GetHandle("test/Missing.glb/meshes/Box");
	box.Get<MeshComponent>().Materials.clear();
	const glm::ivec3 pink = GetColor(Draw(scene), Width / 2, Height / 2);
	CHECK(pink.r > 250);
	CHECK(pink.g < 5);
	CHECK(pink.b > 200);
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: tools can draw things that are not in the scene")
{
	Scene scene;
	scene.Settings.Bloom = 0.0f;
	Entity camera = scene.CreateEntity("Camera");
	camera.Add<CameraComponent>();
	camera.GetTransform().Position.z = 3.0f;
	const glm::ivec3 before = GetColor(Draw(scene), Width / 2, Height / 2);

	const Ref<Mesh> box = CreateRef<Mesh>(CreateBox());
	const Ref<Material> material =
		CreateRef<Material>(Material{ .BaseColor = { 0.0f, 1.0f, 0.0f, 1.0f }, .IsUnlit = true });
	m_Renderer.DrawMore = [&](Renderer3D& renderer)
	{ renderer.DrawMesh(box, glm::mat4(1.0f), { .Material = material }); };
	const glm::ivec3 after = GetColor(Draw(scene), Width / 2, Height / 2);
	CHECK(before.g < 100);
	CHECK(after.g > 200);
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: very wide pictures are visible to their end")
{
	Image strip(256, 4, 4);
	std::ranges::fill(strip.GetPixels(), uint8_t(255));
	const AssetHandle image = AssetManager::Add("test/Strip", m_Device->CreateTexture(strip, true, "Strip"));
	Scene scene;
	scene.Settings.Bloom = 0.0f;
	Entity camera = scene.CreateEntity("Camera");
	camera.Add<CameraComponent>({ .View = CameraComponent::ViewType::Flat, .Height = 2.0f });
	scene.CreateEntity("Strip").Add<SpriteComponent>({ .Image = image }); // From -32 to 32
	camera.GetTransform().Position.x = 31.0f;
	CHECK(IsNear(GetColor(Draw(scene), Width / 2, Height / 2), { 255, 255, 255 }));
}

TEST_CASE_FIXTURE(SceneRendererFixture, "SceneRenderer: additive pictures brighten what is behind them")
{
	Image dot(4, 4, 4);
	std::ranges::fill(dot.GetPixels(), uint8_t(255));
	const AssetHandle image = AssetManager::Add("test/Dot", m_Device->CreateTexture(dot, true, "Dot"));
	Scene scene;
	scene.Settings.Bloom = 0.0f;
	scene.CreateEntity("Camera").Add<CameraComponent>(
		{ .View = CameraComponent::ViewType::Flat, .Height = 2.0f, .BackgroundColor = Color::Hex(0x0000FF) });
	const auto addGlow = [&](uint32_t color, bool isAdditive, int layer)
	{
		Entity glow = scene.CreateEntity("Glow");
		glow.Add<SpriteComponent>(
			{ .Image = image, .Color = Color::Hex(color), .IsAdditive = isAdditive, .Layer = layer });
		return glow;
	};
	addGlow(0xFF0000, true, 0);
	Entity second = addGlow(0x00FF00, true, 1);
	CHECK(IsNear(GetColor(Draw(scene), Width / 2, Height / 2), { 255, 255, 255 }));
	second.Get<SpriteComponent>().IsAdditive = false;
	CHECK(IsNear(GetColor(Draw(scene), Width / 2, Height / 2), { 0, 255, 0 }));
}
