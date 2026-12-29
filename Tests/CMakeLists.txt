include("${CMAKE_SOURCE_DIR}/Engine/vendor/doctest/scripts/cmake/doctest.cmake")

file(GLOB_RECURSE ENGINE_TEST_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)

add_executable(EngineTests ${ENGINE_TEST_SOURCES})
target_include_directories(EngineTests PRIVATE src)
target_link_libraries(EngineTests PRIVATE Engine::Engine Doctest)
engine_target_options(EngineTests)

doctest_discover_tests(EngineTests
	PROPERTIES ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp"
)
