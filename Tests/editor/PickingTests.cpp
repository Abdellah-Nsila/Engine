// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Picking.h"

#include "TestGraphics.h"

#include <Engine.h>
#include <doctest/doctest.h>
#include <glm/glm.hpp>

using namespace Editor;
using namespace Engine;

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "Picking: finds the first mesh on a line")
{
	Scene scene("Test");
	Entity near = scene.CreateEntity("Near");
	near.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere });
	Entity far = scene.CreateEntity("Far");
	far.Add<MeshComponent>({ .Mesh = BasicShapes::Box });
	far.GetTransform().Position = { 0.0f, 0.0f, -5.0f };
	far.GetTransform().Scale = glm::vec3(4.0f);
	scene.UpdateWorldTransforms();

	const Hit front = FindHit(scene, { { 0.0f, 0.0f, 10.0f }, { 0.0f, 0.0f, -1.0f } });
	CHECK(front.Entity == near);
	CHECK(front.Position.z == doctest::Approx(0.5f).epsilon(0.02));
	CHECK(front.Distance == doctest::Approx(9.5f).epsilon(0.02));
	// Inside of the box around the sphere, but next to its triangles
	const Hit corner = FindHit(scene, { { 0.45f, 0.45f, 10.0f }, { 0.0f, 0.0f, -1.0f } });
	CHECK(corner.Entity == far);
	CHECK(corner.Position.z == doctest::Approx(-3.0f));
	CHECK_FALSE(FindHit(scene, { { 9.0f, 0.0f, 10.0f }, { 0.0f, 0.0f, -1.0f } }).Entity);
	CHECK_FALSE(FindHit(scene, { { 0.0f, 0.0f, 10.0f }, { 0.0f, 0.0f, 1.0f } }).Entity); // Behind
}

TEST_CASE("Picking: finds the topmost sprite")
{
	Scene scene("Test");
	Entity below = scene.CreateEntity("Below");
	below.Add<SpriteComponent>({ .Layer = 0 });
	below.GetTransform().Scale = glm::vec3(4.0f);
	Entity above = scene.CreateEntity("Above");
	above.Add<SpriteComponent>({ .Layer = 3 });
	above.GetTransform().Rotation = glm::angleAxis(glm::radians(45.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	scene.UpdateWorldTransforms();

	CHECK(FindHit(scene, glm::vec2(0.0f)).Entity == above);
	CHECK(FindHit(scene, glm::vec2(0.65f, 0.0f)).Entity == above); // A corner of the turned square
	CHECK(FindHit(scene, glm::vec2(0.45f, 0.45f)).Entity == below);
	CHECK_FALSE(FindHit(scene, glm::vec2(3.0f, 0.0f)).Entity);
}

TEST_CASE("Picking: the first click takes the whole model, the next ones go deeper")
{
	Scene scene("Test");
	const Entity car = scene.CreateEntity("Car");
	const Entity door = scene.CreateEntity("Door", car);
	const Entity handle = scene.CreateEntity("Handle", door);
	CHECK(GetClickedEntity(handle, {}) == car);
	CHECK(GetClickedEntity(handle, car) == door);
	CHECK(GetClickedEntity(handle, door) == handle);
	CHECK(GetClickedEntity(handle, handle) == handle);
	CHECK_FALSE(GetClickedEntity({}, car));
}
