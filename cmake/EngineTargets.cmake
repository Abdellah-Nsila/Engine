# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

# Options for our own code. Third-party targets must not use this.
function(engine_target_options target)
	target_compile_features(${target} PRIVATE cxx_std_20)

	if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
		target_compile_options(${target} PRIVATE
			-Wall -Wextra -Wpedantic
			-Wnon-virtual-dtor -Woverloaded-virtual -Wnull-dereference -Wimplicit-fallthrough
			$<$<BOOL:${ENGINE_WARNINGS_AS_ERRORS}>:-Werror>
			# Lets ccache see through precompiled headers.
			$<$<CXX_COMPILER_ID:GNU>:-fpch-preprocess>
		)
	endif()

	if(ENGINE_SANITIZE)
		target_compile_options(${target} PRIVATE
			-fsanitize=undefined -fno-sanitize-recover=undefined
		)
		get_target_property(type ${target} TYPE)
		if(type STREQUAL "EXECUTABLE")
			target_sources(${target} PRIVATE "${CMAKE_SOURCE_DIR}/cmake/KeepLibrariesLoaded.cpp")
		endif()
	endif()
endfunction()

# Adds an executable that uses the engine.
# usage: engine_add_app(<name> <source>...)
function(engine_add_app target)
	add_executable(${target} ${ARGN})
	target_link_libraries(${target} PRIVATE Engine::Engine)
	engine_target_options(${target})
	install(TARGETS ${target} RUNTIME DESTINATION . COMPONENT Applications)
endfunction()

# Adds a test that runs an app for a moment. It fails if the app reports an error.
# usage: engine_test_app(<app> <name of the test> <argument>...)
function(engine_test_app app name)
	if(NOT ENGINE_BUILD_TESTS)
		return()
	endif()
	add_test(NAME "${app}: ${name}" COMMAND ${app} --headless --frames 30 ${ARGN})
	set_tests_properties("${app}: ${name}" PROPERTIES
		FAIL_REGULAR_EXPRESSION "(error|critical): "
		TIMEOUT 180
		ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_SOURCE_DIR}/Tests/lsan.supp"
	)
endfunction()

# Adds a program with tests of a game. Every test case becomes a test of its own in ctest.
# usage: engine_add_game_tests(<name> <game> <library of the game> SOURCES <file>... [PROPERTIES <name> <value>...])
function(engine_add_game_tests target game library)
	cmake_parse_arguments(PARSE_ARGV 3 TESTS "" "" "SOURCES;PROPERTIES")
	add_executable(${target} ${TESTS_SOURCES}
		${CMAKE_SOURCE_DIR}/Tests/src/TestMain.cpp
		${CMAKE_SOURCE_DIR}/Tests/src/TestGraphics.cpp
	)
	target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/Tests/src)
	target_link_libraries(${target} PRIVATE ${library} Doctest)
	target_compile_definitions(${target} PRIVATE ENGINE_TEST_DIRECTORY="${CMAKE_SOURCE_DIR}/Tests")
	engine_target_options(${target})
	include("${CMAKE_SOURCE_DIR}/Engine/vendor/doctest/scripts/cmake/doctest.cmake")
	doctest_discover_tests(${target} TEST_PREFIX "${game} - " PROPERTIES
		TIMEOUT 300
		ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_SOURCE_DIR}/Tests/lsan.supp"
		${TESTS_PROPERTIES}
	)
endfunction()
