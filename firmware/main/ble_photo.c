// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ble_photo.h"
#include "framebuf.h"
#include "mbedtls/sha256.h"
#include <string.h>
static uint32_t read32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}
bool ble_photo_begin(ble_photo_t *s, uint32_t id, const char *format,
                     uint32_t length, bool allow_ppc1,
                     const uint8_t digest[32], uint32_t generation) {
    if (!id || !format || !digest) return false;
    bool legacy = length == EPD_FB_BYTES && !strcmp(format, BLE_PHOTO_FORMAT);
    bool chroma = allow_ppc1 && length == CHROMA_BYTES && !strcmp(format, BLE_PHOTO_PPC1);
    if (!legacy && !chroma) return false;
    if (s->active && s->length != length) framebuf_clear();
    *s = (ble_photo_t){.id = id, .length = length, .generation = generation, .active = true};
    memcpy(s->digest, digest, 32);
    return true;
}
static bool valid_packet(const ble_photo_t *s, const uint8_t *packet,
                         size_t length, uint32_t generation) {
    if (!s || !packet || !s->active || s->generation != generation || length <= 8 ||
        length > 8 + BLE_PHOTO_CHUNK_BYTES || read32(packet) != s->id) return false;
    uint32_t offset = read32(packet + 4);
    size_t count = length - 8;
    return offset <= s->length && count <= s->length - offset;
}
bool ble_photo_is_gap(const ble_photo_t *s, const uint8_t *packet,
                      size_t length, uint32_t generation) {
    return valid_packet(s, packet, length, generation) && read32(packet + 4) > s->offset;
}
bool ble_photo_write(ble_photo_t *s, const uint8_t *packet,
                     size_t length, uint32_t generation) {
    if (!valid_packet(s, packet, length, generation)) return false;
    uint32_t offset = read32(packet + 4);
    size_t count = length - 8;
    if (offset > s->offset) return false;
    if (offset < s->offset)
        return count <= s->offset - offset && framebuf_matches_range(offset, packet + 8, count);
    if (!framebuf_write(offset, packet + 8, count)) return false;
    s->offset += count;
    return true;
}
bool ble_photo_complete(ble_photo_t *s, uint32_t id, uint32_t generation) {
    if (!s->active || id != s->id || generation != s->generation ||
        s->offset != s->length) return false;
    s->active = false;
    if (!framebuf_finish(s->length)) {
        framebuf_clear();
        return false;
    }
    // Hash in wire order, including the PPC1 header, without a third buffer.
    const chroma_frame_t *photo = framebuf_photo();
    size_t first_bytes = photo ? CHROMA_HEADER + EPD_FB_BYTES : EPD_FB_BYTES;
    mbedtls_sha256_context ctx;
    uint8_t digest[32];
    mbedtls_sha256_init(&ctx);
    bool ok = mbedtls_sha256_starts(&ctx, 0) == 0 &&
              mbedtls_sha256_update(&ctx, framebuf(), first_bytes) == 0 &&
              (!photo || mbedtls_sha256_update(&ctx, photo->half[1], EPD_FB_BYTES) == 0) &&
              mbedtls_sha256_finish(&ctx, digest) == 0 && !memcmp(digest, s->digest, sizeof digest);
    mbedtls_sha256_free(&ctx);
    if (!ok) framebuf_clear();
    return ok;
}
