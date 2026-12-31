// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Scene/Components.h"
#include "Engine/Scene/Scene.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <functional>

using namespace Engine;

namespace
{

	struct Health
	{
			int Points = 100;
	};

	struct Enemy
	{
	};

	// Writes down what happens to it.
	struct Reporter
	{
			std::vector<std::string>* Log = nullptr;
			std::function<void(Entity)> WhenUpdated = {};
			std::function<void(Entity)> WhenDestroyed = {};

			void OnStart(Entity entity) const { Log->push_back("start " + entity.GetName()); }
			void OnFixedUpdate(Entity entity, Timestep) const { Log->push_back("fixed " + entity.GetName()); }
			void OnUpdate(Entity entity, Timestep) const
			{
				Log->push_back("update " + entity.GetName());
				if (WhenUpdated)
					WhenUpdated(entity);
			}
			void OnDestroy(Entity entity) const
			{
				Log->push_back("destroy " + entity.GetName());
				if (WhenDestroyed)
					WhenDestroyed(entity);
			}
	};

	struct Follower
	{
			UUID Target = UUID::Null();

			void VisitFields(FieldVisitor& fields) { fields.Visit("Target", Target); }
	};

	std::vector<std::string> GetNames(EntityRange range)
	{
		std::vector<std::string> names;
		for (const Entity entity : range)
			names.push_back(entity.GetName());
		return names;
	}

	using Names = std::vector<std::string>;

	bool IsNear(const glm::vec3& a, const glm::vec3& b)
	{
		return glm::distance(a, b) < 1.0e-4f;
	}

}

TEST_CASE("Scene: entities and components")
{
	Scene scene;
	CHECK(scene.GetEntityCount() == 0);
	CHECK(scene.GetRootEntities().IsEmpty());
	Entity ball = scene.CreateEntity("Ball");
	CHECK(ball);
	CHECK(ball.GetName() == "Ball");
	CHECK(ball.GetId().IsValid());
	CHECK_FALSE(ball.GetParent());
	CHECK(ball.GetTransform() == TransformComponent());

	CHECK_FALSE(ball.Has<Health>());
	CHECK(ball.TryGet<Health>() == nullptr);
	ball.Add<Health>({ .Points = 50 });
	CHECK(ball.Get<Health>().Points == 50);
	ball.Add<Health>().Points++;
	CHECK(ball.TryGet<Health>()->Points == 101);
	ball.Add<Enemy>();
	CHECK(ball.Has<Enemy>());
	ball.Remove<Health>();
	ball.Remove<Health>();
	CHECK_FALSE(ball.Has<Health>());

	const Entity box = scene.CreateEntity(UUID(42), "Box");
	CHECK(scene.FindEntity(UUID(42)) == box);
	CHECK(scene.FindEntity("Ball") == ball);
	CHECK_FALSE(scene.FindEntity("Nobody"));
	CHECK_FALSE(scene.FindEntity(UUID(43)));
	CHECK(scene.CreateEntity(UUID(42), "The same id").GetId() != UUID(42));
	CHECK(scene.GetEntityCount() == 3);

	ball.Destroy();
	CHECK_FALSE(ball);
	CHECK(box);
	CHECK(scene.GetEntityCount() == 2);
	// A new entity may use the memory of the old one, but it is not the same.
	const Entity next = scene.CreateEntity("Next");
	CHECK_FALSE(ball);
	CHECK(next != ball);
	CHECK_FALSE(Entity());
}

TEST_CASE("Scene: Each visits entities with all components")
{
	Scene scene;
	for (int i = 0; i < 10; i++)
	{
		Entity entity = scene.CreateEntity(std::to_string(i));
		if (i % 2 == 0)
			entity.Add<Health>({ .Points = i });
		if (i % 3 == 0)
			entity.Add<Enemy>();
	}
	int sum = 0;
	scene.Each<Health>([&](Health& health) { sum += health.Points; });
	CHECK(sum == 20);
	sum = 0;
	scene.Each<Health, Enemy>(
		[&](Entity entity, const Health& health, Enemy&)
		{
			CHECK(entity.GetName() == std::to_string(health.Points));
			sum += health.Points;
		});
	CHECK(sum == 6);

	// Everything may change during the loop.
	int count = 0;
	scene.Each<Health>(
		[&](Entity entity, Health& health)
		{
			count++;
			scene.CreateEntity("New").Add<Health>();
			if (health.Points > 2)
				entity.Destroy();
			else
				entity.Remove<Health>();
			for (Entity other : scene.GetRootEntities())
			{
				if (other.Has<Enemy>())
					other.Destroy();
			}
			CHECK(entity);
			CHECK(entity.Has<Health>());
		});
	CHECK(count == 5);
	count = 0;
	scene.Each<Health>([&](Entity entity, Health&) { count += entity.GetName() == "New" ? 1 : 100; });
	CHECK(count == 5);
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "1", "2", "5", "7", "New", "New", "New", "New", "New" });
}

TEST_CASE("Scene: children keep their order and move with their parent")
{
	Scene scene;
	Entity car = scene.CreateEntity("Car");
	Entity body = scene.CreateEntity("Body", car);
	Entity left = scene.CreateEntity("Left wheel", body);
	Entity right = scene.CreateEntity("Right wheel", body);
	Entity lamp = scene.CreateEntity("Lamp", car);
	Entity road = scene.CreateEntity("Road");
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "Car", "Road" });
	CHECK(GetNames(car.GetChildren()) == Names{ "Body", "Lamp" });
	CHECK(GetNames(body.GetChildren()) == Names{ "Left wheel", "Right wheel" });
	CHECK(left.GetParent() == body);
	CHECK(left.IsBelow(car));
	CHECK_FALSE(car.IsBelow(left));
	CHECK_FALSE(car.IsBelow(car));

	car.GetTransform().Position = { 10.0f, 0.0f, 0.0f };
	car.GetTransform().Rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	body.GetTransform().Scale = glm::vec3(2.0f);
	left.GetTransform().Position = { 0.0f, 0.0f, -1.0f };
	// A quarter turn to the left puts -Z at -X.
	CHECK(IsNear(left.GetWorldTransform()[3], { 8.0f, 0.0f, 0.0f }));
	scene.UpdateWorldTransforms();
	scene.Each<WorldTransformComponent>(
		[](Entity entity, const WorldTransformComponent& world)
		{
			for (int i = 0; i < 4; i++)
				CHECK(IsNear(world.Matrix[i], entity.GetWorldTransform()[i]));
		});

	// A new parent changes the numbers, but not the place.
	CHECK(left.SetParent(road));
	CHECK(IsNear(left.GetWorldTransform()[3], { 8.0f, 0.0f, 0.0f }));
	CHECK(IsNear(left.GetTransform().Position, { 8.0f, 0.0f, 0.0f }));
	CHECK(IsNear(left.GetTransform().Scale, glm::vec3(2.0f)));
	CHECK(left.SetParent(body));
	CHECK(IsNear(left.GetTransform().Position, { 0.0f, 0.0f, -1.0f }));
	CHECK(GetNames(body.GetChildren()) == Names{ "Right wheel", "Left wheel" });
	CHECK(lamp.SetParent({}));
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "Car", "Road", "Lamp" });
	CHECK_FALSE(car.SetParent(left));
	CHECK_FALSE(car.SetParent(car));
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "Car", "Road", "Lamp" });

	right.SetWorldTransform(glm::translate(glm::mat4(1.0f), { 1.0f, 2.0f, 3.0f }));
	CHECK(IsNear(right.GetWorldTransform()[3], { 1.0f, 2.0f, 3.0f }));
	CHECK(IsNear(right.GetTransform().Scale, glm::vec3(0.5f)));

	// A loop may destroy its own entity. Children disappear with their parent.
	for (Entity entity : scene.GetRootEntities())
	{
		if (entity != road)
			entity.Destroy();
	}
	CHECK(scene.GetEntityCount() == 1);
	CHECK_FALSE(left);
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "Road" });
	CHECK(road.GetChildren().IsEmpty());
}

TEST_CASE("Scene: components with functions")
{
	Names log;
	{
		Scene scene;
		Entity a = scene.CreateEntity("A");
		Entity b = scene.CreateEntity("B");
		a.Add<Reporter>({ .Log = &log });
		b.Add<Reporter>({ .Log = &log });
		CHECK(log.empty());
		scene.FixedUpdate(0.01f);
		scene.Update(0.01f);
		CHECK(log == Names{ "start A", "start B", "fixed A", "fixed B", "update A", "update B" });

		// New ones start with the next update.
		log.clear();
		bool isDone = false;
		a.Get<Reporter>().WhenUpdated = [&](Entity)
		{
			if (std::exchange(isDone, true))
				return;
			scene.CreateEntity("C").Add<Reporter>({ .Log = &log });
			b.Destroy();
			CHECK(b);
		};
		scene.Update(0.01f);
		CHECK_FALSE(b);
		CHECK(log == Names{ "update A", "update B", "destroy B" });
		log.clear();
		scene.Update(0.01f);
		CHECK(log == Names{ "start C", "update A", "update C" });

		// Only what has started gets an end.
		log.clear();
		scene.CreateEntity("D").Add<Reporter>({ .Log = &log });
		a.Remove<Reporter>();
		CHECK(log == Names{ "destroy A" });
		// Replacing a component starts it again.
		scene.FindEntity("C").Add<Reporter>({ .Log = &log });
		CHECK(log == Names{ "destroy A", "destroy C" });
		log.clear();
		scene.FixedUpdate(0.01f);
		// Removing A has changed the order within the type.
		std::ranges::sort(log);
		CHECK(log == Names{ "fixed C", "fixed D", "start C", "start D" });
		scene.CreateEntity("E").Add<Reporter>({ .Log = &log });
		log.clear();
	}
	std::ranges::sort(log);
	CHECK(log == Names{ "destroy C", "destroy D" });
}

TEST_CASE("Scene: OnDestroy may change the scene")
{
	Names log;
	Scene scene;
	Entity parent = scene.CreateEntity("Parent");
	Entity child = scene.CreateEntity("Child", parent);
	Entity other = scene.CreateEntity("Other");
	parent.Add<Reporter>({ .Log = &log,
						   .WhenDestroyed = [&](Entity entity)
						   {
							   scene.CreateEntity("Late child", entity);
							   scene.CreateEntity("Smoke");
							   other.Destroy();
							   entity.Destroy();
						   } });
	child.Add<Reporter>({ .Log = &log, .WhenDestroyed = [&](Entity) { parent.Destroy(); } });
	scene.Update(0.01f);
	log.clear();
	child.Remove<Reporter>();
	CHECK(log == Names{ "destroy Child", "destroy Parent" });
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "Smoke" });
	CHECK(scene.GetEntityCount() == 1);
}

namespace
{

	struct RegisteredLate
	{
			int Updates = 0;
			void OnUpdate(Entity, Timestep) { Updates++; }
	};

	struct AddsManyTypes
	{
			template <size_t... Numbers>
			static void AddAll(Entity entity, std::index_sequence<Numbers...>);
			void OnUpdate(Entity entity, Timestep);
	};

	template <size_t>
	struct Numbered
	{
	};

	template <size_t... Numbers>
	void AddsManyTypes::AddAll(Entity entity, std::index_sequence<Numbers...>)
	{
		(entity.Add<Numbered<Numbers>>(), ...);
	}

	void AddsManyTypes::OnUpdate(Entity entity, Timestep)
	{
		AddAll(entity, std::make_index_sequence<40>());
		entity.Add<RegisteredLate>();
	}

}

TEST_CASE("Scene: an update may register new types of components")
{
	Scene scene;
	Entity entity = scene.CreateEntity();
	entity.Add<AddsManyTypes>();
	const size_t before = ComponentRegistry::GetTypes().size();
	scene.Update(0.01f);
	CHECK(ComponentRegistry::GetTypes().size() == before + 41);
	CHECK(entity.Has<Numbered<39>>());
	scene.Update(0.01f);
	CHECK(entity.Get<RegisteredLate>().Updates > 0);
}

TEST_CASE("ComponentRegistry: names")
{
	CHECK(ComponentRegistry::Find("Transform") == &ComponentRegistry::GetType<TransformComponent>());
	CHECK(ComponentRegistry::Find("Nothing") == nullptr);
	CHECK(ComponentRegistry::GetType<Health>().Name == "Health");
	ComponentRegistry::Register<Health>("Life");
	CHECK(ComponentRegistry::GetType<Health>().Name == "Life");
	CHECK(ComponentRegistry::Find("Health") == nullptr);
	ComponentRegistry::Register<Health>("Health");
	CHECK(ComponentRegistry::GetType<Health>().VisitFields == nullptr);
	CHECK(ComponentRegistry::GetType<Follower>().VisitFields != nullptr);
	CHECK(ComponentRegistry::GetType<Health>().Update == nullptr);
	CHECK(ComponentRegistry::GetType<Reporter>().Update != nullptr);
}

TEST_CASE("Scene: copies are independent")
{
	Names log;
	Scene scene("Level");
	scene.Settings.Exposure = 2.0f;
	Entity car = scene.CreateEntity("Car");
	Entity wheel = scene.CreateEntity("Wheel", car);
	const Entity camera = scene.CreateEntity("Camera");
	wheel.GetTransform().Position.x = 5.0f;
	wheel.Add<Health>({ .Points = 7 });
	car.Add<Follower>({ .Target = wheel.GetId() });
	wheel.Add<Follower>({ .Target = camera.GetId() });
	car.Add<Reporter>({ .Log = &log });
	scene.Update(0.01f);

	SUBCASE("The whole scene keeps its ids")
	{
		log.clear();
		const Scope<Scene> copy = scene.Copy();
		CHECK(log.empty());
		CHECK(copy->Name == "Level");
		CHECK(copy->Settings == scene.Settings);
		CHECK(GetNames(copy->GetRootEntities()) == Names{ "Car", "Camera" });
		Entity copiedWheel = copy->FindEntity(wheel.GetId());
		REQUIRE(copiedWheel);
		CHECK(copiedWheel.GetParent() == copy->FindEntity(car.GetId()));
		CHECK(copiedWheel.GetTransform() == wheel.GetTransform());
		CHECK(copiedWheel.Get<Follower>().Target == camera.GetId());
		copiedWheel.Get<Health>().Points = 0;
		CHECK(wheel.Get<Health>().Points == 7);
		copy->Update(0.01f);
		CHECK(log == Names{ "start Car", "update Car" });
	}
	SUBCASE("A copied entity has new ids, also in its references")
	{
		const Entity copy = scene.Duplicate(car);
		CHECK(GetNames(scene.GetRootEntities()) == Names{ "Car", "Camera", "Car" });
		CHECK(copy.GetId() != car.GetId());
		REQUIRE_FALSE(copy.GetChildren().IsEmpty());
		const Entity copiedWheel = *copy.GetChildren().begin();
		CHECK(copiedWheel.Get<Health>().Points == 7);
		CHECK(copy.Get<Follower>().Target == copiedWheel.GetId());
		CHECK(copiedWheel.Get<Follower>().Target == camera.GetId()); // Not a part of the copy
		CHECK(scene.Duplicate(wheel).GetParent() == car);
	}
	SUBCASE("A part becomes a scene that is used many times")
	{
		const Scope<Scene> prefab = scene.Extract(car);
		CHECK(GetNames(prefab->GetRootEntities()) == Names{ "Car" });
		CHECK(prefab->Name == "Car");
		Scene level;
		const Entity garage = level.CreateEntity("Garage");
		const Entity first = level.Instantiate(*prefab);
		const Entity second = level.Instantiate(*prefab, garage);
		CHECK(first.GetId() != second.GetId());
		CHECK(second.GetParent() == garage);
		CHECK(level.GetEntityCount() == 5);
		CHECK(first.Get<Follower>().Target == (*first.GetChildren().begin()).GetId());

		// Several entities at the top get one parent.
		const Entity all = level.Instantiate(scene);
		CHECK(all.GetName() == "Level");
		CHECK(GetNames(all.GetChildren()) == Names{ "Car", "Camera" });
		CHECK(level.Instantiate(Scene("Empty")).GetName() == "Empty");
	}
}

TEST_CASE("Scene: a parent that is gone counts as no parent")
{
	Scene scene;
	Entity car = scene.CreateEntity("Car");
	Entity other = scene.CreateEntity("Other");
	Entity wheel = scene.CreateEntity("Wheel", other);
	car.Destroy();
	const Entity smoke = scene.CreateEntity("Smoke", car);
	CHECK_FALSE(smoke.GetParent());
	CHECK(wheel.SetParent(car));
	CHECK_FALSE(wheel.GetParent());
	CHECK(GetNames(scene.GetRootEntities()) == Names{ "Other", "Smoke", "Wheel" });
}

TEST_CASE("Scene: a component that is replaced may destroy its entity")
{
	Names log;
	Scene scene;
	Entity bomb = scene.CreateEntity("Bomb");
	bomb.Add<Reporter>({ .Log = &log, .WhenDestroyed = [](Entity entity) { entity.Destroy(); } });
	scene.Update(0.01f);
	log.clear();
	Reporter& replacement = bomb.Add<Reporter>({ .Log = &log });
	CHECK(replacement.Log == &log); // Still valid. The entity goes away with the next update.
	CHECK(log == Names{ "destroy Bomb" });
	scene.Update(0.01f);
	CHECK_FALSE(bomb);
	CHECK(scene.GetEntityCount() == 0);
}

TEST_CASE("Scene: children of a parent without size keep a usable place")
{
	const auto isFinite = [](const glm::vec3& v) { return !glm::any(glm::isnan(v)) && !glm::any(glm::isinf(v)); };
	Scene scene;
	Entity parent = scene.CreateEntity("Parent");
	Entity child = scene.CreateEntity("Child");
	parent.GetTransform().Position = { 1.0f, 2.0f, 3.0f };
	child.GetTransform().Position = { 2.0f, 2.0f, 5.0f };
	for (const glm::vec3 scale : { glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 1.0f) })
	{
		child.SetParent({});
		child.GetTransform() = { .Position = { 2.0f, 2.0f, 5.0f } };
		parent.GetTransform().Scale = scale;
		REQUIRE(child.SetParent(parent));
		const TransformComponent& place = child.GetTransform();
		CHECK(isFinite(place.Position));
		CHECK(isFinite(place.Scale));
		CHECK_FALSE(glm::any(glm::isnan(place.Rotation)));
		// When the parent grows, the child is where it was.
		parent.GetTransform().Scale = glm::vec3(1.0f);
		CHECK(glm::distance(glm::vec3(child.GetWorldTransform()[3]), glm::vec3(2.0f, 2.0f, 5.0f)) < 1.0e-4f);
	}
}

TEST_CASE("Scene: the active camera is the first one in the tree")
{
	Scene scene;
	Entity first = scene.CreateEntity("First");
	first.Add<CameraComponent>();
	scene.CreateEntity("Second").Add<CameraComponent>();
	CHECK(scene.FindActiveCamera() == first);
	first.SetParent(scene.CreateEntity("Car"));
	const std::string name = scene.FindActiveCamera().GetName();
	CHECK(name == "Second");
	// A copy creates its entities in another order.
	CHECK(scene.Copy()->FindActiveCamera().GetName() == name);
}
