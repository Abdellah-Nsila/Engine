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
