#pragma once

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Renderer/Light.h"
#include "Engine/Renderer/RenderSettings.h"

namespace Engine
{

	class FieldVisitor;

	// How a whole scene looks. See View3D for the meaning of the values.
	struct SceneSettings
	{
			SkySettings Sky = {};
			AssetHandle SkyPhoto = {}; // An Environment that replaces the calculated sky
			float SkyBrightness = 1.0f;

			float Exposure = 1.0f;
			float Bloom = 0.05f;
			Engine::ToneMapping ToneMapping = ToneMapping::Film; // Only for 3D

			void VisitFields(FieldVisitor& fields);
			bool operator==(const SceneSettings&) const = default;
	};

}
