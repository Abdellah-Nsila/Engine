// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Physics/PhysicsWorld.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/Scene.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace Engine;

// The rules that are the same in 3D and in 2D. Every test runs for both.

namespace
{

	constexpr float Step = 1.0f / 120.0f;

	struct In3D
	{
			using Body = RigidBodyComponent;
			using Collider = ColliderComponent;

			static Body GetBody(const glm::vec3& velocity = glm::vec3(0.0f)) { return { .Velocity = velocity }; }
			static Collider GetBox(const glm::vec3& size = glm::vec3(1.0f)) { return { .Size = size }; }
			static Collider GetBall() { return { .Shape = Collider::ShapeType::Sphere }; }
			static auto& GetWorld(Scene& scene) { return scene.GetPhysics(); }
			static std::optional<CastHit> Cast(
				Scene& scene, const glm::vec3& from, const glm::vec3& direction, float distance,
				const QueryOptions& options = {})
			{
				return scene.GetPhysics().CastRay({ from, direction }, distance, options);
			}
			static glm::vec3 GetVelocity(Entity entity) { return entity.Get<Body>().Velocity; }
			static float GetSpin(Entity entity) { return entity.Get<Body>().AngularVelocity.z; }
	};

	struct In2D
	{
			using Body = RigidBody2DComponent;
			using Collider = Collider2DComponent;

			static Body GetBody(const glm::vec3& velocity = glm::vec3(0.0f)) { return { .Velocity = velocity }; }
			static Collider GetBox(const glm::vec3& size = glm::vec3(1.0f)) { return { .Size = size }; }
			static Collider GetBall() { return { .Shape = Collider::ShapeType::Circle }; }
			static auto& GetWorld(Scene& scene) { return scene.GetPhysics2D(); }
			static std::optional<CastHit> Cast(
				Scene& scene, const glm::vec3& from, const glm::vec3& direction, float distance,
				const QueryOptions& options = {})
			{
				return scene.GetPhysics2D().CastRay(from, direction, distance, options);
			}
			static glm::vec3 GetVelocity(Entity entity) { return glm::vec3(entity.Get<Body>().Velocity, 0.0f); }
			static float GetSpin(Entity entity) { return entity.Get<Body>().AngularVelocity; }
	};

	void Run(Scene& scene, float seconds)
	{
		for (int i = 0; i < int(std::round(seconds / Step)); i++)
			scene.FixedUpdate(Step);
	}

	template <typename World>
	Entity CreateGround(Scene& scene)
	{
		Entity ground = scene.CreateEntity("Ground");
		ground.GetTransform().Position.y = -0.5f;
		ground.Add(World::GetBox({ 50.0f, 1.0f, 50.0f }));
		return ground;
	}

	template <typename World>
	Entity CreateThing(
		Scene& scene, const std::string& name, const glm::vec3& position, typename World::Collider collider,
		typename World::Body body = World::GetBody())
	{
		Entity thing = scene.CreateEntity(name);
		thing.GetTransform().Position = position;
		thing.Add(body);
		thing.Add(collider);
		return thing;
	}

	// Writes down every contact of its entity.
	struct ContactLog
	{
			std::vector<std::string>* Log = nullptr;
			std::vector<Contact>* Contacts = nullptr;

			void OnContactBegin(Entity entity, const Contact& contact) { Write(entity, contact, "+"); }
			void OnContactEnd(Entity entity, const Contact& contact) { Write(entity, contact, "-"); }

		private:
			void Write(Entity entity, const Contact& contact, const std::string& kind) const
			{
				const std::string other = contact.Other ? contact.Other.GetName() : "nothing";
				Log->push_back(entity.GetName() + " " + kind + other);
				if (Contacts)
					Contacts->push_back(contact);
			}
	};

	using Names = std::vector<std::string>;

	bool IsNear(const glm::vec3& a, const glm::vec3& b, float distance = 0.02f)
	{
		return glm::distance(a, b) < distance;
	}

}

TEST_CASE_TEMPLATE("Physics: things fall and come to rest", World, In3D, In2D)
{
	Scene scene;
	Entity ground = CreateGround<World>(scene);
	Entity box = CreateThing<World>(scene, "Box", { 1.0f, 3.0f, 0.0f }, World::GetBox());

	Run(scene, 0.5f);
	// v = g * t, and s = g * t² / 2
	CHECK(World::GetVelocity(box).y == doctest::Approx(-9.81f * 0.5f).epsilon(0.001));
	CHECK(box.GetTransform().Position.y == doctest::Approx(3.0f - 9.81f * 0.125f).epsilon(0.02));

	Run(scene, 3.0f);
	CHECK(IsNear(box.GetTransform().Position, { 1.0f, 0.5f, 0.0f }));
	CHECK(World::GetVelocity(box) == glm::vec3(0.0f));
	CHECK(ground.GetTransform().Position == glm::vec3(0.0f, -0.5f, 0.0f));

	// Half as much gravity in the other direction. It also wakes everything up.
	scene.Settings.Gravity = { 0.0f, 4.905f, 0.0f };
	Run(scene, 1.0f);
	CHECK(World::GetVelocity(box).y == doctest::Approx(4.905f).epsilon(0.01));
}

TEST_CASE_TEMPLATE("Physics: a stack of boxes stays where it is", World, In3D, In2D)
{
	Scene scene;
	CreateGround<World>(scene);
	std::array<Entity, 10> boxes;
	for (size_t i = 0; i < boxes.size(); i++)
		boxes[i] = CreateThing<World>(scene, "Box", { 0.0f, 0.5f + float(i), 0.0f }, World::GetBox());
	Run(scene, 10.0f);
	for (size_t i = 0; i < boxes.size(); i++)
	{
		CAPTURE(i);
		CHECK(IsNear(boxes[i].GetTransform().Position, { 0.0f, 0.5f + float(i), 0.0f }, 0.1f));
		CHECK(World::GetVelocity(boxes[i]) == glm::vec3(0.0f)); // Asleep
	}
}

TEST_CASE_TEMPLATE("Physics: the game moves and pushes things", World, In3D, In2D)
{
	Scene scene;
	scene.Settings.Gravity = glm::vec3(0.0f);
	Entity ball = CreateThing<World>(scene, "Ball", {}, World::GetBall(), World::GetBody({ 3.0f, 0.0f, 0.0f }));
	Run(scene, 1.0f);
	CHECK(IsNear(ball.GetTransform().Position, { 3.0f, 0.0f, 0.0f }));

	ball.GetTransform().Position = { -5.0f, 2.0f, 0.0f };
	ball.template Get<typename World::Body>().Velocity = glm::vec3(0.0f, 1.0f, 0.0f);
	Run(scene, 1.0f);
	CHECK(IsNear(ball.GetTransform().Position, { -5.0f, 3.0f, 0.0f }));

	SUBCASE("a push through the middle does not turn it")
	{
		ball.template Get<typename World::Body>().Mass = 2.0f;
		World::GetWorld(scene).AddImpulse(ball, glm::vec3(4.0f, 0.0f, 0.0f), ball.GetTransform().Position);
		CHECK(IsNear(World::GetVelocity(ball), { 2.0f, 1.0f, 0.0f }));
		CHECK(World::GetSpin(ball) == doctest::Approx(0.0f));
		Run(scene, 0.5f);
		CHECK(IsNear(ball.GetTransform().Position, { -4.0f, 3.5f, 0.0f }));
	}
	SUBCASE("a push at the top turns it clockwise")
	{
		const glm::vec3 top = ball.GetTransform().Position + glm::vec3(0.0f, 0.5f, 0.0f);
		World::GetWorld(scene).AddImpulse(ball, glm::vec3(1.0f, 0.0f, 0.0f), top);
		CHECK(World::GetSpin(ball) < -1.0f);
		const float spin = World::GetSpin(ball);
		Run(scene, 0.1f);
		CHECK(World::GetSpin(ball) == doctest::Approx(spin).epsilon(0.02));
		CHECK(std::abs(glm::angle(ball.GetTransform().Rotation)) == doctest::Approx(-spin * 0.1f).epsilon(0.02));
	}
	SUBCASE("a locked thing never turns")
	{
		ball.template Get<typename World::Body>().LocksRotation = true;
		World::GetWorld(scene).AddImpulse(
			ball, glm::vec3(1.0f, 0.0f, 0.0f), ball.GetTransform().Position + glm::vec3(0.0f, 0.5f, 0.0f));
		Run(scene, 0.5f);
		CHECK(World::GetSpin(ball) == 0.0f);
		CHECK(ball.GetTransform().Rotation == glm::identity<glm::quat>());
	}
	SUBCASE("a new thing can be pushed at once")
	{
		Entity bullet = CreateThing<World>(scene, "Bullet", { 0.0f, 9.0f, 0.0f }, World::GetBall());
		World::GetWorld(scene).AddImpulse(bullet, glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(0.0f, 9.0f, 0.0f));
		Run(scene, 1.0f);
		CHECK(IsNear(bullet.GetTransform().Position, { 5.0f, 9.0f, 0.0f }));
	}
}

TEST_CASE_TEMPLATE("Physics: bouncing and sliding", World, In3D, In2D)
{
	Scene scene;
	CreateGround<World>(scene);
	auto collider = World::GetBall();
	collider.Bounciness = 0.8f;
	Entity ball = CreateThing<World>(scene, "Ball", { 0.0f, 2.5f, 0.0f }, collider);
	float highest = 0.0f;
	for (int i = 0; i < 180; i++)
	{
		scene.FixedUpdate(Step);
		if (World::GetVelocity(ball).y > 0.0f)
			highest = std::max(highest, ball.GetTransform().Position.y);
	}
	// The speed becomes 0.8 times as large, so the height becomes 0.64 times as large.
	CHECK(highest == doctest::Approx(0.5f + 2.0f * 0.64f).epsilon(0.05));

	auto ice = World::GetBox();
	ice.Friction = 0.0f;
	Entity onIce = CreateThing<World>(scene, "Ice", { 0.0f, 0.5f, 10.0f }, ice, World::GetBody({ 2.0f, 0.0f, 0.0f }));
	ball.Destroy();
	Run(scene, 1.0f);
	CHECK(World::GetVelocity(onIce).x == doctest::Approx(2.0f).epsilon(0.01));
	onIce.template Get<typename World::Collider>().Friction = 1.0f;
	Run(scene, 1.0f);
	CHECK(World::GetVelocity(onIce).x == doctest::Approx(0.0f));
}

TEST_CASE_TEMPLATE("Physics: contacts begin and end once", World, In3D, In2D)
{
	Scene scene;
	Names log;
	std::vector<Contact> contacts;
	Entity ground = CreateGround<World>(scene);
	ground.Add<ContactLog>({ &log });
	Entity box = CreateThing<World>(scene, "Box", { 0.0f, 1.5f, 0.0f }, World::GetBox());
	box.Add<ContactLog>({ &log, &contacts });
	// A second shape on the same body
	Entity foot = scene.CreateEntity("Foot", box);
	foot.GetTransform().Position.x = 1.5f;
	foot.Add(World::GetBox());

	Run(scene, 5.0f); // It also falls asleep, which is no reason to end the contact.
	CHECK(log == Names{ "Box +Ground", "Ground +Box" });
	REQUIRE(contacts.size() == 1);
	CHECK(contacts[0].Speed == doctest::Approx(std::sqrt(2.0f * 9.81f)).epsilon(0.05));
	CHECK(IsNear(contacts[0].Normal, { 0.0f, 1.0f, 0.0f }));
	CHECK(contacts[0].Position.y == doctest::Approx(0.0f).epsilon(0.06));
	CHECK_FALSE(contacts[0].IsTrigger);

	SUBCASE("it goes away")
	{
		box.GetTransform().Position.y = 5.0f;
		Run(scene, 0.1f);
		CHECK(log == Names{ "Box +Ground", "Ground +Box", "Box -Ground", "Ground -Box" });
	}
	SUBCASE("it gets another shape, but still touches")
	{
		box.template Get<typename World::Collider>().Size = glm::vec3(1.2f, 1.0f, 1.2f);
		Run(scene, 1.0f);
		CHECK(log.size() == 2);
	}
	SUBCASE("the other one disappears")
	{
		ground.Destroy();
		Run(scene, 0.5f);
		CHECK(log == Names{ "Box +Ground", "Ground +Box", "Box -nothing" });
		CHECK(box.GetTransform().Position.y < 0.0f); // It woke up and falls.
	}
	SUBCASE("the other one moves away")
	{
		ground.GetTransform().Position.y = -10.0f;
		Run(scene, 0.5f);
		CHECK(log == Names{ "Box +Ground", "Ground +Box", "Box -Ground", "Ground -Box" });
		CHECK(box.GetTransform().Position.y < 0.0f);
	}
}

TEST_CASE_TEMPLATE("Physics: triggers notice things and do not stop them", World, In3D, In2D)
{
	Scene scene;
	Names log;
	std::vector<Contact> contacts;
	Entity goal = scene.CreateEntity("Goal");
	auto area = World::GetBox();
	area.IsTrigger = true;
	goal.Add(area);
	goal.Add<ContactLog>({ &log, &contacts });
	Entity ball = CreateThing<World>(scene, "Ball", { 0.0f, 3.0f, 0.0f }, World::GetBall());
	ball.Add<ContactLog>({ &log });
	Run(scene, 2.0f);
	CHECK(ball.GetTransform().Position.y < -10.0f);
	CHECK(log == Names{ "Ball +Goal", "Goal +Ball", "Ball -Goal", "Goal -Ball" });
	CHECK(contacts.at(0).IsTrigger);

	SUBCASE("a trigger on a moving thing does not notice that thing")
	{
		log.clear();
		Entity player = CreateThing<World>(scene, "Player", { 20.0f, 0.0f, 0.0f }, World::GetBox());
		player.template Get<typename World::Body>().GravityFactor = 0.0f;
		player.template Get<typename World::Body>().Velocity = glm::vec3(1.0f, 0.0f, 0.0f);
		Entity sword = scene.CreateEntity("Sword", player);
		sword.GetTransform().Position.x = 1.0f;
		sword.Add(area);
		sword.Add<ContactLog>({ &log });
		Entity enemy = CreateThing<World>(scene, "Enemy", { 23.0f, 0.0f, 0.0f }, World::GetBox());
		enemy.template Get<typename World::Body>().GravityFactor = 0.0f;
		Run(scene, 0.8f);
		CHECK(log.empty());
		Run(scene, 0.5f);
		CHECK(log == Names{ "Sword +Enemy" });
		sword.template Remove<typename World::Collider>();
		Run(scene, 0.1f);
		CHECK(log == Names{ "Sword +Enemy", "Sword -Enemy" });
	}
	SUBCASE("something can sleep in a trigger")
	{
		log.clear();
		Entity ground = CreateGround<World>(scene);
		ground.GetTransform().Position.y = -1.0f;
		CreateThing<World>(scene, "Box", { 0.0f, 0.0f, 0.0f }, World::GetBox());
		Run(scene, 5.0f);
		CHECK(log == Names{ "Goal +Box" });
	}
	SUBCASE("a trigger leaves something that sleeps, and comes back")
	{
		log.clear();
		Entity ground = CreateGround<World>(scene);
		ground.GetTransform().Position.y = -1.0f;
		CreateThing<World>(scene, "Box", { 0.0f, 0.0f, 0.0f }, World::GetBox());
		Run(scene, 5.0f);
		CHECK(log == Names{ "Goal +Box" });
		goal.GetTransform().Position.x = 10.0f;
		Run(scene, 0.1f);
		CHECK(log == Names{ "Goal +Box", "Goal -Box" });
		goal.GetTransform().Position.x = 0.2f;
		Run(scene, 0.1f);
		CHECK(log == Names{ "Goal +Box", "Goal -Box", "Goal +Box" });
		Run(scene, 5.0f); // It falls asleep again.
		CHECK(log.size() == 3);
	}
	SUBCASE("the level and other triggers do not count")
	{
		log.clear();
		CreateGround<World>(scene);
		Entity other = scene.CreateEntity("Other");
		other.Add(area);
		Run(scene, 0.5f);
		CHECK(log.empty());
	}
}

TEST_CASE_TEMPLATE("Physics: groups can go through each other", World, In3D, In2D)
{
	Scene scene;
	CreateGround<World>(scene).template Get<typename World::Collider>().Group = 1;
	auto collider = World::GetBox();
	collider.Group = 2;
	Entity ghost = CreateThing<World>(scene, "Ghost", { 0.0f, 2.0f, 0.0f }, collider);
	collider.Group = 3;
	Entity solid = CreateThing<World>(scene, "Solid", { 5.0f, 2.0f, 0.0f }, collider);
	World::GetWorld(scene).SetCollision(2, 1, false);
	Run(scene, 2.0f);
	CHECK(ghost.GetTransform().Position.y < -5.0f);
	CHECK(solid.GetTransform().Position.y == doctest::Approx(0.5f).epsilon(0.05));

	World::GetWorld(scene).SetCollision(1, 2, true);
	ghost.GetTransform().Position.y = 2.0f;
	Run(scene, 2.0f);
	CHECK(ghost.GetTransform().Position.y == doctest::Approx(0.5f).epsilon(0.05));
}

TEST_CASE_TEMPLATE("Physics: groups can change while things rest", World, In3D, In2D)
{
	Scene scene;
	Names log;
	CreateGround<World>(scene).template Get<typename World::Collider>().Group = 1;
	auto collider = World::GetBox();
	collider.Group = 2;
	Entity box = CreateThing<World>(scene, "Box", { 0.0f, 0.5f, 0.0f }, collider);
	box.Add<ContactLog>({ &log });
	Run(scene, 5.0f); // It sleeps.
	auto& world = World::GetWorld(scene);
	const auto findsBox = [&]
	{
		const auto hit = World::Cast(scene, { 0.0f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 10.0f);
		return hit && hit->Other == box;
	};

	// Nothing disappears, not even until the next update.
	world.SetCollision(1, 3, false);
	world.SetCollision(1, 2, true); // It was like that before.
	CHECK(findsBox());
	Run(scene, 0.1f);
	CHECK(log == Names{ "Box +Ground" });

	// Now it falls through the ground, although it was asleep.
	world.SetCollision(1, 2, false);
	CHECK(findsBox());
	Run(scene, 1.0f);
	CHECK(box.GetTransform().Position.y < -3.0f);
	CHECK(log == Names{ "Box +Ground", "Box -Ground" });
}

TEST_CASE_TEMPLATE("Physics: groups decide what triggers notice", World, In3D, In2D)
{
	Scene scene;
	scene.Settings.Gravity = glm::vec3(0.0f);
	Names log;
	Entity area = scene.CreateEntity("Area");
	auto collider = World::GetBox();
	collider.IsTrigger = true;
	collider.Group = 1;
	area.Add(collider);
	area.Add<ContactLog>({ &log });
	collider.IsTrigger = false;
	collider.Group = 2;
	CreateThing<World>(scene, "Box", {}, collider);
	Run(scene, 3.0f);
	CHECK(log == Names{ "Area +Box" });
	World::GetWorld(scene).SetCollision(1, 2, false);
	Run(scene, 0.1f);
	CHECK(log == Names{ "Area +Box", "Area -Box" });
	World::GetWorld(scene).SetCollision(1, 2, true);
	Run(scene, 0.1f);
	CHECK(log == Names{ "Area +Box", "Area -Box", "Area +Box" });
}

TEST_CASE_TEMPLATE("Physics: rays find the first thing", World, In3D, In2D)
{
	Scene scene;
	Entity wall = scene.CreateEntity("Wall");
	wall.GetTransform().Position.x = 5.0f;
	auto collider = World::GetBox();
	collider.Group = 4;
	wall.Add(collider);
	Entity area = scene.CreateEntity("Area");
	area.GetTransform().Position.x = 3.0f;
	collider.IsTrigger = true;
	area.Add(collider);
	Entity player = CreateThing<World>(scene, "Player", {}, World::GetBox());
	player.template Get<typename World::Body>().GravityFactor = 0.0f;
	Entity shield = scene.CreateEntity("Shield", player);
	shield.GetTransform().Position.x = 1.0f;
	shield.Add(World::GetBox());
	scene.FixedUpdate(Step);

	const glm::vec3 right(1.0f, 0.0f, 0.0f);
	const auto hit = World::Cast(scene, glm::vec3(-2.0f, 0.0f, 0.0f), right, 10.0f);
	REQUIRE(hit);
	CHECK(hit->Other == player);
	CHECK(hit->Distance == doctest::Approx(1.5f).epsilon(0.01));
	CHECK(IsNear(hit->Position, { -0.5f, 0.0f, 0.0f }));
	CHECK(IsNear(hit->Normal, { -1.0f, 0.0f, 0.0f }));

	// Nothing of the player counts, no matter which part of it asks.
	for (const Entity ignored : { player, shield })
	{
		const auto far = World::Cast(scene, glm::vec3(-2.0f, 0.0f, 0.0f), right, 10.0f, { .Ignored = ignored });
		REQUIRE(far);
		CHECK(far->Other == wall);
		CHECK(far->Distance == doctest::Approx(6.5f).epsilon(0.01));
	}
	const auto group = World::Cast(scene, glm::vec3(-2.0f, 0.0f, 0.0f), right, 10.0f, { .Groups = 1u << 4 });
	REQUIRE(group);
	CHECK(group->Other == wall);
	CHECK_FALSE(World::Cast(scene, glm::vec3(-2.0f, 0.0f, 0.0f), right, 1.0f));
	CHECK_FALSE(World::Cast(scene, glm::vec3(-2.0f, 0.0f, 0.0f), -right, 100.0f));

	// It is gone at once, although the next fixed update has not come yet.
	wall.Destroy();
	CHECK_FALSE(World::Cast(scene, glm::vec3(3.0f, 0.0f, 0.0f), right, 10.0f));
}

TEST_CASE_TEMPLATE("Physics: lifts carry things", World, In3D, In2D)
{
	Scene scene;
	auto body = World::GetBody();
	body.Type = BodyType::Kinematic;
	Entity lift = CreateThing<World>(scene, "Lift", {}, World::GetBox({ 4.0f, 1.0f, 4.0f }), body);
	Entity box = CreateThing<World>(scene, "Box", { 0.0f, 1.0f, 0.0f }, World::GetBox());
	Run(scene, 2.0f);
	CHECK(lift.GetTransform().Position == glm::vec3(0.0f)); // Nothing can push it.

	SUBCASE("the game moves it")
	{
		for (int i = 0; i < 240; i++)
		{
			lift.GetTransform().Position.y += Step;
			scene.FixedUpdate(Step);
		}
		CHECK(lift.GetTransform().Position.y == doctest::Approx(2.0f));
	}
	SUBCASE("it has a velocity")
	{
		lift.template Get<typename World::Body>().Velocity = glm::vec3(0.0f, 1.0f, 0.0f);
		Run(scene, 2.0f);
		CHECK(lift.GetTransform().Position.y == doctest::Approx(2.0f).epsilon(0.001));
	}
	CHECK(box.GetTransform().Position.y == doctest::Approx(3.0f).epsilon(0.02));
	CHECK(World::GetVelocity(box).y == doctest::Approx(1.0f).epsilon(0.05));

	// A jump to another place does not throw things around.
	lift.template Get<typename World::Body>().Velocity = glm::vec3(0.0f, 0.0f, 0.0f);
	lift.GetTransform().Position = { 0.0f, 50.0f, 0.0f };
	Run(scene, 0.1f);
	CHECK(lift.GetTransform().Position == glm::vec3(0.0f, 50.0f, 0.0f));
	CHECK(box.GetTransform().Position.y < 3.2f);
}

TEST_CASE_TEMPLATE("Physics: a lift can move and jump in the same step", World, In3D, In2D)
{
	Scene scene;
	auto body = World::GetBody();
	body.Type = BodyType::Kinematic;
	Entity lift = CreateThing<World>(scene, "Lift", {}, World::GetBox(), body);
	Run(scene, 0.1f);
	lift.GetTransform().Position.x = 0.1f;
	// Physics has to look at the scene now, because the ball is new.
	Entity ball = CreateThing<World>(scene, "Ball", { 0.0f, 9.0f, 0.0f }, World::GetBall());
	World::GetWorld(scene).AddImpulse(ball, glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 9.0f, 0.0f));
	lift.GetTransform().Position.x = 50.0f;
	Run(scene, 1.0f);
	CHECK(lift.GetTransform().Position == glm::vec3(50.0f, 0.0f, 0.0f));
}

TEST_CASE_TEMPLATE("Physics: colliders of children, scales and parents", World, In3D, In2D)
{
	Scene scene;
	CreateGround<World>(scene);
	Entity table = scene.CreateEntity("Table");
	table.GetTransform() = { .Position = { 0.0f, 4.0f, 0.0f }, .Scale = glm::vec3(2.0f) };
	table.Add(World::GetBody());
	for (const float x : { -1.0f, 1.0f })
	{
		Entity leg = scene.CreateEntity("Leg", table);
		leg.GetTransform() = { .Position = { x, -0.5f, 0.0f }, .Scale = { 0.2f, 1.0f, 1.0f } };
		leg.Add(World::GetBox());
	}
	Run(scene, 3.0f);
	// The legs end 1 below the middle of the table, times 2.
	CHECK(IsNear(table.GetTransform().Position, { 0.0f, 2.0f, 0.0f }, 0.03f));
	CHECK(table.GetTransform().Scale == glm::vec3(2.0f));

	// A thing below a turned and scaled parent falls straight down in the world.
	Entity parent = scene.CreateEntity("Parent");
	parent.GetTransform() = { .Position = { 10.0f, 3.0f, 0.0f },
							  .Rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f)),
							  .Scale = glm::vec3(0.5f) };
	Entity child = scene.CreateEntity("Child", parent);
	child.Add(World::GetBody());
	child.Add(World::GetBox());
	Run(scene, 3.0f);
	const glm::mat4 place = child.GetWorldTransform();
	CHECK(IsNear(place[3], { 10.0f, 0.25f, 0.0f }));
	CHECK(child.GetTransform().Scale == glm::vec3(1.0f));
	// It lies still in the world, and its parent takes it along.
	parent.GetTransform().Position.x = 20.0f;
	scene.FixedUpdate(Step);
	CHECK(IsNear(child.GetWorldTransform()[3], { 20.0f, 0.25f, 0.0f }));
}

TEST_CASE_TEMPLATE("Physics: fast things do not go through walls", World, In3D, In2D)
{
	Scene scene;
	scene.Settings.Gravity = glm::vec3(0.0f);
	Entity wall = scene.CreateEntity("Wall");
	wall.GetTransform().Position.x = 10.0f;
	wall.Add(World::GetBox({ 0.1f, 10.0f, 10.0f }));
	auto body = World::GetBody({ 300.0f, 0.0f, 0.0f });
	body.IsFast = true;
	auto ball = World::GetBall();
	ball.Radius = 0.1f;
	Entity bullet = CreateThing<World>(scene, "Bullet", {}, ball, body);
	Run(scene, 0.2f);
	CHECK(bullet.GetTransform().Position.x < 10.0f);
}

TEST_CASE_TEMPLATE("Physics: components can be changed and removed", World, In3D, In2D)
{
	Scene scene;
	CreateGround<World>(scene);
	Entity box = CreateThing<World>(scene, "Box", { 0.0f, 2.0f, 0.0f }, World::GetBox());
	box.template Get<typename World::Body>().GravityFactor = 0.0f;
	Run(scene, 2.0f);
	CHECK(box.GetTransform().Position.y == 2.0f);

	SUBCASE("other values of the body")
	{
		box.template Get<typename World::Body>().GravityFactor = 1.0f; // It was asleep.
		Run(scene, 2.0f);
		CHECK(box.GetTransform().Position.y == doctest::Approx(0.5f).epsilon(0.05));
		box.template Get<typename World::Collider>().Size.y = 2.0f;
		box.GetTransform().Position.y = 3.0f;
		Run(scene, 2.0f);
		CHECK(box.GetTransform().Position.y == doctest::Approx(1.0f).epsilon(0.05));
	}
	SUBCASE("damping slows it down")
	{
		auto& body = box.template Get<typename World::Body>();
		body.LinearDamping = 1.0f;
		body.Velocity = glm::vec3(1.0f, 0.0f, 0.0f);
		Run(scene, 1.0f);
		CHECK(World::GetVelocity(box).x == doctest::Approx(std::exp(-1.0f)).epsilon(0.02));
	}
	SUBCASE("without a body it is a part of the level")
	{
		box.template Remove<typename World::Body>();
		Entity ball = CreateThing<World>(scene, "Ball", { 0.0f, 5.0f, 0.0f }, World::GetBall());
		Run(scene, 0.8f);
		CHECK(box.GetTransform().Position.y == 2.0f);
		CHECK(ball.GetTransform().Position.y == doctest::Approx(3.0f).epsilon(0.02));
		box.Destroy();
		Run(scene, 2.0f);
		CHECK(ball.GetTransform().Position.y == doctest::Approx(0.5f).epsilon(0.05));
	}
	SUBCASE("without a collider it only falls")
	{
		box.template Remove<typename World::Collider>();
		box.template Get<typename World::Body>().GravityFactor = 1.0f;
		Run(scene, 1.0f);
		CHECK(World::GetVelocity(box).y == doctest::Approx(-9.81f).epsilon(0.01));
		CHECK(box.GetTransform().Position.y < -2.0f);
	}
	SUBCASE("impossible values do not stop the game")
	{
		box.template Get<typename World::Body>().Velocity.y = std::numeric_limits<float>::quiet_NaN();
		Run(scene, 0.5f);
		box.template Get<typename World::Body>().Velocity.y = 1.0f;
		box.GetTransform().Position.y = 2.0f;
		Run(scene, 1.0f);
		CHECK(box.GetTransform().Position.y == doctest::Approx(3.0f).epsilon(0.01));
		box.GetTransform().Scale = glm::vec3(0.0f);
		Run(scene, 0.1f);
	}
}

TEST_CASE_TEMPLATE("Physics: things move smoothly between two fixed updates", World, In3D, In2D)
{
	Scene scene;
	scene.Settings.Gravity = glm::vec3(0.0f);
	Entity ball = CreateThing<World>(scene, "Ball", {}, World::GetBall(), World::GetBody({ 1.2f, 0.0f, 0.0f }));
	Entity hat = scene.CreateEntity("Hat", ball);
	hat.GetTransform().Position.y = 1.0f;
	const auto getDrawn = [&](Entity entity)
	{
		scene.UpdateWorldTransforms();
		const glm::vec3 position = entity.Get<WorldTransformComponent>().Matrix[3];
		CHECK(IsNear(position, entity.GetSmoothTransform()[3], 1.0e-6f));
		return position;
	};

	scene.FixedUpdate(Step);
	CHECK(getDrawn(ball).x == doctest::Approx(0.01f)); // Nothing is drawn between two steps yet.
	scene.Update(Step * 0.25f);
	scene.FixedUpdate(Step);
	scene.Update(Step * 1.5f);
	scene.FixedUpdate(Step);
	scene.Update(Step * 0.5f);
	CHECK(ball.GetTransform().Position.x == doctest::Approx(0.03f));
	const float drawn = getDrawn(ball).x;
	CHECK(drawn > 0.02f);
	CHECK(drawn < 0.03f);
	CHECK(getDrawn(hat).x == doctest::Approx(drawn));
	CHECK(getDrawn(hat).y == doctest::Approx(1.0f));

	// The same time always gives the same distance, no matter how the frames fall.
	float last = drawn;
	for (int i = 0; i < 20; i++)
	{
		if (i % 2 == 0)
			scene.FixedUpdate(Step);
		scene.Update(Step * 0.5f);
		const float next = getDrawn(ball).x;
		CHECK(next - last == doctest::Approx(0.005f).epsilon(0.01));
		last = next;
	}

	// A jump is not smooth.
	ball.GetTransform().Position = { 100.0f, 0.0f, 0.0f };
	CHECK(getDrawn(ball).x == 100.0f);
	scene.FixedUpdate(Step);
	scene.Update(Step * 0.5f);
	CHECK(getDrawn(ball).x >= 100.0f);
}

TEST_CASE_TEMPLATE("Physics: the same start gives exactly the same end", World, In3D, In2D)
{
	std::array<std::vector<glm::vec3>, 2> places;
	std::array<Names, 2> logs;
	Scene original;
	CreateGround<World>(original);
	for (int i = 0; i < 100; i++)
	{
		const glm::vec3 position(float(i % 5) * 0.7f, 1.0f + float(i / 5) * 1.1f, float(i % 3) * 0.4f);
		CreateThing<World>(original, "Box " + std::to_string(i), position, World::GetBox());
	}
	for (size_t run = 0; run < 2; run++)
	{
		const Scope<Scene> scene = original.Copy();
		scene->template Each<typename World::Body>([&](Entity entity, typename World::Body&)
												   { entity.Add<ContactLog>({ &logs[run] }); });
		Run(*scene, 2.0f);
		scene->template Each<typename World::Body, TransformComponent>(
			[&](typename World::Body&, const TransformComponent& transform)
			{ places[run].push_back(transform.Position); });
	}
	CHECK(places[0] == places[1]);
	CHECK(logs[0].size() > 100);
	CHECK(logs[0] == logs[1]);
	// The original did not move.
	CHECK(original.FindEntity("Box 99").GetTransform().Position.y == doctest::Approx(1.0f + 19.0f * 1.1f));
}
