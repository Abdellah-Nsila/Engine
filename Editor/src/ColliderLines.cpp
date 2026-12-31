// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "ColliderLines.h"
#include "Picking.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>

using namespace Engine;

namespace Editor
{

	using ShapeType = ColliderComponent::ShapeType;
	using FlatShapeType = Collider2DComponent::ShapeType;

	namespace
	{

		// Linear colors
		constexpr glm::vec3 SolidColor = { 0.01f, 0.75f, 0.03f };
		constexpr glm::vec3 TriggerColor = { 0.01f, 0.35f, 1.0f };

		// Every edge once, although most of them belong to two triangles
		std::vector<glm::vec3> FindEdges(const MeshShape& shape)
		{
			constexpr size_t maxCount = 60000; // More lines would only slow down the editor.
			using Point = std::tuple<float, float, float>;
			std::set<std::pair<Point, Point>> found;
			std::vector<glm::vec3> result;
			for (size_t i = 0; i + 2 < shape.Indices.size() && result.size() < maxCount; i += 3)
			{
				for (size_t side = 0; side < 3; side++)
				{
					const glm::vec3& a = shape.Vertices[shape.Indices[i + side]];
					const glm::vec3& b = shape.Vertices[shape.Indices[i + (side + 1) % 3]];
					const Point first = { a.x, a.y, a.z };
					const Point second = { b.x, b.y, b.z };
					if (found.insert(std::minmax(first, second)).second)
					{
						result.push_back(a);
						result.push_back(b);
					}
				}
			}
			return result;
		}

		AssetHandle GetMesh(Entity entity, const ColliderComponent& collider)
		{
			const auto* visible = entity.TryGet<MeshComponent>();
			return collider.Mesh.IsValid() || !visible ? collider.Mesh : visible->Mesh;
		}

		// The size of a box, a sphere, ... before the scale of the entity
		glm::vec3 GetSize(const ColliderComponent& collider)
		{
			const float width = collider.Radius * 2.0f;
			switch (collider.Shape)
			{
				case ShapeType::Box: return collider.Size;
				case ShapeType::Sphere: return glm::vec3(width);
				case ShapeType::Capsule: return { width, std::max(collider.Height, width), width };
				case ShapeType::Cylinder: return { width, collider.Height, width };
				case ShapeType::Hull:
				case ShapeType::Mesh: break;
			}
			return glm::vec3(1.0f);
		}

		void AddFlat(
			DebugLines& lines, const Collider2DComponent& collider, TransformComponent place, const glm::vec3& color)
		{
			place.Position += place.Rotation * (glm::vec3(collider.Center, 0.0f) * place.Scale);
			const glm::vec2 scale = glm::abs(glm::vec2(place.Scale));
			const glm::vec3 right = place.GetRight();
			const glm::vec3 up = place.GetUp();
			glm::vec2 half = collider.Size * scale * 0.5f;
			if (collider.Shape == FlatShapeType::Box)
			{
				const std::array corners = { right * half.x + up * half.y, up * half.y - right * half.x,
											 right * -half.x - up * half.y, right * half.x - up * half.y };
				for (size_t i = 0; i < corners.size(); i++)
					lines.AddLine(place.Position + corners[i], place.Position + corners[(i + 1) % 4], color);
				return;
			}
			if (collider.Shape == FlatShapeType::Circle)
				half = glm::vec2(collider.Radius * std::max(scale.x, scale.y));
			// A circle whose halves are moved apart
			constexpr int segments = 32;
			const float length = std::max(half.y - half.x, 0.0f);
			const auto getPoint = [&](int index)
			{
				const float angle = glm::two_pi<float>() * static_cast<float>(index) / segments;
				const float side = index % segments < segments / 2 ? length : -length;
				return place.Position + right * std::cos(angle) * half.x + up * (std::sin(angle) * half.x + side);
			};
			for (int i = 0; i < segments; i++)
				lines.AddLine(getPoint(i), getPoint(i + 1), color);
		}

	}

	void ColliderLines::AddMesh(
		DebugLines& lines, AssetHandle asset, bool isHull, const glm::mat4& place, const glm::vec3& color)
	{
		const Ref<Mesh> mesh = AssetManager::Get<Mesh>(asset);
		if (!mesh)
			return;
		Edges& edges = (isHull ? m_Hulls : m_Meshes)[asset];
		if (edges.Mesh != mesh)
			edges = { mesh, isHull ? GetHullEdges(*mesh) : FindEdges(mesh->GetShape()) };
		for (size_t i = 0; i + 1 < edges.Points.size(); i += 2)
			lines.AddLine(
				glm::vec3(place * glm::vec4(edges.Points[i], 1.0f)),
				glm::vec3(place * glm::vec4(edges.Points[i + 1], 1.0f)), color);
	}

	void ColliderLines::Add(DebugLines& lines, Entity entity)
	{
		const auto* collider = entity.TryGet<ColliderComponent>();
		const auto* flat = entity.TryGet<Collider2DComponent>();
		if (!collider && !flat)
			return;
		TransformComponent place;
		place.SetMatrix(entity.GetWorldTransform());
		if (flat)
			AddFlat(lines, *flat, place, flat->IsTrigger ? TriggerColor : SolidColor);
		if (!collider)
			return;

		const glm::vec3 color = collider->IsTrigger ? TriggerColor : SolidColor;
		place.Position += place.Rotation * (collider->Center * place.Scale);
		const glm::vec3 scale = glm::abs(place.Scale);
		// Round shapes cannot be oval.
		const float radius = collider->Radius * std::max(scale.x, scale.z);
		const glm::vec3 up = place.GetUp();
		const glm::vec3 half = up * (collider->Height * scale.y * 0.5f);
		switch (collider->Shape)
		{
			case ShapeType::Box:
				place.Scale = collider->Size * scale * 0.5f;
				lines.AddBox(place.GetMatrix(), color);
				break;
			case ShapeType::Sphere:
				lines.AddSphere(place.Position, collider->Radius * std::max({ scale.x, scale.y, scale.z }), color);
				break;
			case ShapeType::Capsule:
			{
				const glm::vec3 end = up * std::max(collider->Height * scale.y * 0.5f - radius, 0.0f);
				lines.AddCapsule(place.Position - end, place.Position + end, radius, color);
				break;
			}
			case ShapeType::Cylinder:
				lines.AddCircle(place.Position + half, up, radius, color);
				lines.AddCircle(place.Position - half, up, radius, color);
				for (const glm::vec3& side :
					 { place.GetRight(), -place.GetRight(), place.GetForward(), -place.GetForward() })
					lines.AddLine(place.Position + half + side * radius, place.Position - half + side * radius, color);
				break;
			case ShapeType::Hull:
			case ShapeType::Mesh:
			{
				// The mesh of something that falls becomes a hull.
				bool isHull = collider->Shape == ShapeType::Hull;
				for (Entity owner = entity; owner && !isHull; owner = owner.GetParent())
				{
					if (const auto* body = owner.TryGet<RigidBodyComponent>())
					{
						isHull = body->Type == BodyType::Dynamic;
						break;
					}
				}
				AddMesh(lines, GetMesh(entity, *collider), isHull, place.GetMatrix(), color);
				break;
			}
		}
	}

	void ColliderLines::AddTree(DebugLines& lines, Entity entity)
	{
		Add(lines, entity);
		for (const Entity child : entity.GetChildren())
			AddTree(lines, child);
	}

	Bounds GetColliderBounds(Entity entity)
	{
		Bounds result;
		const auto add = [&](const glm::vec3& center, const glm::vec3& size)
		{
			result.Add(center - size * 0.5f);
			result.Add(center + size * 0.5f);
		};
		if (const auto* flat = entity.TryGet<Collider2DComponent>())
		{
			const bool isCircle = flat->Shape == FlatShapeType::Circle;
			add({ flat->Center, 0.0f }, { isCircle ? glm::vec2(flat->Radius * 2.0f) : flat->Size, 0.0f });
		}
		if (const auto* collider = entity.TryGet<ColliderComponent>())
		{
			const bool usesMesh = collider->Shape == ShapeType::Hull || collider->Shape == ShapeType::Mesh;
			const Ref<Mesh> mesh = usesMesh ? AssetManager::Get<Mesh>(GetMesh(entity, *collider)) : nullptr;
			if (mesh)
				add(collider->Center + mesh->GetBounds().GetCenter(), mesh->GetBounds().GetSize());
			else
				add(collider->Center, GetSize(*collider));
		}
		return result;
	}

	// ---- New components -----------------------------------------------------------------------

	static ColliderComponent FindShape(Entity entity)
	{
		const auto* visible = entity.TryGet<MeshComponent>();
		if (!visible)
			return {};
		if (visible->Mesh == BasicShapes::Sphere)
			return { .Shape = ShapeType::Sphere };
		if (visible->Mesh == BasicShapes::Capsule)
			return { .Shape = ShapeType::Capsule, .Height = 2.0f };
		if (visible->Mesh == BasicShapes::Cylinder)
			return { .Shape = ShapeType::Cylinder };
		if (visible->Mesh == BasicShapes::Cone)
			return { .Shape = ShapeType::Hull };
		const Ref<Mesh> mesh = AssetManager::Load<Mesh>(visible->Mesh);
		const Bounds bounds = mesh ? mesh->GetBounds() : Bounds();
		if (bounds.IsEmpty())
			return {};
		// A flat floor gets some depth below it. Fast things could fly through a thin one.
		constexpr float thickness = 0.1f;
		glm::vec3 size = bounds.GetSize();
		glm::vec3 center = bounds.GetCenter();
		if (size.y < 0.001f)
		{
			center.y -= thickness * 0.5f;
			size.y = thickness;
		}
		return { .Center = center, .Size = glm::max(size, glm::vec3(0.01f)) };
	}

	static Collider2DComponent FindFlatShape(Entity entity)
	{
		const Bounds bounds = GetLocalBounds(entity);
		if (bounds.IsEmpty())
			return {};
		return { .Center = glm::vec2(bounds.GetCenter()),
				 .Size = glm::max(glm::vec2(bounds.GetSize()), glm::vec2(0.01f)) };
	}

	template <typename T>
	static bool HasInTree(Entity entity)
	{
		if (entity.Has<T>())
			return true;
		for (const Entity child : entity.GetChildren())
		{
			if (HasInTree<T>(child))
				return true;
		}
		return false;
	}

	void AddComponent(Entity entity, const ComponentType& type)
	{
		type.Add(entity);
		const bool isBody = type.Name == "RigidBody" && !HasInTree<ColliderComponent>(entity);
		const bool isFlatBody = type.Name == "RigidBody2D" && !HasInTree<Collider2DComponent>(entity);
		if (type.Name == "Collider" || isBody)
			entity.Add<ColliderComponent>(FindShape(entity));
		if (type.Name == "Collider2D" || isFlatBody)
			entity.Add<Collider2DComponent>(FindFlatShape(entity));
	}

}
