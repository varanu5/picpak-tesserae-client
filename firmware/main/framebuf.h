// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#pragma once
#include "chroma.h"

// Only one transport runs per wake. Legacy frames use the first 30 KB.
uint8_t *framebuf(void);
bool framebuf_reserve_photo(void);
bool framebuf_write(size_t offset, const void *data, size_t count);
bool framebuf_matches_range(size_t offset, const void *data, size_t count);
bool framebuf_finish(size_t length);
void framebuf_release(void);
void framebuf_clear(void);
const chroma_frame_t *framebuf_photo(void);

// Takes ownership of the authenticated allocation on success only.
bool framebuf_take(uint8_t *allocation, const uint8_t *data, size_t length);
bool framebuf_matches(const uint8_t *data, size_t length);
