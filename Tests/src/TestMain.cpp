#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "Engine/Log.h"

int	main(int argc, char** argv)
{
	Engine::Log::Init();

	doctest::Context	context;
	context.applyCommandLine(argc, argv);
	return context.run();
}
