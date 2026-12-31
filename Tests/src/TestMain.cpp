// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "Engine/Core/Log.h"

int main(int argc, char** argv)
{
	Engine::Log::Init();

	doctest::Context context;
	context.applyCommandLine(argc, argv);
	const int result = context.run();

	Engine::Log::Shutdown();
	return result;
}
