// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Document.h"
#include "TestFiles.h"

#include <Engine.h>
#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <fstream>
#include <string>

using namespace Editor;
using namespace Engine;

namespace
{

	// Counts its updates in the entity itself, so a test can see which copy of the scene has run.
	struct Mover
	{
			void OnFixedUpdate(Entity entity, Timestep) { entity.GetTransform().Position.x += 1.0f; }
			void OnUpdate(Entity entity, Timestep) { entity.GetTransform().Position.y += 1.0f; }
			void VisitFields(FieldVisitor&) {}
	};

	float GetX(Document& document, UUID id)
	{
		return document.GetScene().FindEntity(id).GetTransform().Position.x;
	}

}

TEST_CASE("Document: a new scene can be seen at once and has no changes")
{
	Document document;
	CHECK(document.GetTitle() == "New scene");
	CHECK(document.GetScene().FindActiveCamera());
	CHECK_FALSE(document.HasChanges());
	CHECK_FALSE(document.CanUndo());
	CHECK_FALSE(document.Save()); // It has no file yet.

	document.NewScene(true);
	const Entity camera = document.GetScene().FindActiveCamera();
	REQUIRE(camera);
	CHECK(camera.Get<CameraComponent>().View == CameraComponent::ViewType::Flat);
}

TEST_CASE("Document: every step can be undone and repeated")
{
	Document document;
	const UUID id = document.GetScene().CreateEntity("Box").GetId();
	document.Commit("Add Box");
	document.GetScene().FindEntity(id).GetTransform().Position.x = 5.0f;
	document.Commit("Move Box");
	CHECK(document.HasChanges());
	CHECK(document.GetUndoName() == "Move Box");

	document.Undo();
	CHECK(GetX(document, id) == 0.0f);
	CHECK(document.GetUndoName() == "Add Box");
	CHECK(document.GetRedoName() == "Move Box");
	document.Undo();
	CHECK_FALSE(document.GetScene().FindEntity(id));
	CHECK_FALSE(document.CanUndo());
	CHECK_FALSE(document.HasChanges()); // This is the scene from the start.
	document.Undo(); // Nothing happens.

	document.Redo();
	document.Redo();
	CHECK(GetX(document, id) == 5.0f);
	CHECK_FALSE(document.CanRedo());

	// Something new makes the future impossible.
	document.Undo();
	document.GetScene().CreateEntity("Ball");
	document.Commit("Add Ball");
	CHECK_FALSE(document.CanRedo());
}

TEST_CASE("Document: a value that follows the mouse is one step")
{
	Document document;
	const UUID id = document.GetScene().CreateEntity("Box").GetId();
	document.Commit("Add Box");
	for (int i = 1; i <= 10; i++)
	{
		document.GetScene().FindEntity(id).GetTransform().Position.x = static_cast<float>(i);
		document.Change("Move Box");
	}
	CHECK(document.HasChanges());
	CHECK(document.GetUndoName() == "Move Box");
	document.FinishChange();
	document.FinishChange(); // Only the first call has something to do.
	document.Undo();
	CHECK(GetX(document, id) == 0.0f);
	CHECK(document.GetUndoName() == "Add Box");
}

TEST_CASE("Document: undo, saving and playing do not forget a change that is not finished")
{
	const TemporaryFolder folder("document");
	const std::string file = (folder / "Level.scene").string();
	Document document;
	const UUID id = document.GetScene().CreateEntity("Box").GetId();
	document.Commit("Add Box");

	SUBCASE("Undo")
	{
		document.GetScene().FindEntity(id).GetTransform().Position.x = 3.0f;
		document.Change("Move Box");
		document.Undo();
		CHECK(GetX(document, id) == 0.0f);
		document.Redo();
		CHECK(GetX(document, id) == 3.0f);
	}
	SUBCASE("Save")
	{
		document.GetScene().FindEntity(id).GetTransform().Position.x = 3.0f;
		document.Change("Move Box");
		REQUIRE(document.SaveAs(file));
		CHECK_FALSE(document.HasChanges());
		REQUIRE(document.Open(file));
		CHECK(GetX(document, id) == 3.0f);
	}
	SUBCASE("Play")
	{
		document.GetScene().FindEntity(id).GetTransform().Position.x = 3.0f;
		document.Change("Move Box");
		document.Play();
		document.Stop();
		CHECK(GetX(document, id) == 3.0f);
		CHECK(document.GetUndoName() == "Move Box");
	}
	SUBCASE("Something else changes")
	{
		document.GetScene().FindEntity(id).GetTransform().Position.x = 3.0f;
		document.Change("Move Box");
		document.Change("Rename Box");
		document.FinishChange();
		CHECK(document.GetUndoName() == "Rename Box");
		document.Undo();
		CHECK(document.GetUndoName() == "Move Box");
	}
}

TEST_CASE("Document: the number of steps has a limit")
{
	Document document;
	for (int i = 0; i < 150; i++)
	{
		document.GetScene().CreateEntity("Box");
		document.Commit("Add Box");
	}
	int steps = 0;
	for (; document.CanUndo(); steps++)
		document.Undo();
	CHECK(steps == 100);
}

TEST_CASE("Document: saves and opens scenes")
{
	const TemporaryFolder folder("document");
	const std::string file = (folder / "Level 1.scene").string();
	Document document;
	document.GetScene().CreateEntity("Box");
	document.Commit("Add Box");
	REQUIRE(document.SaveAs(file));
	CHECK(document.GetTitle() == "Level 1");
	CHECK(document.GetScene().Name == "Level 1");
	CHECK_FALSE(document.HasChanges());

	document.GetScene().CreateEntity("Ball");
	document.Commit("Add Ball");
	CHECK(document.HasChanges());
	CHECK(document.Save());
	document.Undo();
	CHECK(document.HasChanges()); // The file has the ball.

	const uint32_t number = document.GetSceneNumber();
	REQUIRE(document.Open(file));
	CHECK(document.GetSceneNumber() != number);
	CHECK(document.GetScene().FindEntity("Ball"));
	CHECK_FALSE(document.CanUndo());

	// A file that cannot be read or written changes nothing.
	CHECK_FALSE(document.Open((folder / "Missing.scene").string()));
	CHECK(document.GetScene().FindEntity("Ball"));
	CHECK_FALSE(document.SaveAs("/proc/engine/Other.scene"));
	CHECK(document.GetFileName() == file);
	CHECK(document.GetScene().Name == "Level 1");
}

TEST_CASE("Document: work can be protected without saving it")
{
	const TemporaryFolder folder("document");
	const std::string file = (folder / "Level.scene").string();
	const std::filesystem::path copy = folder / "Unsaved.scene";
	{
		Document document;
		REQUIRE(document.SaveAs(file));
		document.GetScene().CreateEntity("Box");
		document.Commit("Add Box");
		REQUIRE(document.SaveCopy(copy));
		CHECK(document.HasChanges());
	}
	Document document;
	REQUIRE(document.Restore(copy, file));
	CHECK(document.GetFileName() == file);
	CHECK(document.GetScene().FindEntity("Box"));
	CHECK(document.HasChanges());
	CHECK(document.Save());
	CHECK_FALSE(document.HasChanges());
}

TEST_CASE("Document: selects, deletes, copies and moves entities")
{
	Document document;
	Scene& scene = document.GetScene();
	const Entity car = scene.CreateEntity("Car");
	const Entity wheel = scene.CreateEntity("Wheel", car);
	const Entity road = scene.CreateEntity("Road");
	document.Commit("Add a car");

	document.Select(car);
	document.AddToSelection(wheel);
	document.AddToSelection(road);
	CHECK(document.GetSelected() == road);
	CHECK(document.GetSelectedRoots().size() == 2); // The wheel follows the car.
	document.ToggleSelection(road);
	CHECK_FALSE(document.IsSelected(road.GetId()));
	CHECK(document.GetSelected() == wheel);

	SUBCASE("Delete")
	{
		document.DeleteSelection();
		CHECK_FALSE(document.GetScene().FindEntity("Wheel"));
		CHECK(document.GetSelection().empty());
		CHECK(document.GetUndoName() == "Delete Car");
		document.Undo();
		CHECK(document.GetScene().FindEntity("Wheel").GetParent() == document.GetScene().FindEntity("Car"));
	}
	SUBCASE("Duplicate")
	{
		document.DuplicateSelection();
		CHECK(document.GetScene().GetEntityCount() == 7);
		REQUIRE(document.GetSelection().size() == 1);
		CHECK(document.GetSelected() != car);
		CHECK_FALSE(document.GetSelected().GetChildren().IsEmpty());
		// The selection refers to something that undo removes.
		document.Undo();
		CHECK(document.GetSelection().empty());
		CHECK_FALSE(document.GetSelected());
	}
	SUBCASE("Move in the tree")
	{
		document.Select(road);
		document.MoveSelectionTo(car);
		CHECK(document.GetScene().FindEntity("Road").GetParent() == document.GetScene().FindEntity("Car"));
		// This would be a circle.
		document.Select(document.GetScene().FindEntity("Car"));
		document.MoveSelectionTo(document.GetScene().FindEntity("Road"));
		CHECK_FALSE(document.GetScene().FindEntity("Car").GetParent());
		CHECK(document.GetUndoName() == "Move in the tree");
		// It is already there, so this is no step.
		document.MoveSelectionTo({});
		document.Undo();
		CHECK_FALSE(document.GetScene().FindEntity("Road").GetParent());
	}
	SUBCASE("Copy to another scene")
	{
		document.CopySelection();
		document.NewScene(false);
		CHECK(document.CanPaste());
		document.Paste();
		document.Paste();
		CHECK(document.GetScene().GetEntityCount() == 6); // Two cars with a wheel, a camera and the sun
		CHECK(document.GetSelected().GetName() == "Car");
		CHECK(document.GetUndoName() == "Paste Car");
	}
}

TEST_CASE("Document: what is pasted stays where it was")
{
	Document document;
	Scene& scene = document.GetScene();
	Entity car = scene.CreateEntity("Car");
	car.GetTransform().Position = { 10.0f, 2.0f, 0.0f };
	car.GetTransform().Rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	car.GetTransform().Scale = glm::vec3(2.0f);
	Entity wheel = scene.CreateEntity("Wheel", car);
	wheel.GetTransform().Position = { 0.3f, 0.1f, 1.7f };
	const Entity road = scene.CreateEntity("Road");
	document.Commit("Add a car");
	const TransformComponent transform = wheel.GetTransform();
	const glm::mat4 place = wheel.GetWorldTransform();
	const auto isAtPlace = [&]
	{
		const glm::mat4 other = document.GetSelected().GetWorldTransform();
		for (int i = 0; i < 4; i++)
		{
			if (glm::distance(place[i], other[i]) > 1.0e-4f)
				return false;
		}
		return true;
	};
	document.Select(wheel);
	document.CopySelection();

	SUBCASE("next to the original")
	{
		document.Paste();
		CHECK(document.GetSelected() != wheel);
		CHECK(document.GetSelected().GetParent() == car);
		CHECK(document.GetSelected().GetTransform() == transform); // Every digit is the same.
	}
	SUBCASE("next to something else")
	{
		document.Select(road);
		document.Paste();
		CHECK_FALSE(document.GetSelected().GetParent());
		CHECK(isAtPlace());
	}
	SUBCASE("after it was cut")
	{
		document.DeleteSelection();
		document.Paste();
		CHECK_FALSE(document.GetSelected().GetParent());
		CHECK(isAtPlace());
	}
	SUBCASE("in another scene")
	{
		document.NewScene(false);
		document.Paste();
		CHECK(document.GetSelected().GetName() == "Wheel");
		CHECK(isAtPlace());
	}
}

TEST_CASE("Document: either a file or entities are selected")
{
	Document document;
	const AssetHandle asset = AssetHandle::FromName("mygame/Stone.material");
	document.Select(document.GetScene().FindActiveCamera());
	document.SelectAsset(asset);
	CHECK(document.GetSelection().empty());
	CHECK(document.GetSelectedAsset() == asset);
	document.Select(document.GetScene().FindActiveCamera());
	CHECK_FALSE(document.GetSelectedAsset().IsValid());
}

TEST_CASE("Document: playing changes only a copy")
{
	ComponentRegistry::Register<Mover>("Mover");
	Document document;
	Entity entity = document.GetScene().CreateEntity("Car");
	entity.Add<Mover>();
	const UUID id = entity.GetId();
	document.Commit("Add Car");
	document.Select(entity);

	document.FixedUpdate(0.01f); // Nothing moves before the game starts.
	CHECK(GetX(document, id) == 0.0f);
	document.Play();
	CHECK_FALSE(document.CanUndo());
	document.Update(0.01f);
	document.FixedUpdate(0.01f);
	document.FixedUpdate(0.01f);
	document.Update(0.01f);
	CHECK(GetX(document, id) == 2.0f);
	CHECK(document.GetSelected().GetName() == "Car"); // The same entity is selected in the copy.

	document.SetPaused(true);
	document.FixedUpdate(0.01f);
	CHECK(GetX(document, id) == 2.0f);
	document.Step();
	document.FixedUpdate(0.01f);
	document.FixedUpdate(0.01f);
	CHECK(GetX(document, id) == 3.0f);
	document.SetPaused(false);
	document.FixedUpdate(0.01f);
	CHECK(GetX(document, id) == 4.0f);

	// Changes while playing are only for trying things out.
	document.GetSelected().SetName("Truck");
	document.Commit("Rename Car");
	document.Stop();
	CHECK(GetX(document, id) == 0.0f);
	CHECK(document.GetSelected().GetName() == "Car");
	CHECK(document.GetUndoName() == "Add Car");
}
