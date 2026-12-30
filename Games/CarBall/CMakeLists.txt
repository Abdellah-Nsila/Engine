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
	file(GLOB_RECURSE CARBALL_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
	add_executable(CarBallTests ${CARBALL_TEST_SOURCES}
		${CMAKE_SOURCE_DIR}/Tests/src/TestMain.cpp
		${CMAKE_SOURCE_DIR}/Tests/src/TestGraphics.cpp
	)
	target_include_directories(CarBallTests PRIVATE ${CMAKE_SOURCE_DIR}/Tests/src)
	target_link_libraries(CarBallTests PRIVATE CarBallParts Doctest)
	target_compile_definitions(CarBallTests PRIVATE ENGINE_TEST_DIRECTORY="${CMAKE_SOURCE_DIR}/Tests")
	engine_target_options(CarBallTests)
	include("${CMAKE_SOURCE_DIR}/Engine/vendor/doctest/scripts/cmake/doctest.cmake")
	doctest_discover_tests(CarBallTests
		TEST_PREFIX "CarBall - "
		PROPERTIES TIMEOUT 60 ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_SOURCE_DIR}/Tests/lsan.supp"
	)
endif()
