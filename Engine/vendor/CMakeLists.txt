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

# --- doctest: tests -----------------------------------------------------------
if(ENGINE_BUILD_TESTS)
	add_library(Doctest INTERFACE)
	target_include_directories(Doctest SYSTEM INTERFACE doctest)
endif()
