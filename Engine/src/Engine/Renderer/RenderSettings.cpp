// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/RenderSettings.h"

namespace Engine
{

	RenderSettings RenderSettings::Low()
	{
		RenderSettings settings;
		settings.ShadowCascades = 2;
		settings.ShadowSize = 1024;
		settings.ShadowDistance = 60.0f;
		settings.ShadowSoftness = 1;
		settings.RenderScale = 0.75f;
		settings.HasBloom = false;
		settings.Anisotropy = 2.0f;
		return settings;
	}

	RenderSettings RenderSettings::High()
	{
		RenderSettings settings;
		settings.ShadowCascades = 4;
		settings.ShadowDistance = 200.0f;
		settings.ShadowSoftness = 3;
		settings.Anisotropy = 16.0f;
		return settings;
	}

}
