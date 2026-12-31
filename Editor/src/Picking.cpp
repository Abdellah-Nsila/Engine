// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Picking.h"
#include "ColliderLines.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <limits>
#include <optional>
#include <tuple>
#include <vector>

using namespace Engine;

namespace Editor
{

	namespace
	{

		// The distance along the ray, in lengths of its direction
		std::optional<float> HitBounds(const Ray& ray, const Bounds& bounds)
		{
			float enter = 0.0f;
			float leave = std::numeric_limits<float>::max();
			for (int i = 0; i < 3; i++)
			{
				if (std::abs(ray.Direction[i]) < 1.0e-20f)
				{
					if (ray.Origin[i] < bounds.Min[i] || ray.Origin[i] > bounds.Max[i])
						return std::nullopt;
					continue;
				}
				const float a = (bounds.Min[i] - ray.Origin[i]) / ray.Direction[i];
				const float b = (bounds.Max[i] - ray.Origin[i]) / ray.Direction[i];
				enter = std::max(enter, std::min(a, b));
				leave = std::min(leave, std::max(a, b));
			}
			return enter <= leave ? std::optional(enter) : std::nullopt;
		}

		// From "Fast, Minimum Storage Ray/Triangle Intersection" by Möller and Trumbore. Both sides count.
		std::optional<float> HitTriangle(const Ray& ray, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c)
		{
			const glm::vec3 edge1 = b - a;
			const glm::vec3 edge2 = c - a;
			const glm::vec3 p = glm::cross(ray.Direction, edge2);
			const float determinant = glm::dot(edge1, p);
			if (determinant == 0.0f)
				return std::nullopt;
			const glm::vec3 toOrigin = ray.Origin - a;
			const float u = glm::dot(toOrigin, p) / determinant;
			const glm::vec3 q = glm::cross(toOrigin, edge1);
			const float v = glm::dot(ray.Direction, q) / determinant;
			if (u < 0.0f || v < 0.0f || u + v > 1.0f)
				return std::nullopt;
			const float distance = glm::dot(edge2, q) / determinant;
			return distance > 0.0f ? std::optional(distance) : std::nullopt;
		}

		std::optional<float> HitMesh(const Ray& ray, const Mesh& mesh)
		{
			if (!HitBounds(ray, mesh.GetBounds()))
				return std::nullopt;
			const MeshShape& shape = mesh.GetShape();
			std::optional<float> nearest;
			for (size_t i = 0; i + 2 < shape.Indices.size(); i += 3)
			{
				const std::optional<float> distance = HitTriangle(
					ray, shape.Vertices[shape.Indices[i]], shape.Vertices[shape.Indices[i + 1]],
					shape.Vertices[shape.Indices[i + 2]]);
				if (distance && (!nearest || *distance < *nearest))
					nearest = distance;
			}
			return nearest;
		}

		Bounds GetSpriteBounds(const SpriteComponent& sprite)
		{
			float width = 1.0f;
			if (const Ref<Texture> image = AssetManager::Get<Texture>(sprite.Image))
				width = static_cast<float>(image->GetWidth()) / static_cast<float>(image->GetHeight()) *
						static_cast<float>(std::max(sprite.Rows, 1)) / static_cast<float>(std::max(sprite.Columns, 1));
			return { { width * -0.5f, -0.5f, 0.0f }, { width * 0.5f, 0.5f, 0.0f } };
		}

		Bounds GetTextBounds(const TextComponent& text)
		{
			const Ref<Font> font =
				text.Font.IsValid() ? AssetManager::Get<Font>(text.Font) : Renderer::GetDefaultFont();
			if (!font || text.Text.empty())
				return {};
			const glm::vec2 size = font->Measure(text.Text) * text.Size;
			float left = 0.0f;
			if (text.Align != TextComponent::Alignment::Left)
				left = text.Align == TextComponent::Alignment::Center ? size.x * -0.5f : -size.x;
			// The first line stands at the position, and the others are below it.
			const float top = font->GetAscent() * text.Size;
			return { { left, top - size.y, 0.0f }, { left + size.x, top, 0.0f } };
		}

	}

	Bounds GetLocalBounds(Entity entity)
	{
		Bounds result;
		if (const auto* mesh = entity.TryGet<MeshComponent>())
		{
			if (const Ref<Mesh> shape = AssetManager::Get<Mesh>(mesh->Mesh))
				result.Add(shape->GetBounds());
		}
		if (const auto* sprite = entity.TryGet<SpriteComponent>())
			result.Add(GetSpriteBounds(*sprite));
		if (const auto* text = entity.TryGet<TextComponent>())
		{
			const Bounds bounds = GetTextBounds(*text);
			if (!bounds.IsEmpty())
				result.Add(bounds);
		}
		return result.IsEmpty() ? GetColliderBounds(entity) : result;
	}

	static bool IsOnlyCollider(Entity entity)
	{
		return !entity.Has<MeshComponent>() && !entity.Has<SpriteComponent>() && !entity.Has<TextComponent>();
	}

	static void AddWorldBounds(Entity entity, const glm::mat4& place, Bounds& result)
	{
		const Bounds local = GetLocalBounds(entity);
		if (!local.IsEmpty())
			result.Add(local.Transform(place));
		for (const Entity child : entity.GetChildren())
			AddWorldBounds(child, place * child.GetTransform().GetMatrix(), result);
	}

	Bounds GetWorldBounds(Entity entity)
	{
		Bounds result;
		const glm::mat4 place = entity.GetWorldTransform();
		AddWorldBounds(entity, place, result);
		if (result.IsEmpty())
			result.Add(glm::vec3(place[3]));
		return result;
	}

	Hit FindHit(Scene& scene, const Ray& ray, bool findsColliders)
	{
		Hit result;
		result.Distance = std::numeric_limits<float>::max();
		scene.UpdateWorldTransforms();
		// The ray moves into the space of the entity. Its direction may change its length there, so
		// distances stay the same.
		const auto test = [&](Entity entity, const glm::mat4& place, const auto& getDistance)
		{
			if (glm::determinant(glm::mat3(place)) == 0.0f)
				return;
			const glm::mat4 inverse = glm::inverse(place);
			const Ray local = { glm::vec3(inverse * glm::vec4(ray.Origin, 1.0f)), glm::mat3(inverse) * ray.Direction };
			const std::optional<float> distance = getDistance(local);
			if (distance && *distance < result.Distance)
				result = { entity, ray.Origin + ray.Direction * *distance, *distance };
		};
		scene.Each<MeshComponent, WorldTransformComponent>(
			[&](Entity entity, const MeshComponent& component, const WorldTransformComponent& world)
			{
				if (const Ref<Mesh> mesh = AssetManager::Get<Mesh>(component.Mesh))
					test(entity, world.Matrix, [&](const Ray& local) { return HitMesh(local, *mesh); });
			});
		scene.Each<SpriteComponent, WorldTransformComponent>(
			[&](Entity entity, const SpriteComponent& sprite, const WorldTransformComponent& world)
			{
				test(entity, world.Matrix, [&](const Ray& local) { return HitBounds(local, GetSpriteBounds(sprite)); });
			});
		scene.Each<TextComponent, WorldTransformComponent>(
			[&](Entity entity, const TextComponent& text, const WorldTransformComponent& world)
			{ test(entity, world.Matrix, [&](const Ray& local) { return HitBounds(local, GetTextBounds(text)); }); });
		if (!findsColliders)
			return result;
		scene.Each<ColliderComponent, WorldTransformComponent>(
			[&](Entity entity, const ColliderComponent&, const WorldTransformComponent& world)
			{
				if (IsOnlyCollider(entity))
					test(
						entity, world.Matrix,
						[&](const Ray& local) { return HitBounds(local, GetColliderBounds(entity)); });
			});
		return result;
	}

	Hit FindHit(Scene& scene, const glm::vec2& position, bool findsColliders)
	{
		Hit result;
		result.Position = glm::vec3(position, 0.0f);
		scene.UpdateWorldTransforms();
		std::tuple<int, float> best = { std::numeric_limits<int>::min(), 0.0f };
		const auto test = [&](Entity entity, const glm::mat4& place, const Bounds& bounds, int layer)
		{
			// The depth does not matter here, so a flat matrix is enough.
			const glm::mat2 axes = { glm::vec2(place[0]), glm::vec2(place[1]) };
			if (bounds.IsEmpty() || glm::determinant(axes) == 0.0f)
				return;
			const glm::vec2 local = glm::inverse(axes) * (position - glm::vec2(place[3]));
			const bool isInside = local.x >= bounds.Min.x && local.x <= bounds.Max.x && local.y >= bounds.Min.y &&
								  local.y <= bounds.Max.y;
			const std::tuple<int, float> order = { layer, place[3].z };
			if (isInside && (!result.Entity || order >= best))
			{
				best = order;
				result.Entity = entity;
			}
		};
		scene.Each<SpriteComponent, WorldTransformComponent>(
			[&](Entity entity, const SpriteComponent& sprite, const WorldTransformComponent& world)
			{ test(entity, world.Matrix, GetSpriteBounds(sprite), sprite.Layer); });
		scene.Each<TextComponent, WorldTransformComponent>(
			[&](Entity entity, const TextComponent& text, const WorldTransformComponent& world)
			{ test(entity, world.Matrix, GetTextBounds(text), text.Layer); });
		// Everything visible is in front of these.
		if (result.Entity || !findsColliders)
			return result;
		scene.Each<Collider2DComponent, WorldTransformComponent>(
			[&](Entity entity, const Collider2DComponent&, const WorldTransformComponent& world)
			{ test(entity, world.Matrix, GetColliderBounds(entity), 0); });
		return result;
	}

	Entity GetClickedEntity(Entity hit, Entity selected)
	{
		if (!hit)
			return {};
		std::vector<Entity> path; // From the top of the tree down to the entity
		for (Entity entity = hit; entity; entity = entity.GetParent())
			path.insert(path.begin(), entity);
		// Stay on the level where the selection is, or go below it.
		for (Entity entity = selected; entity; entity = entity.GetParent())
		{
			const auto found = std::ranges::find(path, entity);
			if (found != path.end())
				return found + 1 == path.end() ? *found : *(found + 1);
		}
		return path.front();
	}

}
