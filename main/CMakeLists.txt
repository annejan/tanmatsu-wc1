# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
idf_component_register(
	SRCS
		"main.c"
	PRIV_REQUIRES
		esp_app_format
		fatfs
		nvs_flash
		badge-bsp
		pax-gfx
		wc1
		tpk_audio
		tpk_sdlog
		tpk_crashlog
		tpk_heartbeat
	INCLUDE_DIRS
		"."
)
if(WC_RELEASE)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE WC_RELEASE=1)
endif()
