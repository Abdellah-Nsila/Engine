// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Field.h"

#include <Engine.h>

namespace CarBall
{

	// Puts the model with its floor, walls and goals into a scene. Waits until it is loaded.
	// Without the model, there is no floor. Then the result is no entity.
	Engine::Entity CreateStadium(Engine::Scene& scene);

}
