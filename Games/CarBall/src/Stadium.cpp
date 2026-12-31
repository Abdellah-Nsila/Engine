// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Stadium.h"

using namespace Engine;

namespace CarBall
{

	Entity CreateStadium(Scene& scene)
	{
		const Ref<Scene> model = AssetManager::Load<Scene>("carball/Stadium.glb");
		return model ? scene.Instantiate(*model) : Entity();
	}

}
