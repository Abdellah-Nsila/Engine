# Everything except the start of the program is a library, so tests and the editor can use it.
file(GLOB_RECURSE WICKLING_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER WICKLING_SOURCES EXCLUDE REGEX "WicklingApp.cpp$")
add_library(WicklingParts STATIC ${WICKLING_SOURCES})
target_include_directories(WicklingParts PUBLIC src)
target_link_libraries(WicklingParts PUBLIC Engine::Engine)
engine_target_options(WicklingParts)

engine_add_app(Wickling src/WicklingApp.cpp)
target_link_libraries(Wickling PRIVATE WicklingParts)
engine_test_app(Wickling "menu" --page keyboard)
engine_test_app(Wickling "garden" --room garden --script "right:3,strike:0.2" --skip 3)
engine_test_app(Wickling "queen" --room throne --place 15,3 --everything --script "right:1,cast:0.1" --skip 6)

if(ENGINE_BUILD_TESTS)
	file(GLOB WICKLING_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
	engine_add_game_tests(WicklingTests "Wickling" WicklingParts SOURCES ${WICKLING_TEST_SOURCES})
endif()
