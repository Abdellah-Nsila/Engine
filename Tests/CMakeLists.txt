include("${CMAKE_SOURCE_DIR}/Engine/vendor/doctest/scripts/cmake/doctest.cmake")

file(GLOB_RECURSE ENGINE_TEST_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)

# Some rendering tests draw a demo of the Sandbox.
add_executable(EngineTests ${ENGINE_TEST_SOURCES}
	${CMAKE_SOURCE_DIR}/Sandbox/src/Demos/Lighting.cpp
	${CMAKE_SOURCE_DIR}/Sandbox/src/Demos/Materials.cpp
	${CMAKE_SOURCE_DIR}/Sandbox/src/Demos/TexturedCube.cpp
)
target_include_directories(EngineTests PRIVATE src ${CMAKE_SOURCE_DIR}/Sandbox/src)
# GLFW moves the mouse of the headless window.
target_link_libraries(EngineTests PRIVATE Engine::Engine Doctest glfw)
target_compile_definitions(EngineTests PRIVATE
	GLFW_INCLUDE_NONE
	ENGINE_TEST_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}"
)
engine_target_options(EngineTests)

# The editor has its own program, because its tests start the whole editor.
file(GLOB_RECURSE EDITOR_TEST_SOURCES CONFIGURE_DEPENDS editor/*.cpp editor/*.h)
add_executable(EditorTests ${EDITOR_TEST_SOURCES} src/TestMain.cpp src/TestGraphics.cpp)
target_include_directories(EditorTests PRIVATE editor src)
target_link_libraries(EditorTests PRIVATE EditorParts Doctest glfw)
target_compile_definitions(EditorTests PRIVATE
	GLFW_INCLUDE_NONE
	ENGINE_TEST_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}"
)
engine_target_options(EditorTests)
doctest_discover_tests(EditorTests
	TEST_PREFIX "Editor - "
	PROPERTIES TIMEOUT 180 ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp"
)

doctest_discover_tests(EngineTests
	PROPERTIES TIMEOUT 180 ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp"
)
