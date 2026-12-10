# SDL2 discovery and Windows VC package fallback, plus helper functions for targets that link SDL2.
# Variables are set in the including scope on every include, the functions only on the first.

get_property(_zest_sdl2_included GLOBAL PROPERTY ZEST_SDL2_MODULE_INCLUDED)
set_property(GLOBAL PROPERTY ZEST_SDL2_MODULE_INCLUDED TRUE)

# On Windows, the Vulkan SDK includes SDL2, and without it SDL2's VC package is downloaded. On macOS/Linux, install via package manager.
if(WIN32 AND DEFINED ENV{VULKAN_SDK})
    list(APPEND CMAKE_PREFIX_PATH "$ENV{VULKAN_SDK}/cmake")
endif()

find_package(SDL2 QUIET)

set(ZEST_SDL2_DOWNLOADED FALSE)
if(WIN32)
    if(NOT DEFINED ZEST_SDL2_VERSION)
        set(ZEST_SDL2_VERSION "2.32.10" CACHE STRING "SDL2 version downloaded on Windows when CMake can't find SDL2")
    endif()
    # SHA256 of SDL2-devel-<version>-VC.zip, which GitHub publishes with the release. Set it yourself when you change the version.
    if(NOT DEFINED ZEST_SDL2_SHA256 AND ZEST_SDL2_VERSION STREQUAL "2.32.10")
        set(ZEST_SDL2_SHA256 "af347939395a58b365846aaea27391e69f9ec9d4dd650d6ac40802159b418a6e")
    endif()

    set(_zest_sdl2_package_dir "${CMAKE_BINARY_DIR}/_deps/SDL2-${ZEST_SDL2_VERSION}")
    if(NOT SDL2_FOUND)
        set(_zest_sdl2_package_file "${CMAKE_BINARY_DIR}/_deps/SDL2-devel-${ZEST_SDL2_VERSION}-VC.zip")
        set(_zest_sdl2_failure "")
        if(NOT EXISTS "${_zest_sdl2_package_dir}/cmake/sdl2-config.cmake")
            if(NOT ZEST_SDL2_SHA256)
                set(_zest_sdl2_failure "set ZEST_SDL2_SHA256 to the SHA256 of SDL2-devel-${ZEST_SDL2_VERSION}-VC.zip to download it")
            else()
                message(STATUS "Downloading SDL2 ${ZEST_SDL2_VERSION}")
                # The hash is checked below rather than with EXPECTED_HASH, which would stop the configure
                file(DOWNLOAD
                    "https://github.com/libsdl-org/SDL/releases/download/release-${ZEST_SDL2_VERSION}/SDL2-devel-${ZEST_SDL2_VERSION}-VC.zip"
                    "${_zest_sdl2_package_file}"
                    STATUS _zest_sdl2_download_status
                    TLS_VERIFY ON
                )
                list(GET _zest_sdl2_download_status 0 _zest_sdl2_download_code)
                if(NOT _zest_sdl2_download_code EQUAL 0)
                    set(_zest_sdl2_failure "the download failed with ${_zest_sdl2_download_status}")
                else()
                    file(SHA256 "${_zest_sdl2_package_file}" _zest_sdl2_hash)
                    string(TOLOWER "${ZEST_SDL2_SHA256}" _zest_sdl2_expected_hash)
                    if(NOT _zest_sdl2_hash STREQUAL _zest_sdl2_expected_hash)
                        set(_zest_sdl2_failure "its SHA256 is ${_zest_sdl2_hash}, not ZEST_SDL2_SHA256's ${_zest_sdl2_expected_hash}")
                    else()
                        execute_process(
                            COMMAND ${CMAKE_COMMAND} -E tar xf "${_zest_sdl2_package_file}"
                            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/_deps"
                            RESULT_VARIABLE _zest_sdl2_extract_result
                        )
                        if(NOT _zest_sdl2_extract_result EQUAL 0)
                            set(_zest_sdl2_failure "couldn't extract ${_zest_sdl2_package_file}: ${_zest_sdl2_extract_result}")
                        endif()
                    endif()
                endif()
            endif()
        endif()
        if(NOT _zest_sdl2_failure)
            find_package(SDL2 CONFIG QUIET PATHS "${_zest_sdl2_package_dir}/cmake" NO_DEFAULT_PATH)
            if(NOT SDL2_FOUND)
                set(_zest_sdl2_failure "the package has no build for this architecture")
            endif()
        endif()
        if(_zest_sdl2_failure)
            file(REMOVE "${_zest_sdl2_package_file}")
            message(WARNING "Couldn't get SDL2 ${ZEST_SDL2_VERSION}: ${_zest_sdl2_failure}. Install the Vulkan SDK with SDL2, or set SDL2_DIR to an SDL2 install.")
        endif()
    endif()
    # A reconfigure finds the download through the cached SDL2_DIR
    if(SDL2_FOUND AND SDL2_DIR STREQUAL "${_zest_sdl2_package_dir}/cmake")
        set(ZEST_SDL2_DOWNLOADED TRUE)
        message(STATUS "Using the downloaded SDL2 ${ZEST_SDL2_VERSION}: ${_zest_sdl2_package_dir}")
    endif()
endif()

if(NOT SDL2_FOUND)
    message(STATUS "SDL2 not found. Targets that need SDL2 will be skipped.")
    message(STATUS "Hint: On Windows, select SDL when installing Vulkan SDK, or see why the SDL2 download failed above. On macOS: brew install sdl2. On Linux: apt install libsdl2-dev")
endif()

set_property(GLOBAL PROPERTY ZEST_SDL2_DOWNLOADED_PROP "${ZEST_SDL2_DOWNLOADED}")

if(NOT _zest_sdl2_included)
    # The SDK's SDL2main.lib is built against the release CRT, which conflicts with the debug CRT (LNK4098), and comes without its PDB (LNK4099)
    function(zest_ignore_sdl2main_crt TARGET_NAME)
        if(MSVC AND "SDL2::SDL2main" IN_LIST SDL2_LIBRARIES)
            target_link_options(${TARGET_NAME} PRIVATE $<$<CONFIG:Debug>:/NODEFAULTLIB:MSVCRT> /ignore:4099)
        endif()
    endfunction()

    # Nothing puts the downloaded SDL2.dll on PATH, so it's copied beside the target, as the D3D12 runtime is
    function(zest_copy_sdl2_runtime TARGET_NAME)
        get_property(_zest_sdl2_downloaded GLOBAL PROPERTY ZEST_SDL2_DOWNLOADED_PROP)
        if(NOT _zest_sdl2_downloaded)
            return()
        endif()
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:${TARGET_NAME}>"
            VERBATIM
        )
    endfunction()
endif()
