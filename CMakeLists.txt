cmake_minimum_required(VERSION 3.24)
project(Sonic3Native LANGUAGES C CXX)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use an x64 MSVC developer prompt and Ninja")
endif()
cmake_path(IS_PREFIX CMAKE_SOURCE_DIR "${CMAKE_BINARY_DIR}" NORMALIZE in_tree)
if(in_tree)
    message(FATAL_ERROR "Keep private build products outside the checkout")
endif()
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
find_package(Git REQUIRED)
set(ROMS "" CACHE PATH "Directory containing your own cartridge dumps")
set(REGIONS "USA" CACHE STRING "Semicolon-separated regions (Europe, USA, Japan)")
set(SDL3_ROOT "" CACHE PATH "Prefix containing include/SDL3, lib/SDL3.lib and bin/SDL3.dll")
set(CHIPS "" CACHE PATH "Directory containing chips/z80.h, ending in chips")
set(YM "" CACHE PATH "Directory containing ymfm_opn.cpp, ending in src")
foreach(file IN ITEMS "${CHIPS}/z80.h" "${YM}/ymfm_opn.cpp" "${SDL3_ROOT}/include/SDL3/SDL.h"
                      "${SDL3_ROOT}/lib/SDL3.lib" "${SDL3_ROOT}/bin/SDL3.dll")
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "Missing dependency ${file}. See README.md")
    endif()
endforeach()
set(kit "${CMAKE_SOURCE_DIR}/targets/genesis_m68k")
set(runtime "${CMAKE_BINARY_DIR}/runtime")
# Keep clock_table.exe, generated blocks and compiler intermediates out of runtime.
add_custom_target(sonic3 ALL
    COMMAND "${CMAKE_COMMAND}" -E env "CHIPS=${CHIPS}" "YM=${YM}"
            "${Python3_EXECUTABLE}" -B "${kit}/build_host.py" --sdl "${SDL3_ROOT}" --roms "${ROMS}" ${REGIONS}
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    USES_TERMINAL VERBATIM)
add_custom_command(TARGET sonic3 POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${runtime}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different SDL3.dll manifest.json "${runtime}"
    VERBATIM)
foreach(region IN LISTS REGIONS)
    if(NOT region MATCHES "^(Europe|USA|Japan)$" OR NOT EXISTS "${ROMS}/${region}.md")
        message(FATAL_ERROR "Check REGIONS and ROMS. Missing or unsupported ${region}.md")
    endif()
    add_custom_command(TARGET sonic3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${region}play.exe" "${runtime}"
        VERBATIM)
endforeach()
enable_testing()
add_test(NAME identity COMMAND "${Python3_EXECUTABLE}" -B "${kit}/verify_installed.py" "${runtime}" --roms "${ROMS}")
add_test(NAME smoke COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_SOURCE_DIR}/tools/smoke.py" "${runtime}" "${ROMS}")
