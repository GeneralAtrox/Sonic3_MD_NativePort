cmake_minimum_required(VERSION 3.24)
project(Sonic3Native LANGUAGES C CXX)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use an x64 MSVC developer prompt and Ninja")
endif()
cmake_path(IS_PREFIX CMAKE_SOURCE_DIR "${CMAKE_BINARY_DIR}" NORMALIZE in_tree)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR OR (in_tree AND NOT CMAKE_BINARY_DIR MATCHES "/build[^/]*$"))
    message(FATAL_ERROR "Use -B build or a build directory outside the checkout")
endif()
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(ROMS "" CACHE PATH "Directory containing your own cartridge dumps")
set(REGIONS "USA" CACHE STRING "Semicolon-separated regions (Europe, USA, Japan)")
set(SDL3_ROOT "" CACHE PATH "Prefix containing include/SDL3, lib/SDL3.lib and bin/SDL3.dll")
set(CHIPS "" CACHE PATH "Directory containing chips/z80.h, ending in chips")
set(YM "" CACHE PATH "Directory containing ymfm_opn.cpp, ending in src")

# Download only missing dependencies. Never configure the upstream projects.
set(deps "${CMAKE_BINARY_DIR}/_deps")
function(fetch_zip name url digest folder)
    set(archive "${deps}/${name}.zip")
    if(NOT EXISTS "${deps}/${folder}/.ready-${digest}")
        message(STATUS "Downloading and checking ${name}")
        file(MAKE_DIRECTORY "${deps}")
        file(DOWNLOAD "${url}" "${archive}" EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON)
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${deps}")
        file(TOUCH "${deps}/${folder}/.ready-${digest}")
    endif()
endfunction()

if(NOT CHIPS)
    set(rev 7ef8776f637a6424ac615da64de6b968b06de791)
    fetch_zip(chips "https://codeload.github.com/floooh/chips/zip/${rev}"
        c69bba7ee1ca3e2ebc82fe99d748f4c2a5389cc0a259b408ae3a6edb992dca3e "chips-${rev}")
    set(CHIPS "${deps}/chips-${rev}/chips")
endif()
if(NOT YM)
    set(rev 7c14828549bcfc0fde5347aa32518eb25386d68b)
    fetch_zip(ymfm "https://codeload.github.com/aaronsgiles/ymfm/zip/${rev}"
        d042ca6cc9885f6f208379ab639d91346b228553ee8e8b2b7ef7d58995ac0c08 "ymfm-${rev}")
    set(YM "${deps}/ymfm-${rev}/src")
endif()
if(NOT SDL3_ROOT)
    set(version 3.4.14)
    fetch_zip(SDL3 "https://github.com/libsdl-org/SDL/releases/download/release-${version}/SDL3-devel-${version}-VC.zip"
        2fe279e70d426e9c644b625acb3083eb3cfb263a92f2c5718aff18d24a8b6e96 "SDL3-${version}")
    set(SDL3_ROOT "${deps}/SDL3-${version}")
    # Match the layout used by existing manual installations.
    file(MAKE_DIRECTORY "${SDL3_ROOT}/bin")
    file(COPY_FILE "${SDL3_ROOT}/lib/x64/SDL3.lib" "${SDL3_ROOT}/lib/SDL3.lib" ONLY_IF_DIFFERENT)
    file(COPY_FILE "${SDL3_ROOT}/lib/x64/SDL3.dll" "${SDL3_ROOT}/bin/SDL3.dll" ONLY_IF_DIFFERENT)
endif()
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
