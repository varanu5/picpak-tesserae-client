// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#pragma once
#include "display_mode.h"
#include <stdint.h>

typedef enum {
    PANEL_UNVERIFIED = 0,
    PANEL_060101,
    PANEL_OTHER,
} panel_revision_t;

static inline panel_revision_t panel_classify(uint32_t first, uint32_t second) {
    // All-low/high reads can indicate a disconnected or floating data line.
    if (first != second || first == 0 || first == 0xffffff) return PANEL_UNVERIFIED;
    return first == 0x060101 ? PANEL_060101 : PANEL_OTHER;
}

void panel_probe(void);
panel_revision_t panel_revision(void);

static inline bool panel_external_luts(void) {
    return panel_revision() == PANEL_060101;
}

static inline bool panel_allows_mode(int32_t mode) {
    return display_mode_valid(mode) && (mode == DISPLAY_NATIVE || panel_external_luts());
}
