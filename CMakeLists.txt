cmake_minimum_required(VERSION 3.14 FATAL_ERROR)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(NAME Zest)
project(${NAME})

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

# Set C/C++ standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Suppress CRT security warnings on MSVC (for stb and similar libraries)
if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# Add the zest interface library target (for header-only usage)
add_library(zest-interface INTERFACE)
target_include_directories(zest-interface INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Add the zest static library target (compiles to .lib)
add_library(zest STATIC zest.cpp)
target_include_directories(zest PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# --- Optional Slang Integration ---
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ZestSlang.cmake)
if(ZEST_ENABLE_SLANG)
    # Use #ifdef ZEST_ENABLE_SLANG in your code; it is only defined in the configurations Slang is enabled for
    target_compile_definitions(zest-interface INTERFACE $<${ZEST_SLANG_ENABLED_GENEX}:ZEST_ENABLE_SLANG>)
    target_compile_definitions(zest PUBLIC $<${ZEST_SLANG_ENABLED_GENEX}:ZEST_ENABLE_SLANG>)
    if(SLANG_INCLUDE_DIR)
        target_include_directories(zest-interface INTERFACE ${SLANG_INCLUDE_DIR})
        target_include_directories(zest PUBLIC ${SLANG_INCLUDE_DIR})
    endif()
    target_link_libraries(zest-interface INTERFACE ${SLANG_LIBRARY_LINK})
    target_link_libraries(zest PUBLIC ${SLANG_LIBRARY_LINK})
endif()
# --- End Slang Integration ---

# --- Optional D3D12 Integration ---
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ZestD3D12.cmake)
if(ZEST_D3D12_ENABLED)
    # Use #ifdef ZEST_ENABLE_D3D12 in your code
    target_compile_definitions(zest-interface INTERFACE ZEST_ENABLE_D3D12 ZEST_D3D12_SDK_VERSION=${ZEST_D3D12_SDK_VERSION})
    target_compile_definitions(zest PUBLIC ZEST_ENABLE_D3D12 PRIVATE ZEST_D3D12_SDK_VERSION=${ZEST_D3D12_SDK_VERSION})
    # BEFORE so the Agility headers win over the Windows SDK's
    target_include_directories(zest-interface BEFORE INTERFACE ${ZEST_D3D12_INCLUDE_DIR})
    target_include_directories(zest BEFORE PUBLIC ${ZEST_D3D12_INCLUDE_DIR})
    target_link_libraries(zest-interface INTERFACE d3d12 dxgi)
    target_link_libraries(zest PUBLIC d3d12 dxgi)
endif()
# --- End D3D12 Integration ---

# --- Optional Vulkan Integration ---
# Included before ZestMetal.cmake, so Metal knows whether Vulkan supplies shaderc
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ZestVulkan.cmake)
if(ZEST_VULKAN_ENABLED)
    # Use #ifdef ZEST_ENABLE_VULKAN in your code
    target_compile_definitions(zest-interface INTERFACE ZEST_ENABLE_VULKAN ${ZEST_VULKAN_DEFINITIONS})
    target_compile_definitions(zest PUBLIC ZEST_ENABLE_VULKAN ${ZEST_VULKAN_DEFINITIONS})
    target_include_directories(zest-interface INTERFACE ${ZEST_VULKAN_INCLUDE_DIRS})
    target_include_directories(zest PUBLIC ${ZEST_VULKAN_INCLUDE_DIRS})
    target_link_directories(zest-interface INTERFACE ${ZEST_VULKAN_LIBRARY_DIRS})
    target_link_directories(zest PUBLIC ${ZEST_VULKAN_LIBRARY_DIRS})
    target_link_libraries(zest-interface INTERFACE ${ZEST_VULKAN_LIBRARIES})
    target_link_libraries(zest PUBLIC ${ZEST_VULKAN_LIBRARIES})
    if(MSVC)
        target_link_options(zest-interface INTERFACE "/ignore:4099")
        target_link_options(zest PUBLIC "/ignore:4099")
    endif()
    if(WIN32)
        target_compile_definitions(zest-interface INTERFACE VK_USE_PLATFORM_WIN32_KHR)
        target_compile_definitions(zest PUBLIC VK_USE_PLATFORM_WIN32_KHR)
    elseif(APPLE)
        target_compile_definitions(zest-interface INTERFACE VK_USE_PLATFORM_MACOS_MVK)
        target_compile_definitions(zest PUBLIC VK_USE_PLATFORM_MACOS_MVK)
    endif()
endif()
# --- End Vulkan Integration ---

# --- Optional Metal Integration ---
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ZestMetal.cmake)
if(ZEST_METAL_ENABLED)
    # Use #ifdef ZEST_ENABLE_METAL in your code
    target_compile_definitions(zest-interface INTERFACE ZEST_ENABLE_METAL ${ZEST_METAL_DEFINITIONS})
    target_compile_definitions(zest PUBLIC ZEST_ENABLE_METAL ${ZEST_METAL_DEFINITIONS})
    target_include_directories(zest-interface INTERFACE ${ZEST_METAL_SPIRV_CROSS_INCLUDE_DIR} ${ZEST_METAL_SHADERC_INCLUDE_DIR})
    target_include_directories(zest PUBLIC ${ZEST_METAL_SPIRV_CROSS_INCLUDE_DIR} ${ZEST_METAL_SHADERC_INCLUDE_DIR})
    # Frameworks first: Vulkan links QuartzCore too, and CMake links twice any static library between two copies of an item
    target_link_libraries(zest-interface INTERFACE ${ZEST_METAL_FRAMEWORKS} ${ZEST_METAL_SPIRV_CROSS_LIBRARIES} ${ZEST_METAL_SHADERC_LIBRARY})
    target_link_libraries(zest PUBLIC ${ZEST_METAL_FRAMEWORKS} ${ZEST_METAL_SPIRV_CROSS_LIBRARIES} ${ZEST_METAL_SHADERC_LIBRARY})
    zest_metal_implementation_source(zest ${CMAKE_CURRENT_SOURCE_DIR}/zest.cpp)
endif()
# --- End Metal Integration ---

if(NOT ZEST_VULKAN_ENABLED AND NOT ZEST_D3D12_ENABLED AND NOT ZEST_METAL_ENABLED)
    message(FATAL_ERROR "Zest has no backend to build. Install the Vulkan SDK (on Linux, your distribution's Vulkan and shaderc packages), or turn on D3D12 on Windows or Metal on Apple.")
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_zest_is_top_level ON)
else()
    set(_zest_is_top_level OFF)
endif()

option(ZEST_BUILD_TESTS "Build the Zest test suite and compile checks" ${_zest_is_top_level})
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/SDL2/CMakeLists.txt")
    option(ZEST_BUILD_EXAMPLES "Build the Zest examples" ${_zest_is_top_level})
else()
    set(ZEST_BUILD_EXAMPLES OFF)
endif()

if(ZEST_BUILD_TESTS OR ZEST_BUILD_EXAMPLES)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ZestSDL2.cmake)
endif()

if(ZEST_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if(ZEST_BUILD_EXAMPLES)
    function(buildExamples)
        foreach(EXAMPLE ${EXAMPLES})
            buildExample(${EXAMPLE})
        endforeach(EXAMPLE)
    endfunction(buildExamples)

    function(buildExtraExamples)
        foreach(EXAMPLE ${EXTRA_EXAMPLES})
            buildExample(${EXAMPLE})
        endforeach(EXAMPLE)
    endfunction(buildExtraExamples)

    add_subdirectory(submodules/freetype)
    if(SDL2_FOUND)
        add_subdirectory(examples/SDL2)
    endif()
endif()
