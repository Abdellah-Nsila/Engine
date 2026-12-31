add_subdirectory(vendor)

file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
# The ImGui target contains this one, see vendor/CMakeLists.txt.
list(FILTER ENGINE_SOURCES EXCLUDE REGEX "ImGuiItems.cpp$")

add_library(Engine STATIC ${ENGINE_SOURCES})
add_library(Engine::Engine ALIAS Engine)

target_include_directories(Engine PUBLIC src)
target_precompile_headers(Engine PRIVATE src/enginepch.h)

target_link_libraries(Engine
	PUBLIC
		EnTT
		Glm
		ImGui
		$<$<BOOL:${ENGINE_PROFILE}>:Tracy>
	PRIVATE
		spdlog::spdlog
		glfw
		Glad
		Stb
		Jolt
		box2d::box2d
		Miniaudio
		fastgltf::fastgltf
		fastgltf::simdjson
		yaml-cpp::yaml-cpp
)

target_compile_definitions(Engine
	PUBLIC
		$<$<PLATFORM_ID:Linux>:ENGINE_PLATFORM_LINUX>
		$<$<CONFIG:Debug>:ENGINE_DEBUG ENGINE_ENABLE_ASSERTS>
		$<$<AND:$<CONFIG:Release>,$<NOT:$<BOOL:${ENGINE_DIST}>>>:ENGINE_RELEASE>
		$<$<BOOL:${ENGINE_DIST}>:ENGINE_DIST>
		$<$<BOOL:${ENGINE_PROFILE}>:ENGINE_PROFILE>
	PRIVATE
		GLFW_INCLUDE_NONE
		# Programs for other people read the assets next to the executable instead.
		$<$<NOT:$<BOOL:${ENGINE_DIST}>>:ENGINE_ASSET_DIRECTORY="${CMAKE_SOURCE_DIR}/assets">
)

engine_target_options(Engine)
