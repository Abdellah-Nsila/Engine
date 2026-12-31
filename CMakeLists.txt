cmake_minimum_required(VERSION 3.25)

project(Engine
	VERSION 0.1.0
	DESCRIPTION "A C++ game engine for 3D and 2D games"
	LANGUAGES C CXX
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
	message(FATAL_ERROR "Build in a separate folder. Use a preset: cmake --preset debug")
endif()

option(ENGINE_BUILD_TESTS "Build the unit and rendering tests" ON)
option(ENGINE_SANITIZE "Enable the address and undefined behaviour sanitizers" OFF)
option(ENGINE_DIST "Shipping build: no asserts, no logs, no profiler" OFF)
option(ENGINE_PROFILE "Build with support for the Tracy profiler" OFF)
option(ENGINE_WARNINGS_AS_ERRORS "Treat warnings in our own code as errors" OFF)
set(ENGINE_CPU_BASELINE "x86-64-v3" CACHE STRING "Value for -march. Empty means the compiler default")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(Toolchain)
include(EngineTargets)

if(ENGINE_BUILD_TESTS)
	enable_testing()
endif()

add_subdirectory(Engine)
add_subdirectory(Sandbox)
add_subdirectory(Games/CarBall)
add_subdirectory(Games/Wickling)
add_subdirectory(Editor)
if(ENGINE_BUILD_TESTS)
	add_subdirectory(Tests)
endif()

# Programs for players look for the assets next to themselves. "cmake --install" copies both
# into one folder. The link does the same for programs that start from the build folder.
install(DIRECTORY assets DESTINATION . COMPONENT Applications)
if(ENGINE_DIST)
	file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
	file(CREATE_LINK "${CMAKE_SOURCE_DIR}/assets" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets" SYMBOLIC)
endif()
