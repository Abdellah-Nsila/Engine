# Third-party libraries. See docs/DEPENDENCIES.md for versions, licenses and reasons.
# Their warnings are silenced and their headers are treated as system headers.

add_compile_options(-w)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	# We rarely step into third-party code, but we always need it to be fast.
	set(CMAKE_C_FLAGS_DEBUG "-O2 -g1")
	set(CMAKE_CXX_FLAGS_DEBUG "-O2 -g1")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/GLFW/CMakeLists.txt")
	message(FATAL_ERROR "Submodules are missing. Run: git submodule update --init --recursive")
endif()

# --- GLFW: window and input ---------------------------------------------------
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(GLFW EXCLUDE_FROM_ALL SYSTEM)

# --- Glad: OpenGL 4.6 core loader ---------------------------------------------
add_library(Glad STATIC Glad/src/glad.c)
target_include_directories(Glad SYSTEM PUBLIC Glad/include)
target_link_libraries(Glad PRIVATE ${CMAKE_DL_LIBS})

# --- GLM: math ----------------------------------------------------------------
add_library(Glm INTERFACE)
target_include_directories(Glm SYSTEM INTERFACE glm)
target_compile_definitions(Glm INTERFACE
	GLM_FORCE_DEPTH_ZERO_TO_ONE	# reverse-Z needs a depth range of 0 to 1
	GLM_ENABLE_EXPERIMENTAL
)

# --- spdlog: logging ----------------------------------------------------------
add_subdirectory(spdlog EXCLUDE_FROM_ALL SYSTEM)

# --- Dear ImGui: editor and debug UI, with the official backends --------------
add_library(ImGui STATIC
	imgui/imgui.cpp
	imgui/imgui_demo.cpp
	imgui/imgui_draw.cpp
	imgui/imgui_tables.cpp
	imgui/imgui_widgets.cpp
	imgui/misc/cpp/imgui_stdlib.cpp
	imgui/backends/imgui_impl_glfw.cpp
	imgui/backends/imgui_impl_opengl3.cpp
)
target_include_directories(ImGui SYSTEM PUBLIC imgui imgui/backends imgui/misc/cpp)
target_compile_definitions(ImGui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(ImGui PRIVATE glfw ${CMAKE_DL_LIBS})
if(ENGINE_BUILD_TESTS)
	# Tests find buttons by their name. ImGui calls our functions for that.
	target_compile_definitions(ImGui PUBLIC IMGUI_ENABLE_TEST_ENGINE)
	target_sources(ImGui PRIVATE ../src/Engine/ImGui/ImGuiItems.cpp)
	target_include_directories(ImGui PRIVATE ../src)
	target_link_libraries(ImGui PRIVATE Glm)
endif()

# --- ImGuizmo: arrows and rings that move things in the editor ------------------
add_library(ImGuizmo STATIC EXCLUDE_FROM_ALL ImGuizmo/src/ImGuizmo.cpp)
target_include_directories(ImGuizmo SYSTEM PUBLIC ImGuizmo/src)
target_link_libraries(ImGuizmo PUBLIC ImGui)

# --- stb: image files and fonts -------------------------------------------------
# These are single-header libraries, so we generate the source file that compiles them.
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/stb.c" CONTENT [[
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_image.h>
#include <stb_image_write.h>
#include <stb_truetype.h>
]])
add_library(Stb STATIC "${CMAKE_CURRENT_BINARY_DIR}/stb.c")
target_include_directories(Stb SYSTEM PUBLIC stb)

# --- EnTT: entities and components ------------------------------------------------
add_library(EnTT INTERFACE)
target_include_directories(EnTT SYSTEM INTERFACE entt/src)
target_compile_definitions(EnTT INTERFACE ENTT_NO_ETO)	# components without values are normal objects too

# --- yaml-cpp: scene files and settings -------------------------------------------
set(YAML_CPP_BUILD_CONTRIB OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_INSTALL OFF CACHE BOOL "" FORCE)
set(YAML_CPP_FORMAT_SOURCE OFF CACHE BOOL "" FORCE)
add_subdirectory(yaml-cpp EXCLUDE_FROM_ALL SYSTEM)

# --- fastgltf: models from Blender (.glb) -------------------------------------------
# It downloads simdjson and simdutf, one source file each, and checks them with a fixed hash.
set(FASTGLTF_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
# Always these versions, never one that is installed on this computer.
set(CMAKE_DISABLE_FIND_PACKAGE_simdjson ON)
set(CMAKE_DISABLE_FIND_PACKAGE_simdutf ON)
add_subdirectory(fastgltf EXCLUDE_FROM_ALL SYSTEM)

# --- Jolt Physics: 3D physics ---------------------------------------------------------
foreach(OPTION OVERRIDE_CXX_FLAGS GENERATE_DEBUG_SYMBOLS INTERPROCEDURAL_OPTIMIZATION FLOATING_POINT_EXCEPTIONS_ENABLED
		ENABLE_ALL_WARNINGS DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE ENABLE_OBJECT_STREAM
		ENABLE_INSTALL JPH_USE_DX12 JPH_USE_VK JPH_USE_MTL JPH_USE_CPU_COMPUTE)
	set(${OPTION} OFF CACHE BOOL "" FORCE)
endforeach()
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)	# or our classes that derive from it do not link
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
	set(USE_ASSERTS ON CACHE BOOL "" FORCE)
endif()
add_subdirectory(JoltPhysics/Build EXCLUDE_FROM_ALL SYSTEM)

# --- Box2D: 2D physics ------------------------------------------------------------------
foreach(OPTION BOX2D_SAMPLES BOX2D_BENCHMARKS BOX2D_DOCS BOX2D_UNIT_TESTS BOX2D_PROFILE BOX2D_VALIDATE)
	set(${OPTION} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(box2d EXCLUDE_FROM_ALL SYSTEM)

# --- miniaudio: sound, also in 3D ---------------------------------------------------------
# Another single-header library. It needs stb_vorbis around it to read .ogg files. We only play
# sounds, and AssetManager loads the files, so the other parts stay out.
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/miniaudio.c" CONTENT [[
#define STB_VORBIS_HEADER_ONLY
#include <extras/stb_vorbis.c>
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#undef STB_VORBIS_HEADER_ONLY
#include <extras/stb_vorbis.c>
]])
add_library(Miniaudio STATIC "${CMAKE_CURRENT_BINARY_DIR}/miniaudio.c")
target_include_directories(Miniaudio SYSTEM PUBLIC miniaudio)
target_compile_definitions(Miniaudio PUBLIC MA_NO_ENCODING MA_NO_GENERATION MA_NO_RESOURCE_MANAGER)
find_package(Threads REQUIRED)
target_link_libraries(Miniaudio PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)

# --- Tracy: profiler ------------------------------------------------------------
if(ENGINE_PROFILE)
	add_library(Tracy STATIC tracy/public/TracyClient.cpp)
	target_include_directories(Tracy SYSTEM PUBLIC tracy/public)
	target_compile_definitions(Tracy PUBLIC
		TRACY_ENABLE
		TRACY_ON_DEMAND			# record nothing until the profiler connects
		TRACY_ONLY_LOCALHOST	# do not open a port to the network
		TRACY_NO_BROADCAST
		TRACY_NO_SYSTEM_TRACING	# needs root
		TRACY_NO_CRASH_HANDLER
		TRACY_NO_VSYNC_CAPTURE
	)
	find_package(Threads REQUIRED)
	target_link_libraries(Tracy PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
endif()

# --- doctest: tests -----------------------------------------------------------
if(ENGINE_BUILD_TESTS)
	add_library(Doctest INTERFACE)
	target_include_directories(Doctest SYSTEM INTERFACE doctest)
endif()
