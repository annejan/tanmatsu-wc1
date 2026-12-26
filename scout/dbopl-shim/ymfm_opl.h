// Scout only: the part of ymfm::ym3812 that originfx.cpp uses, on DOSBox's
// DBOPL core (GPL-2.0-or-later, not in this repository) at the output rate.
// This copy of DBOPL writes left and right for each sample; left is used.
// Blocks of 32 samples, so a register write lands up to 1.5 ms late.
#pragma once
#include <cstdint>
#include <algorithm>
#include "dosbox/dbopl.h"
namespace ymfm {
struct ymfm_interface {};
struct ym3812 {
    struct output_data { int32_t data[1]; };
    DBOPL::Chip chip; Bit32s buf[64]; int pos = 32; uint32_t addr = 0;
    explicit ym3812(ymfm_interface &) { static bool once = (DBOPL::InitTables(), true); (void)once; reset(); }
    uint32_t sample_rate(uint32_t) const { return 22050; }
    void reset() { chip.Setup(22050); for (int r = 0; r < 256; r++) chip.WriteReg(r, 0); }
    void write(uint32_t port, uint8_t v) { if (port & 1) chip.WriteReg(addr, v); else addr = v; }
    void generate(output_data *o) {
        if (pos == 32) { chip.GenerateBlock2(32, buf); pos = 0; }
        o->data[0] = buf[2 * pos++];
    }
};
}
