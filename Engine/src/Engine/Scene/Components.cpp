// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/Components.h"
#include "Engine/Core/Math.h"
#include "Engine/Scene/FieldVisitor.h"
#include "Engine/Scene/SceneSettings.h"

namespace Engine
{

	using namespace std::string_view_literals;

	// ---- Transform -----------------------------------------------------------------------------

	glm::mat4 TransformComponent::GetMatrix() const
	{
		const glm::mat3 axes = glm::mat3_cast(Rotation);
		return { glm::vec4(axes[0] * Scale.x, 0.0f), glm::vec4(axes[1] * Scale.y, 0.0f),
				 glm::vec4(axes[2] * Scale.z, 0.0f), glm::vec4(Position, 1.0f) };
	}

	void TransformComponent::SetMatrix(const glm::mat4& matrix)
	{
		DecomposeTransform(matrix, Position, Rotation, Scale);
	}

	void TransformComponent::LookAlong(const glm::vec3& direction, const glm::vec3& up)
	{
		if (glm::length(direction) > 1.0e-6f)
			Rotation = LookRotation(direction, up);
	}

	void TransformComponent::LookAt(const glm::vec3& target, const glm::vec3& up)
	{
		LookAlong(target - Position, up);
	}

	void TransformComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Position", Position);
		fields.Visit("Rotation", Rotation);
		fields.Visit("Scale", Scale, { .Step = 0.02f });
	}

	// ---- The fields of the other components ------------------------------------------------------

	static constexpr FieldOptions ColorOptions = { .Min = 0.0f, .Step = 0.01f, .IsColor = true };
	static constexpr FieldOptions Positive = { .Min = 0.0f };
	static constexpr FieldOptions Fraction = { .Min = 0.0f, .Max = 1.0f, .Step = 0.005f };

	void CameraComponent::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array names = { "Perspective"sv, "Flat"sv };
		fields.Visit("View", View, names);
		const bool isFlat = View == ViewType::Flat;
		fields.When(!isFlat).Visit(
			"FieldOfView", FieldOfView,
			{ .Min = glm::radians(1.0f), .Max = glm::radians(170.0f), .Step = 0.01f, .IsAngle = true });
		fields.When(!isFlat).Visit("NearPlane", NearPlane, { .Min = 0.001f, .Step = 0.005f });
		fields.When(isFlat).Visit("Height", Height, { .Min = 0.01f });
		fields.When(isFlat).Visit("BackgroundColor", BackgroundColor, ColorOptions);
		fields.Visit("IsActive", IsActive);
	}

	void MeshComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Mesh", Mesh, AssetType::Mesh);
		fields.Visit("Materials", Materials, AssetType::Material);
		fields.Visit("Color", Color, ColorOptions);
		fields.Visit("CastsShadow", CastsShadow);
	}

	void SunLightComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Color", Color, ColorOptions);
		fields.Visit("Intensity", Intensity, { .Min = 0.0f, .Step = 0.01f });
	}

	void PointLightComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Color", Color, ColorOptions);
		fields.Visit("Intensity", Intensity, Positive);
		fields.Visit("Range", Range, Positive);
	}

	void SpotLightComponent::VisitFields(FieldVisitor& fields)
	{
		constexpr FieldOptions angle = { .Min = 0.0f, .Max = glm::radians(89.0f), .Step = 0.01f, .IsAngle = true };
		fields.Visit("Color", Color, ColorOptions);
		fields.Visit("Intensity", Intensity, Positive);
		fields.Visit("Range", Range, Positive);
		fields.Visit("InnerAngle", InnerAngle, angle);
		fields.Visit("OuterAngle", OuterAngle, angle);
	}

	void SpriteComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Image", Image, AssetType::Texture);
		fields.Visit("Color", Color, ColorOptions);
		fields.Visit("Columns", Columns, { .Min = 1.0f });
		fields.Visit("Rows", Rows, { .Min = 1.0f });
		fields.When(Columns * Rows > 1).Visit("Picture", Picture, Positive);
		fields.Visit("CornerRadius", CornerRadius, { .Min = 0.0f, .Max = 0.5f, .Step = 0.005f });
		fields.Visit("IsPixelArt", IsPixelArt);
		fields.Visit("IsFlipped", IsFlipped);
		fields.Visit("IsAdditive", IsAdditive);
		fields.Visit("Layer", Layer);
	}

	void TextComponent::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array names = { "Left"sv, "Center"sv, "Right"sv };
		fields.Visit("Text", Text);
		fields.Visit("Font", Font, AssetType::Font);
		fields.Visit("Color", Color, ColorOptions);
		fields.Visit("Size", Size, { .Min = 0.0f, .Step = 0.02f });
		fields.Visit("Align", Align, names);
		fields.Visit("Layer", Layer);
	}

	void SceneSettings::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array names = { "None"sv, "Film"sv, "Neutral"sv };
		fields.Visit("Haze", Sky.Haze, { .Min = 0.0f, .Max = 10.0f, .Step = 0.02f });
		fields.Visit("Clouds", Sky.Clouds, Fraction);
		fields.Visit("GroundColor", Sky.GroundColor, ColorOptions);
		fields.Visit("SkyPhoto", SkyPhoto, AssetType::Environment);
		fields.Visit("SkyBrightness", SkyBrightness, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("Gravity", Gravity);
		fields.Visit("Exposure", Exposure, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("Bloom", Bloom, Fraction);
		fields.Visit("ToneMapping", ToneMapping, names);
	}

}
