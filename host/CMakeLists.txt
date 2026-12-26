# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The port on a PC, without a window: the same engine and SDL stand-in as on
# the badge, with a script for the input (host_platform.c).
#   cmake -S host -B build-host && make -C build-host
#   build-host/wchost <folder with GAMEDAT> <output folder> <seconds> [script] -- [the engine's options]
# -DM32=ON makes a 32 bit program, as the badge is.

cmake_minimum_required(VERSION 3.24)
project(wchost C CXX)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
option(M32 "A 32 bit program" OFF)
option(SANITIZE "Address and undefined behaviour sanitizers" OFF)

include(${CMAKE_CURRENT_LIST_DIR}/../components/wc1/sources.cmake)
wc_make_changed_sources(${CMAKE_BINARY_DIR}/changed)
wc_make_sdl_headers(${CMAKE_BINARY_DIR}/sdl2)
wc_source_options()

find_package(Threads REQUIRED)
if(M32)
    add_compile_options(-m32 -msse2 -mfpmath=sse)
    add_link_options(-m32)
endif()
if(SANITIZE)
    add_compile_options(-fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

add_executable(wchost ${WC_SRCS} ${WC_CHANGED_SRCS} ${WC_ENGINE_PORT_SRCS} ${WC_PORT_SRCS} ${WC_SDL_SRCS}
    ${WC_DBOPL}/dosbox/dbopl.cpp host_platform.c idf_cond.c)
target_include_directories(wchost PRIVATE ${CMAKE_BINARY_DIR}/sdl2 ${WC_INCS})
set_property(SOURCE ${WC_PORT_SRCS} host_platform.c APPEND PROPERTY COMPILE_OPTIONS -Wall -Wextra)
target_link_libraries(wchost PRIVATE Threads::Threads m)
# As on the badge: idf_cond.c.
foreach(name ${WC_WRAPS} pthread_condattr_setclock pthread_cond_init pthread_cond_timedwait)
    target_link_options(wchost PRIVATE -Wl,--wrap=${name})
endforeach()

# The two changed sums against the original ones.
add_executable(mathfp_test ${CMAKE_BINARY_DIR}/changed/mathfp.c mathfp_test.c)
target_include_directories(mathfp_test PRIVATE ${CMAKE_BINARY_DIR}/sdl2 ${WC_INCS})
target_compile_options(mathfp_test PRIVATE -ffunction-sections -fdata-sections)
target_link_options(mathfp_test PRIVATE -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all)
target_link_libraries(mathfp_test PRIVATE m)
