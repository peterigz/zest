# Zest test suite and C/Objective-C compile checks

# Compiles zest.h as C11 so C regressions fail the build. Never linked.
add_library(zest-c-compile-check OBJECT zest-c-compile-check.c)
set_target_properties(zest-c-compile-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(zest-c-compile-check PRIVATE zest-interface)

# Compiles zest.h with the Metal backend as Objective-C, C11, as the C check above can't include zest_metal.h. Never linked.
if(ZEST_METAL_ENABLED)
	add_library(zest-objc-compile-check OBJECT zest-objc-compile-check.m)
	set_source_files_properties(zest-objc-compile-check.m PROPERTIES LANGUAGE C COMPILE_FLAGS "-x objective-c -fno-objc-arc")
	set_target_properties(zest-objc-compile-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
	target_link_libraries(zest-objc-compile-check PRIVATE zest-interface)
endif()

if(NOT SDL2_FOUND)
	return()
endif()

file(GLOB TEST_SHADERS
	"shaders/glsl/*"
	"shaders/hlsl/*.hlsl"
	"shaders/slang/*.slang"
)
# Zest compiles shaders at run time, so stop Visual Studio compiling the .hlsl files with FXC
set_source_files_properties(${TEST_SHADERS} PROPERTIES VS_TOOL_OVERRIDE "None")
source_group("Shaders" FILES ${TEST_SHADERS})

set(TEST_INCLUDED_SOURCES
	zest-frame-graph-tests.cpp
	zest-frame-graph-stress.cpp
	zest-pipeline-tests.cpp
	zest-resource-management-tests.cpp
	zest-user-tests.cpp
	zest-compute-tests.cpp
	zest-layer-tests.cpp
	zest-device-reset-tests.cpp
	zest-slang-tests.cpp
	zest-d3d12-tests.cpp
	zest-metal-tests.cpp
)
# Included into zest-tests.cpp as a single translation unit; listed here only so IDEs show them
set_source_files_properties(${TEST_INCLUDED_SOURCES} PROPERTIES HEADER_FILE_ONLY TRUE)

add_executable(zest-tests
	zest-tests.cpp
	zest-tests.h
	${TEST_INCLUDED_SOURCES}
	${TEST_SHADERS}
)

target_include_directories(zest-tests PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PROJECT_SOURCE_DIR}/implementations
	${SDL2_INCLUDE_DIRS}
)
if(ZEST_D3D12_ENABLED)
	target_include_directories(zest-tests PRIVATE ${ZEST_D3D12_DXC_INCLUDE_DIR})
endif()

target_link_libraries(zest-tests zest-interface ${SDL2_LIBRARIES})
zest_ignore_sdl2main_crt(zest-tests)
zest_copy_d3d12_runtime(zest-tests)
zest_copy_sdl2_runtime(zest-tests)
zest_copy_slang_runtime(zest-tests)
zest_metal_implementation_source(zest-tests ${CMAKE_CURRENT_SOURCE_DIR}/zest-tests.cpp)

set_target_properties(zest-tests PROPERTIES
	VS_DEBUGGER_WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
	XCODE_GENERATE_SCHEME TRUE
	XCODE_SCHEME_WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)
