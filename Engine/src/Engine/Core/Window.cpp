// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Window.h"

#include "Platform/GLFW/GlfwWindow.h"

namespace Engine
{

	Scope<Window> Window::Create(const WindowSpecification& specification)
	{
		return GlfwWindow::Create(specification);
	}

}
