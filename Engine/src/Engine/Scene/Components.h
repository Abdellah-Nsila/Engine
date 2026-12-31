// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"

#include <cstdint>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	class FieldVisitor;

	// The components of the engine. See Scene for how to write your own.

	// Where an entity is, relative to its parent. Every entity has one.
	struct TransformComponent
	{
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::quat Rotation = glm::identity<glm::quat>();
			glm::vec3 Scale = { 1.0f, 1.0f, 1.0f };

			[[nodiscard]] glm::mat4 GetMatrix() const;
			void SetMatrix(const glm::mat4& matrix);

			// Cameras look forward, and lights shine forward. Without rotation this is -Z.
			[[nodiscard]] glm::vec3 GetForward() const { return Rotation * glm::vec3(0.0f, 0.0f, -1.0f); }
			[[nodiscard]] glm::vec3 GetRight() const { return Rotation * glm::vec3(1.0f, 0.0f, 0.0f); }
			[[nodiscard]] glm::vec3 GetUp() const { return Rotation * glm::vec3(0.0f, 1.0f, 0.0f); }

			// Turns the entity to a direction, or to a point next to it in the same parent.
			void LookAlong(const glm::vec3& direction, const glm::vec3& up = { 0.0f, 1.0f, 0.0f });
			void LookAt(const glm::vec3& target, const glm::vec3& up = { 0.0f, 1.0f, 0.0f });

			void VisitFields(FieldVisitor& fields);
			bool operator==(const TransformComponent&) const = default;
	};

	// The place in the world, with all parents. The scene calculates it before drawing, so changes
	// to it have no effect. Entity::GetWorldTransform always has the newest value.
	struct WorldTransformComponent
	{
			glm::mat4 Matrix = glm::mat4(1.0f);
	};

	// Shows the scene from the place of the entity.
	struct CameraComponent
	{
			enum class ViewType : uint8_t
			{
				Perspective, // 3D
				Flat // 2D. Shows sprites and text only.
			};

			ViewType View = ViewType::Perspective;
			float FieldOfView = glm::radians(60.0f); // From bottom to top. Only for Perspective
			float NearPlane = 0.1f; // Only for Perspective
			float Height = 10.0f; // The part of the world between bottom and top. Only for Flat
			glm::vec4 BackgroundColor = { 0.05f, 0.06f, 0.08f, 1.0f }; // Only for Flat
			// The first active camera of a scene draws it.
			bool IsActive = true;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const CameraComponent&) const = default;
	};

	struct MeshComponent
	{
			AssetHandle Mesh = {};
			// Replaces the materials of the mesh. The place in the list is the number of the material
			// in the mesh. An empty handle keeps the one of the mesh.
			std::vector<AssetHandle> Materials = {};
			glm::vec4 Color = { 1.0f, 1.0f, 1.0f, 1.0f }; // Multiplied with the material
			bool CastsShadow = true;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const MeshComponent&) const = default;
	};

	// Shines forward from very far away. A scene has only one sun, and none without this.
	struct SunLightComponent
	{
			glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
			float Intensity = 1.2f;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const SunLightComponent&) const = default;
	};

	// The values of the lights are explained in Engine/Renderer/Light.h.
	struct PointLightComponent
	{
			glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
			float Intensity = 10.0f;
			float Range = 10.0f;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const PointLightComponent&) const = default;
	};

	// Shines forward.
	struct SpotLightComponent
	{
			glm::vec3 Color = { 1.0f, 1.0f, 1.0f };
			float Intensity = 10.0f;
			float Range = 10.0f;
			float InnerAngle = glm::radians(20.0f);
			float OuterAngle = glm::radians(30.0f);

			void VisitFields(FieldVisitor& fields);
			bool operator==(const SpotLightComponent&) const = default;
	};

	// A flat picture or a colored square. It is 1 meter high before scaling, and as wide as the
	// picture needs.
	struct SpriteComponent
	{
			AssetHandle Image = {}; // Without an image it has one color.
			glm::vec4 Color = { 1.0f, 1.0f, 1.0f, 1.0f }; // Multiplied with the image
			// An image can contain many pictures of the same size. The number counts row by row.
			int Columns = 1;
			int Rows = 1;
			int Picture = 0;
			float CornerRadius = 0.0f; // Only without an image. 0.5 makes a circle.
			bool IsPixelArt = false; // Keeps the pixels sharp
			bool IsFlipped = false; // Left and right
			bool IsAdditive = false; // Adds light, for fire and glow
			int Layer = 0; // Higher layers cover lower ones.

			void VisitFields(FieldVisitor& fields);
			bool operator==(const SpriteComponent&) const = default;
	};

	struct TextComponent
	{
			enum class Alignment : uint8_t
			{
				Left,
				Center,
				Right
			};

			std::string Text = "Text";
			AssetHandle Font = {}; // Without one it uses the font of the engine.
			glm::vec4 Color = { 1.0f, 1.0f, 1.0f, 1.0f };
			float Size = 1.0f;
			Alignment Align = Alignment::Center;
			int Layer = 0;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const TextComponent&) const = default;
	};

}
