// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Scene/Components.h"
#include "Engine/Scene/Scene.h"

namespace Engine
{

	// Where physics had an entity before and after the last fixed update, relative to its parent.
	// Frames come at other times than fixed updates, so they show a place between these two.
	struct Scene::MotionComponent
	{
			TransformComponent Before;
			TransformComponent After;
	};

}
