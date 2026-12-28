// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#pragma once
#include "board.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// PPC1, ASCII panel, three reserved zeros, little-endian CRC32, two pixel halves.
enum { CHROMA_HEADER = 12, CHROMA_BYTES = CHROMA_HEADER + 2 * EPD_FB_BYTES };
typedef struct {
    const uint8_t *half[2];
    const uint8_t *bwry; // Local 2-bit source instead of packed photo halves.
    uint8_t panel;
} chroma_frame_t;

// Physical codes in wire index order. Profiles A and C use mapping A, profile B uses B.
static inline const uint8_t *chroma_codes(uint8_t panel) {
    static const uint8_t panel_a[16] = {31, 16, 32, 48, 18, 20, 21, 23, 26, 59, 54, 51, 37, 40, 43, 108};
    static const uint8_t panel_b[16] = {31, 16, 32, 48, 17, 18, 19, 22, 26, 59, 54, 51, 35, 38, 42, 108};
    return panel == 'A' ? panel_a : panel == 'B' ? panel_b : NULL;
}

// Convert two packed palette bytes into the four drive values for one pass.
static inline void chroma_levels(uint8_t levels[16], const uint8_t *codes, const uint8_t *pass) {
    for (int i = 0; i < 16; ++i) {
        unsigned d = codes[i], ink = (d >> 4) & 3;
        if (!pass) {
            levels[i] = ink ^ (d >> 6);
        } else {
            int direction = ink == 0 || ink == 3;
            levels[i] = direction == pass[0] ? pass[1 + (d & 15)] & 3 : 0;
        }
    }
}

static inline uint8_t chroma_pack(const uint8_t levels[16], unsigned a, unsigned b) {
    return (levels[a >> 4] << 6) | (levels[a & 15] << 4) |
           (levels[b >> 4] << 2) | levels[b & 15];
}

// Both panels share the first four indices in splash and frame wire order.
static inline uint8_t chroma_pack_bwry(const uint8_t levels[16], uint8_t p) {
    return (levels[p >> 6] << 6) | (levels[(p >> 4) & 3] << 4) |
           (levels[(p >> 2) & 3] << 2) | levels[p & 3];
}
