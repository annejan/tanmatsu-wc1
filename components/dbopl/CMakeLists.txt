# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The DOSBox OPL2/OPL3 emulator (dosbox/dbopl.cpp, GPL-2.0-or-later, The
# DOSBox Team). dosbox/ and common/ are copied unchanged from libADLMIDI
# 117a2d7 (src/chips/dosbox/, src/chips/common/): see REUSE.toml. The engine
# uses it through components/wc1/port/opl/ymfm_opl.h.
idf_component_register(
    SRCS dosbox/dbopl.cpp
    INCLUDE_DIRS .
    LDFRAGMENTS linker.lf)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -w)
