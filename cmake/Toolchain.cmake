# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

# Settings that apply to every target, ours and third party.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "Debug or Release" FORCE)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	# -Og keeps the debug build playable: unoptimized math is many times slower.
	set(CMAKE_C_FLAGS_DEBUG "-Og -g")
	set(CMAKE_CXX_FLAGS_DEBUG "-Og -g")
	# Line tables cost nothing at run time and make profiler output readable.
	set(CMAKE_C_FLAGS_RELEASE "-O2 -g1 -DNDEBUG")
	set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g1 -DNDEBUG")

	if(ENGINE_CPU_BASELINE AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
		add_compile_options("-march=${ENGINE_CPU_BASELINE}")
	endif()
endif()

if(ENGINE_SANITIZE)
	# The address sanitizer must cover everything that shares memory. The undefined
	# behaviour sanitizer is added to our own targets only, in EngineTargets.cmake.
	add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
	add_link_options(-fsanitize=address,undefined)
endif()

if(ENGINE_DIST)
	include(CheckIPOSupported)
	check_ipo_supported(RESULT ENGINE_IPO_SUPPORTED OUTPUT ENGINE_IPO_OUTPUT LANGUAGES C CXX)
	if(ENGINE_IPO_SUPPORTED)
		set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
		set(CMAKE_POLICY_DEFAULT_CMP0069 NEW)
	endif()
	add_link_options(-s)
endif()

# mold links several times faster than the default linker.
find_program(ENGINE_MOLD mold)
if(ENGINE_MOLD AND NOT ENGINE_DIST)
	add_link_options(-fuse-ld=mold)
endif()

# The cache lives inside build/, so it is easy to find and to delete.
find_program(ENGINE_CCACHE ccache)
if(ENGINE_CCACHE)
	set(ENGINE_COMPILER_LAUNCHER
		"${CMAKE_COMMAND}" -E env
		"CCACHE_DIR=${CMAKE_SOURCE_DIR}/build/.ccache"
		"CCACHE_MAXSIZE=2G"
		"CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime"
		"${ENGINE_CCACHE}"
	)
	set(CMAKE_C_COMPILER_LAUNCHER ${ENGINE_COMPILER_LAUNCHER})
	set(CMAKE_CXX_COMPILER_LAUNCHER ${ENGINE_COMPILER_LAUNCHER})
endif()
