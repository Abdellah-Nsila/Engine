# Everything except the start of the program is a library, so tests and the editor can use it.
file(GLOB_RECURSE CARBALL_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER CARBALL_SOURCES EXCLUDE REGEX "CarBallApp.cpp$")
add_library(CarBallParts STATIC ${CARBALL_SOURCES})
target_include_directories(CarBallParts PUBLIC src)
target_link_libraries(CarBallParts PUBLIC Engine::Engine)
engine_target_options(CarBallParts)

engine_add_app(CarBall src/CarBallApp.cpp)
target_link_libraries(CarBall PRIVATE CarBallParts)
engine_test_app(CarBall "menu" --page settings)
engine_test_app(CarBall "match" --play match --team-size 3 --autopilot --skip 4)
engine_test_app(CarBall "split screen" --play split --autopilot --skip 4)
engine_test_app(CarBall "practice" --play practice)

if(ENGINE_BUILD_TESTS)
	file(GLOB CARBALL_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
	list(FILTER CARBALL_TEST_SOURCES EXCLUDE REGEX "BotTests.cpp$")
	engine_add_game_tests(CarBallTests "CarBall" CarBallParts SOURCES ${CARBALL_TEST_SOURCES})
	# Whole matches of bots. In the asan build, they do not look for pointers to variables of functions that have
	# returned, which makes them five times slower. The other tests do that, with the same code.
	engine_add_game_tests(CarBallBotTests "CarBall" CarBallParts SOURCES tests/BotTests.cpp
		PROPERTIES ENVIRONMENT_MODIFICATION "ASAN_OPTIONS=set:detect_stack_use_after_return=0"
	)
endif()
