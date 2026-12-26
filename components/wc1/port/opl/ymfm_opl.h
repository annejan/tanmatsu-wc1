// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// In the place of ymfm's header of the same name: the part of ymfm::ym3812
// that the engine's originfx.cpp uses, on DOSBox's DBOPL (../../../dbopl) at
// the output rate. ymfm works at the chip's own rate of 49716 Hz and costs
// about five times as much (NOTES.md).
//
// DBOPL makes 32 samples at a time, so a register write is heard up to
// 1.5 ms late. This copy of it writes left and right for each sample; both
// are the same on an OPL2.

#pragma once

#include <algorithm>
#include <cstdint>

#include "dosbox/dbopl.h"

namespace ymfm {

struct ymfm_interface {};

class ym3812 {
   public:
    struct output_data {
        int32_t data[1];
    };

    explicit ym3812(ymfm_interface&) {
        static const bool tables = (DBOPL::InitTables(), true);
        (void)tables;
        reset();
    }

    uint32_t sample_rate(uint32_t) const {
        return kRate;
    }

    void reset() {
        chip.Setup(kRate);
        for (int r = 0; r < 256; r++) {
            chip.WriteReg(r, 0);
        }
        position = kBlock;
    }

    void write(uint32_t port, uint8_t value) {
        if (port & 1) {
            chip.WriteReg(address, value);
        } else {
            address = value;
        }
    }

    void generate(output_data* out) {
        if (position == kBlock) {
            chip.GenerateBlock2(kBlock, block);
            position = 0;
        }
        out->data[0] = block[2 * position++];
    }

   private:
    static constexpr uint32_t kRate  = 22050;
    static constexpr int      kBlock = 32;

    DBOPL::Chip chip;
    Bit32s      block[kBlock * 2];
    int         position;
    uint32_t    address = 0;
};

}  // namespace ymfm
