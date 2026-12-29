add_subdirectory(vendor)

file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)

add_library(Engine STATIC ${ENGINE_SOURCES})
add_library(Engine::Engine ALIAS Engine)

target_include_directories(Engine PUBLIC src)
target_precompile_headers(Engine PRIVATE src/enginepch.h)

target_link_libraries(Engine
	PUBLIC
		Glm
		spdlog::spdlog
		ImGui
	PRIVATE
		glfw
		Glad
)

target_compile_definitions(Engine
	PUBLIC
		$<$<PLATFORM_ID:Linux>:ENGINE_PLATFORM_LINUX>
		$<$<CONFIG:Debug>:ENGINE_DEBUG ENGINE_ENABLE_ASSERTS>
		$<$<AND:$<CONFIG:Release>,$<NOT:$<BOOL:${ENGINE_DIST}>>>:ENGINE_RELEASE>
		$<$<BOOL:${ENGINE_DIST}>:ENGINE_DIST>
	PRIVATE
		GLFW_INCLUDE_NONE
)

engine_target_options(Engine)
