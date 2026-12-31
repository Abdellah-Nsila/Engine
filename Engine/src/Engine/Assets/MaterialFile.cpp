// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Assets/MaterialFile.h"
#include "Engine/Scene/FieldVisitor.h"

namespace Engine
{

	void MaterialFile::VisitFields(FieldVisitor& fields)
	{
		using namespace std::string_view_literals;
		static constexpr std::array alphaModes = { "Opaque"sv, "Mask"sv, "Blend"sv };
		constexpr FieldOptions color = { .Min = 0.0f, .Max = 1.0f, .Step = 0.005f, .IsColor = true };
		constexpr FieldOptions fraction = { .Min = 0.0f, .Max = 1.0f, .Step = 0.005f };
		constexpr FieldOptions strength = { .Min = 0.0f, .Max = 10.0f, .Step = 0.01f };

		fields.Visit("BaseColor", Values.BaseColor, color);
		fields.Visit("BaseColorImage", BaseColorImage, AssetType::Texture);
		fields.Visit("Metallic", Values.Metallic, fraction);
		fields.Visit("Roughness", Values.Roughness, fraction);
		fields.Visit("SurfaceImage", SurfaceImage, AssetType::Texture);
		fields.Visit("OcclusionStrength", Values.OcclusionStrength, fraction);
		fields.Visit("NormalImage", NormalImage, AssetType::Texture);
		fields.Visit("NormalStrength", Values.NormalStrength, strength);
		fields.Visit("Emissive", Values.Emissive, { .Min = 0.0f, .Step = 0.01f, .IsColor = true, .IsBright = true });
		fields.Visit("EmissiveImage", EmissiveImage, AssetType::Texture);
		fields.Visit("Clearcoat", Values.Clearcoat, fraction);
		fields.Visit("ClearcoatRoughness", Values.ClearcoatRoughness, fraction);
		fields.Visit("Alpha", Values.Alpha, alphaModes);
		fields.Visit("AlphaCutoff", Values.AlphaCutoff, fraction);
		fields.Visit("IsDoubleSided", Values.IsDoubleSided);
		fields.Visit("IsUnlit", Values.IsUnlit);
		fields.Visit("UVScale", Values.UVScale, { .Step = 0.02f });
		fields.Visit("UVOffset", Values.UVOffset, { .Step = 0.01f });
	}

}
