# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# wc1-re, the reconstructed source of Wing Commander, as an ESP-IDF
# component. sources.cmake lists what is built of the unchanged upstream
# (wc1-re/, a submodule) and of SDL (SDL/, another).

include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)
set(changed ${CMAKE_CURRENT_BINARY_DIR}/changed)
set(sdl_headers ${CMAKE_CURRENT_BINARY_DIR}/sdl2)
if(CMAKE_BUILD_EARLY_EXPANSION)
    # ESP-IDF reads this file twice; the first pass must make nothing.
    set(WC_CHANGED_SRCS)
else()
    wc_make_changed_sources(${changed})
    wc_make_sdl_headers(${sdl_headers})
endif()

idf_component_register(
    SRCS ${WC_SRCS} ${WC_CHANGED_SRCS} ${WC_ENGINE_PORT_SRCS} ${WC_PORT_SRCS} ${WC_SDL_SRCS}
         port/wc_input.c port/wc_tanmatsu.c port/usb_mouse.c
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS ${sdl_headers} ${WC_INCS}
    PRIV_REQUIRES esp_timer esp_pm pthread badge-bsp dbopl
                  tpk_display tpk_audio tpk_sdlog tpk_crashlog tpk_badge_hid tpk_profiler tpk_heartbeat
    LDFRAGMENTS linker.lf
)
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

wc_source_options()
foreach(name ${WC_WRAPS})
    target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${name}")
endforeach()

if(WC_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WC_RELEASE=1)
endif()
