file(GLOB_RECURSE SANDBOX_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
engine_add_app(Sandbox ${SANDBOX_SOURCES})
target_include_directories(Sandbox PRIVATE src)

foreach(demo IN ITEMS cube sprites materials lighting night windmills entities sounds particles)
	engine_test_app(Sandbox ${demo} --demo ${demo})
endforeach()
