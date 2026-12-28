// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#include "framebuf.h"
#include "esp_rom_crc.h"
#include <stdlib.h>
#include <string.h>

static uint8_t first[EPD_FB_BYTES + CHROMA_HEADER];
static uint8_t *second;
static chroma_frame_t photo;

uint8_t *framebuf(void) { return first; }
const chroma_frame_t *framebuf_photo(void) { return photo.panel ? &photo : NULL; }

void framebuf_release(void) {
    free(second);
    second = NULL;
    photo = (chroma_frame_t){0};
}

bool framebuf_write(size_t offset, const void *data, size_t count) {
    if (offset > CHROMA_BYTES || count > CHROMA_BYTES - offset) return false;
    const uint8_t *src = data;
    if (offset < sizeof first) {
        size_t n = sizeof first - offset;
        if (n > count) n = count;
        memcpy(first + offset, src, n);
        offset += n;
        src += n;
        count -= n;
    }
    if (count) {
        if (!second) second = malloc(EPD_FB_BYTES);
        if (!second) return false;
        memcpy(second + (offset - sizeof first), src, count);
    }
    return true;
}

static bool valid(const uint8_t *head, const uint8_t *tail, size_t length) {
    if (length == EPD_FB_BYTES) return true;
    if (length != CHROMA_BYTES || !tail || memcmp(head, "PPC1", 4) ||
        (head[4] != 'A' && head[4] != 'B') || head[5] || head[6] || head[7])
        return false;
    uint32_t expected;
    memcpy(&expected, head + 8, sizeof expected);
    uint32_t crc = esp_rom_crc32_le(0, head, 8);
    crc = esp_rom_crc32_le(crc, head + CHROMA_HEADER, EPD_FB_BYTES);
    return esp_rom_crc32_le(crc, tail, EPD_FB_BYTES) == expected;
}

bool framebuf_finish(size_t length) {
    if (!valid(first, second, length)) return false;
    if (length == CHROMA_BYTES) {
        photo = (chroma_frame_t){ .half = {first + CHROMA_HEADER, second}, .panel = first[4] };
    } else {
        framebuf_release();
    }
    return true;
}

bool framebuf_matches(const uint8_t *data, size_t length) {
    if (photo.panel)
        return length == CHROMA_BYTES && !memcmp(data, first, sizeof first) &&
               !memcmp(data + sizeof first, second, EPD_FB_BYTES);
    return length == EPD_FB_BYTES && !memcmp(data, first, EPD_FB_BYTES);
}

bool framebuf_take(uint8_t *allocation, const uint8_t *data, size_t length) {
    const uint8_t *tail = length == CHROMA_BYTES ? data + sizeof first : NULL;
    if (!valid(data, tail, length)) return false;
    framebuf_release();
    if (tail) {
        // Reuse the relay's decrypted buffer. Allocating another 30 KB during TLS can fail.
        memcpy(first, data, sizeof first);
        memmove(allocation, tail, EPD_FB_BYTES);
        uint8_t *resized = realloc(allocation, EPD_FB_BYTES);
        second = resized ? resized : allocation;
        photo = (chroma_frame_t){ .half = {first + CHROMA_HEADER, second}, .panel = first[4] };
    } else {
        memcpy(first, data, length);
        free(allocation);
    }
    return true;
}
