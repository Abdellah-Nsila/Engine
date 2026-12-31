// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Application.h"
#include "Engine/Core/Log.h"

// Defines main. Include this file in exactly one .cpp file of the application, and
// define Engine::CreateApplication there.
int main(int argc, char** argv)
{
	Engine::Log::Init();

	Engine::Scope<Engine::Application> application = Engine::CreateApplication(Engine::CommandLine(argc, argv));
	const int exitCode = application->Run();
	application.reset();

	Engine::Log::Shutdown();
	return exitCode;
}
