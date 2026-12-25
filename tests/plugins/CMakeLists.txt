# [Plugins] Added start: tests for the plugin system, which use a fake game.
# Build and run them with: cmake --build build --target plugin-tests && ctest --test-dir build -R plugins
add_library (plugin-tests-library MODULE EXCLUDE_FROM_ALL "${CMAKE_SOURCE_DIR}/plugins/native-example/plugin.cpp")
target_include_directories (plugin-tests-library PRIVATE "${CMAKE_SOURCE_DIR}/BunnymodXT/plugins")

add_executable (plugin-tests EXCLUDE_FROM_ALL
	main.cpp
	"${CMAKE_SOURCE_DIR}/BunnymodXT/plugins/hook_points.cpp"
	"${CMAKE_SOURCE_DIR}/BunnymodXT/plugins/manager.cpp"
	"${CMAKE_SOURCE_DIR}/BunnymodXT/plugins/native_plugin.cpp"
	"${CMAKE_SOURCE_DIR}/BunnymodXT/plugins/plugin.cpp"
	"${CMAKE_SOURCE_DIR}/BunnymodXT/plugins/script_plugin.cpp")
target_compile_definitions (plugin-tests PRIVATE
	PLUGINS_FOLDER="${CMAKE_SOURCE_DIR}/plugins"
	NATIVE_LIBRARY="$<TARGET_FILE:plugin-tests-library>")
set_target_properties (plugin-tests plugin-tests-library PROPERTIES
	CXX_STANDARD 17
	CXX_STANDARD_REQUIRED ON)
target_link_libraries (plugin-tests hltas-cpp hlstrafe Luau.Compiler Luau.VM)
if (NOT MSVC)
	target_link_libraries (plugin-tests dl)
endif ()
add_dependencies (plugin-tests plugin-tests-library)
add_test (NAME plugins COMMAND plugin-tests)
# [Plugins] Added end.
