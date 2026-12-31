// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestGraphics.h"

#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/BasicShapes.h"
#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Physics/PhysicsWorld.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Renderer/MeshShapes.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/Scene.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

using namespace Engine;

namespace
{

	constexpr float Step = 1.0f / 120.0f;

	void Run(Scene& scene, float seconds)
	{
		for (int i = 0; i < int(std::round(seconds / Step)); i++)
			scene.FixedUpdate(Step);
	}

	// How high something lies on the ground
	template <typename Collider, typename Body>
	float GetRestingHeight(const Collider& collider, const TransformComponent& start = {})
	{
		Scene scene;
		scene.CreateEntity("Ground").Add<Collider>({ .Center = decltype(Collider::Center)(glm::vec3(0.0f, -1.0f, 0.0f)),
													 .Size = decltype(Collider::Size)(glm::vec3(20.0f, 2.0f, 20.0f)) });
		Entity thing = scene.CreateEntity("Thing");
		thing.GetTransform() = start;
		thing.GetTransform().Position.y += 3.0f;
		thing.Add<Body>({ .LocksRotation = true });
		thing.Add<Collider>(collider);
		Run(scene, 3.0f);
		return thing.GetTransform().Position.y;
	}

}

TEST_CASE("Physics: the shapes of 3D colliders")
{
	using enum ColliderComponent::ShapeType;
	const auto getHeight = GetRestingHeight<ColliderComponent, RigidBodyComponent>;
	const auto near = [](float height) { return doctest::Approx(height).epsilon(0.03); };
	CHECK(getHeight({ .Shape = Box, .Size = { 1.0f, 3.0f, 1.0f } }, {}) == near(1.5f));
	CHECK(getHeight({ .Shape = Sphere, .Radius = 0.7f }, {}) == near(0.7f));
	CHECK(getHeight({ .Shape = Capsule, .Radius = 0.4f, .Height = 1.8f }, {}) == near(0.9f));
	CHECK(getHeight({ .Shape = Capsule, .Radius = 0.4f, .Height = 0.1f }, {}) == near(0.4f)); // A ball
	CHECK(getHeight({ .Shape = Cylinder, .Radius = 0.4f, .Height = 1.2f }, {}) == near(0.6f));

	CHECK(getHeight({ .Shape = Box, .Center = { 0.0f, 0.5f, 0.0f } }, {}) == doctest::Approx(0.0f).epsilon(0.03));
	CHECK(getHeight({ .Shape = Sphere }, { .Scale = glm::vec3(3.0f) }) == near(1.5f));
	CHECK(getHeight({ .Shape = Capsule, .Height = 2.0f }, { .Scale = { 1.0f, 2.0f, 1.0f } }) == near(2.0f));
	// A mirrored thing has its center on the other side.
	CHECK(
		getHeight({ .Shape = Box, .Center = { 0.0f, 0.5f, 0.0f } }, { .Scale = { 1.0f, -1.0f, 1.0f } }) == near(1.0f));
	const glm::quat quarterTurn = glm::angleAxis(glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
	CHECK(getHeight({ .Shape = Capsule, .Radius = 0.4f, .Height = 1.8f }, { .Rotation = quarterTurn }) == near(0.4f));
}

TEST_CASE("Physics: the shapes of 2D colliders")
{
	using enum Collider2DComponent::ShapeType;
	const auto getHeight = GetRestingHeight<Collider2DComponent, RigidBody2DComponent>;
	const auto near = [](float height) { return doctest::Approx(height).epsilon(0.03); };
	CHECK(getHeight({ .Shape = Box, .Size = { 1.0f, 3.0f } }, {}) == near(1.5f));
	CHECK(getHeight({ .Shape = Circle, .Radius = 0.7f }, {}) == near(0.7f));
	CHECK(getHeight({ .Shape = Capsule, .Size = { 0.8f, 1.8f } }, {}) == near(0.9f));
	CHECK(getHeight({ .Shape = Capsule, .Size = { 0.8f, 0.1f } }, {}) == near(0.4f));
	CHECK(getHeight({ .Shape = Circle }, { .Scale = glm::vec3(3.0f) }) == near(1.5f));
	CHECK(getHeight({ .Shape = Box, .Center = { 3.0f, 0.5f } }, { .Scale = { -1.0f, 1.0f, 1.0f } }) < 0.02f);
	const glm::quat quarterTurn = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	CHECK(getHeight({ .Shape = Capsule, .Size = { 0.8f, 1.8f } }, { .Rotation = quarterTurn }) == near(0.4f));
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "Physics: meshes as colliders")
{
	Scene scene;
	// A bowl made of triangles
	MeshData bowl;
	constexpr int size = 20;
	for (int z = 0; z <= size; z++)
	{
		for (int x = 0; x <= size; x++)
		{
			const glm::vec2 place = glm::vec2(x, z) / float(size) * 2.0f - 1.0f;
			bowl.Vertices.push_back({ .Position = { place.x, glm::dot(place, place) * 0.5f, place.y } });
			if (x == size || z == size)
				continue;
			const auto corner = uint32_t(z * (size + 1) + x);
			bowl.Indices.insert(
				bowl.Indices.end(),
				{ corner, corner + size + 1, corner + 1, corner + 1, corner + size + 1, corner + size + 2 });
		}
	}
	Entity ground = scene.CreateEntity("Bowl");
	ground.GetTransform().Scale = glm::vec3(5.0f);
	ground.Add<MeshComponent>({ .Mesh = AssetManager::Add<Mesh>("test/Bowl", CreateRef<Mesh>(bowl)) });
	ground.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Mesh });

	Entity ball = scene.CreateEntity("Ball");
	ball.GetTransform().Position = { 2.0f, 3.0f, 1.0f };
	ball.Add<RigidBodyComponent>({ .LinearDamping = 0.5f });
	ball.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Sphere, .Radius = 0.5f });
	Entity box = scene.CreateEntity("Box");
	box.GetTransform() = { .Position = { -3.0f, 4.0f, 0.0f }, .Scale = glm::vec3(0.5f) };
	box.Add<RigidBodyComponent>({ .LinearDamping = 0.5f, .AngularDamping = 0.5f });
	box.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Hull, .Mesh = BasicShapes::Box });

	// The ball rolls down, and always stays on the inner side.
	for (int i = 0; i < 120 * 10; i++)
	{
		scene.FixedUpdate(Step);
		const glm::vec3 place = ball.GetTransform().Position / 5.0f;
		REQUIRE(place.y > (place.x * place.x + place.z * place.z) * 0.5f);
	}
	const glm::vec3 rest = ball.GetTransform().Position;
	const glm::vec3 other = box.GetTransform().Position;
	CHECK(rest.y < 0.8f);
	CHECK(other.y < 1.0f);
	CHECK(glm::distance(rest, other) > 0.6f);

	const auto hit = scene.GetPhysics().CastRay({ { 2.5f, 10.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } }, 100.0f);
	REQUIRE(hit);
	CHECK(hit->Other == ground);
	CHECK(hit->Position.y == doctest::Approx(0.25f * 0.5f * 5.0f).epsilon(0.02));
	CHECK(hit->Normal.x < -0.3f);

	// A collider without a mesh, and one with a mesh that has no volume
	Entity broken = scene.CreateEntity("Broken");
	broken.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Hull });
	MeshData line;
	line.Vertices.resize(3);
	line.Indices = { 0, 1, 2 };
	broken.GetTransform().Position.x = 50.0f;
	Entity flat = scene.CreateEntity("Flat");
	flat.GetTransform().Position.x = 60.0f;
	flat.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Hull,
								  .Mesh = AssetManager::Add<Mesh>("test/Line", CreateRef<Mesh>(line)) });
	Run(scene, 0.1f);
	CHECK(scene.GetPhysics().CastRay({ { 50.0f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } }, 10.0f));
	CHECK(scene.GetPhysics().CastRay({ { 60.0f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } }, 10.0f));
}

TEST_CASE("Physics: two groups can have their own surface")
{
	Scene scene;
	scene.CreateEntity("Ground").Add<ColliderComponent>(
		{ .Center = { 0.0f, -1.0f, 0.0f }, .Size = { 20.0f, 2.0f, 20.0f }, .Bounciness = 1.0f, .Group = 1 });
	Entity ball = scene.CreateEntity("Ball");
	ball.GetTransform().Position.y = 2.5f;
	ball.Add<RigidBodyComponent>({});
	ball.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Sphere, .Group = 2 });
	scene.GetPhysics().SetSurface(2, 1, 0.5f, 0.0f);
	Run(scene, 0.7f);
	float highest = 0.0f;
	for (int i = 0; i < 120; i++)
	{
		scene.FixedUpdate(Step);
		highest = std::max(highest, ball.GetTransform().Position.y);
	}
	CHECK(highest < 0.6f);
}

TEST_CASE("Physics: the center of mass and the speed of a point")
{
	Scene scene;
	scene.Settings.Gravity = glm::vec3(0.0f);
	Entity car = scene.CreateEntity("Car");
	car.Add<RigidBodyComponent>({ .IsCentered = true, .AngularVelocity = { 0.0f, 1.0f, 0.0f } });
	car.Add<ColliderComponent>({ .Center = { 0.0f, 0.5f, 1.0f }, .Size = { 1.0f, 1.0f, 3.0f } });
	Run(scene, 0.5f);
	// It turns around itself. The point in front moves to the right.
	CHECK(glm::length(car.GetTransform().Position) < 1.0e-4f);
	const glm::vec3 front = car.GetTransform().Rotation * glm::vec3(0.0f, 0.0f, 2.0f);
	const glm::vec3 velocity = scene.GetPhysics().GetVelocityAt(car, front);
	CHECK(glm::length(velocity) == doctest::Approx(2.0f).epsilon(0.03));
	CHECK(glm::dot(velocity, front) == doctest::Approx(0.0f));

	// Otherwise the middle of the collider stays where it is.
	car.GetTransform() = {};
	car.Get<RigidBodyComponent>() = { .AngularVelocity = { 0.0f, 1.0f, 0.0f } };
	Run(scene, 0.5f);
	CHECK(
		glm::distance(glm::vec3(car.GetWorldTransform() * glm::vec4(0.0f, 0.5f, 1.0f, 1.0f)), { 0.0f, 0.5f, 1.0f }) <
		1.0e-3f);
}

TEST_CASE("Physics: searches with boxes in 2D")
{
	Scene scene;
	Entity ground = scene.CreateEntity("Ground");
	ground.Add<Collider2DComponent>({ .Center = { 0.0f, -0.5f }, .Size = { 20.0f, 1.0f } });
	Entity player = scene.CreateEntity("Player");
	player.GetTransform().Position.y = 2.0f;
	player.Add<RigidBody2DComponent>({ .GravityFactor = 0.0f });
	player.Add<Collider2DComponent>({});
	Entity enemy = scene.CreateEntity("Enemy");
	enemy.GetTransform().Position = { 1.5f, 2.0f, 0.0f };
	enemy.Add<RigidBody2DComponent>({ .GravityFactor = 0.0f });
	enemy.Add<Collider2DComponent>({ .Size = { 0.5f, 0.5f } });
	enemy.GetTransform().Position.z = 3.0f; // Only decides what is drawn in front.
	Entity helmet = scene.CreateEntity("Helmet", enemy);
	helmet.GetTransform().Position.y = 0.5f;
	helmet.Add<Collider2DComponent>({ .Size = { 0.5f, 0.5f } });
	scene.FixedUpdate(Step);
	PhysicsWorld2D& physics = scene.GetPhysics2D();

	const auto below = physics.CastBox({ 0.0f, 2.0f }, { 0.9f, 0.9f }, { 0.0f, -1.0f }, 5.0f, { .Ignored = player });
	REQUIRE(below);
	CHECK(below->Other == ground);
	CHECK(below->Distance == doctest::Approx(1.55f).epsilon(0.01));
	CHECK(glm::distance(below->Normal, glm::vec3(0.0f, 1.0f, 0.0f)) < 0.01f);
	CHECK_FALSE(physics.CastBox({ 0.0f, 2.0f }, { 0.9f, 0.9f }, { 0.0f, -1.0f }, 1.0f, { .Ignored = player }));
	const auto inside = physics.CastBox({ 0.0f, 2.0f }, { 0.9f, 0.9f }, { 0.0f, -1.0f }, 1.0f);
	REQUIRE(inside);
	CHECK(inside->Distance == 0.0f);

	using Entities = std::vector<Entity>;
	CHECK(physics.FindInBox({ 1.0f, 2.0f }, { 1.0f, 2.0f }, { .Ignored = player }) == Entities{ enemy });
	CHECK(physics.FindInBox({ 1.0f, 2.0f }, { 2.0f, 6.0f }).size() == 3);
	CHECK(physics.FindInBox({ 10.0f, 10.0f }, { 1.0f, 1.0f }).empty());
}

TEST_CASE_FIXTURE(Tests::GraphicsFixture, "Physics: the edges of a hull")
{
	const std::vector<glm::vec3> box = GetHullEdges(*AssetManager::Load<Mesh>(BasicShapes::Box));
	REQUIRE(box.size() == 24); // 12 edges, although every side has two triangles
	for (size_t i = 0; i < box.size(); i += 2)
	{
		CHECK(glm::distance(glm::abs(box[i]), glm::vec3(0.5f)) < 0.001f);
		CHECK(glm::distance(box[i], box[i + 1]) == doctest::Approx(1.0f));
	}
	CHECK(GetHullEdges(*AssetManager::Load<Mesh>(BasicShapes::Cone)).size() > 24);
	MeshData line;
	line.Vertices.resize(3); // All in one place
	line.Indices = { 0, 1, 2 };
	CHECK(GetHullEdges(Mesh(line, "Line")).empty());
}
