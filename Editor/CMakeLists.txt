# Everything except the start of the program is a library, so the tests can use it.
file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER EDITOR_SOURCES EXCLUDE REGEX "EditorApp.cpp$")
add_library(EditorParts STATIC ${EDITOR_SOURCES})
target_include_directories(EditorParts PUBLIC src)
target_link_libraries(EditorParts PUBLIC Engine::Engine ImGuizmo)
engine_target_options(EditorParts)

engine_add_app(Editor src/EditorApp.cpp)
target_link_libraries(Editor PRIVATE EditorParts)
engine_test_app(Editor start)
