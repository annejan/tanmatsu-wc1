# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# What is built of the unchanged wc1-re (wc1-re/, a submodule), for the badge
# (CMakeLists.txt) and for a PC (host/CMakeLists.txt). Some files are copied
# into the build folder with a change; the submodules stay as they are.

set(WC_BASE ${CMAKE_CURRENT_LIST_DIR})
set(WC_ENGINE ${WC_BASE}/wc1-re)
set(WC_SRC ${WC_ENGINE}/src)
set(WC_SDL ${WC_BASE}/SDL)
set(WC_DBOPL ${WC_BASE}/../dbopl)

foreach(file ${WC_SRC}/main.c ${WC_ENGINE}/sdl2-re/src/sync.c ${WC_SDL}/src/file/SDL_rwops.c)
    if(NOT EXISTS ${file})
        message(FATAL_ERROR "${file} is missing. Run: make submodules")
    endif()
endforeach()

# The game itself. raster.asm and the memory manager of the original program
# are not built: the SDL port has them in C.
file(GLOB WC_SRCS ${WC_SRC}/*.c ${WC_SRC}/*.cpp ${WC_SRC}/ix/*.cpp
    ${WC_SRC}/port/audio/*.c ${WC_SRC}/port/audio/*.cpp
    ${WC_SRC}/port/game/*.c ${WC_SRC}/port/graphics/*.c ${WC_SRC}/port/input/*.c
    ${WC_SRC}/port/platform/*.c)
list(APPEND WC_SRCS ${WC_SRC}/port/net/none.c)
foreach(name audio devices keys sync viewport)
    list(APPEND WC_SRCS ${WC_ENGINE}/sdl2-re/src/${name}.c)
endforeach()
# Left out: the MT-32, OpenGL, text at twice the resolution, screenshots, and
# Super Wing Commander (src/port/swc). port/wc_stubs.c has what the rest
# calls. port/wc_video.c is in the place of the port's video.c, and
# port/wc_files.c in the place of compat.c. mathfp.c and lzo1x.cpp: the
# changed copies below.
list(FILTER WC_SRCS EXCLUDE REGEX
    "/(mt32|gl_renderer|hires_hud|screenshot|port/graphics/video|compat|mathfp|lzo1x)\\.(c|cpp)$")

# Replaces text in a copy of an engine file, and stops when the text is not
# there: an update of the engine must not lose a change without a word.
function(wc_change file old new)
    file(READ ${file} text)
    string(FIND "${text}" "${old}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "Not found in ${file}: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" text "${text}")
    file(WRITE ${file} "${text}")
endfunction()

# wc_make_changed_sources(<folder>): sets WC_CHANGED_SRCS.
function(wc_make_changed_sources folder)
    file(MAKE_DIRECTORY ${folder}/new)
    set(names mathfp.c)
    foreach(name ${names})
        configure_file(${WC_SRC}/${name} ${folder}/new/${name} COPYONLY)
        execute_process(COMMAND ${CMAKE_COMMAND} -E copy ${WC_SRC}/${name} ${folder}/new/${name})
    endforeach()

    # The P4 has no double precision unit, and a frame in space makes some 400
    # of these products. The result is the same to the bit for every input
    # that fits (host/mathfp_test.c).
    wc_change(${folder}/new/mathfp.c "    double leftValue = left * (1.0 / 256.0);
    double rightValue = right * (1.0 / 256.0);

    return (leftValue * rightValue * 256.0);" "    return (long)((int64_t)left * right / 256);")
    wc_change(${folder}/new/mathfp.c "numeratorValue = (numerator * (1.0 / 256.0));"
        "numeratorValue = (float)numerator * (1.0f / 256.0f);")
    wc_change(${folder}/new/mathfp.c "denominatorValue = (denominator * (1.0 / 256.0));"
        "denominatorValue = (float)denominator * (1.0f / 256.0f);")
    wc_change(${folder}/new/mathfp.c "return (numeratorValue / denominatorValue * 256.0);"
        "return (long)(numeratorValue / denominatorValue * 256.0f);")

    # Only a real change touches the file that the compiler reads.
    foreach(name ${names})
        execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different ${folder}/new/${name} ${folder}/${name})
    endforeach()
    set(WC_CHANGED_SRCS ${folder}/mathfp.c PARENT_SCOPE)
endfunction()

# SDL 2.32.10: its headers with our SDL_config.h, and the parts of it that do
# not touch the machine. port/wc_sdl.c is the rest.
function(wc_make_sdl_headers folder)
    file(MAKE_DIRECTORY ${folder})
    file(GLOB headers ${WC_SDL}/include/*.h)
    foreach(header ${headers})
        get_filename_component(name ${header} NAME)
        if(NOT name STREQUAL "SDL_config.h")
            configure_file(${header} ${folder}/${name} COPYONLY)
        endif()
    endforeach()
    configure_file(${WC_BASE}/port/SDL_config_tanmatsu.h ${folder}/SDL_config.h COPYONLY)
endfunction()

set(WC_SDL_SRCS
    ${WC_SDL}/src/SDL_hints.c
    ${WC_SDL}/src/atomic/SDL_atomic.c
    ${WC_SDL}/src/atomic/SDL_spinlock.c
    ${WC_SDL}/src/file/SDL_rwops.c
    ${WC_SDL}/src/stdlib/SDL_crc32.c
    ${WC_SDL}/src/stdlib/SDL_getenv.c
    ${WC_SDL}/src/stdlib/SDL_malloc.c
    ${WC_SDL}/src/stdlib/SDL_stdlib.c
    ${WC_SDL}/src/stdlib/SDL_string.c
)

set(WC_PORT_SRCS
    ${WC_BASE}/port/wc_sdl.c
    ${WC_BASE}/port/wc_script.c
)
# These see the engine's headers and are built as engine files.
set(WC_ENGINE_PORT_SRCS
    ${WC_BASE}/port/wc_video.c
    ${WC_BASE}/port/wc_files.c
    ${WC_BASE}/port/wc_stubs.c
    ${WC_BASE}/port/wc_game.c
)

# wc1-re's own flags (its Makefile), and the headers. port/opl has the
# ymfm_opl.h that originfx.cpp includes: DOSBox's emulator behind ymfm's
# class.
set(WC_INCS ${WC_BASE}/port ${WC_BASE}/port/opl ${WC_ENGINE}/include ${WC_SRC}/port ${WC_ENGINE}/sdl2-re/include
    ${WC_SRC}/ix ${WC_DBOPL})
set(WC_ENGINE_OPTIONS
    -w -DSDL_PORT=1 -DSDL_MAIN_HANDLED -D_GNU_SOURCE
    -include ${WC_BASE}/port/wc_prefix.h
)
set(WC_C_OPTIONS -std=gnu11 -Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-return-mismatch
    -Wno-int-conversion)
set(WC_CXX_OPTIONS -std=gnu++14)
set(WC_SDL_OPTIONS -w -DDYNAPI_NEEDS_DLOPEN -DSDL_ASSERT_LEVEL=0 -I${WC_SDL}/src)

# The game's waits, its clock reads (for the measurement), exit(), and
# the random numbers of a scripted run.
set(WC_WRAPS exit WaitForFrameTick IsFrameTickElapsed ReadPerformanceCounter SdlStartAudio rand srand)

# wc_source_options(<changed folder>): the options of each kind of file.
function(wc_source_options)
    foreach(source ${WC_SRCS} ${WC_CHANGED_SRCS} ${WC_ENGINE_PORT_SRCS})
        set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS ${WC_ENGINE_OPTIONS})
        if(source MATCHES "\\.cpp$" OR source STREQUAL "${WC_SRC}/sound.c")
            set_property(SOURCE ${source} PROPERTY LANGUAGE CXX)
            set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS ${WC_CXX_OPTIONS})
        else()
            set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS ${WC_C_OPTIONS})
        endif()
    endforeach()
    set_property(SOURCE ${WC_SRC}/sound.c APPEND PROPERTY COMPILE_DEFINITIONS ix_system_new_sound=SdlNewWaveSound)
    set_property(SOURCE ${WC_SRC}/port/platform/launcher.c APPEND PROPERTY COMPILE_DEFINITIONS main=wc1_main)
    set_property(SOURCE ${WC_SDL_SRCS} APPEND PROPERTY COMPILE_OPTIONS ${WC_SDL_OPTIONS})
    # Paths of the game are not those of the machine (port/wc_files.c).
    set_property(SOURCE ${WC_SDL}/src/file/SDL_rwops.c APPEND PROPERTY COMPILE_DEFINITIONS
        SDL_RWFromFile=wc_real_RWFromFile)
endfunction()
