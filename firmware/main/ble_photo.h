// PicPak BLE photo v1: authenticated, bounded, optionally windowed transfers.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define BLE_PHOTO_FORMAT "picpak-bwry2-bottom-up"
#define BLE_PHOTO_PPC1 "picpak-ppc1"
#define BLE_PHOTO_CHUNK_BYTES 192u
typedef struct {
    uint32_t id, offset, length, generation;
    bool active;
    uint8_t digest[32];
} ble_photo_t;
bool ble_photo_begin(ble_photo_t *state, uint32_t id, const char *format,
                     uint32_t length, bool allow_ppc1,
                     const uint8_t digest[32], uint32_t generation);
// Duplicate chunks are acknowledged only when their contents match.
bool ble_photo_write(ble_photo_t *state, const uint8_t *packet,
                     size_t length, uint32_t generation);
// Valid future packet: discard its pixels and ACK the unchanged offset.
bool ble_photo_is_gap(const ble_photo_t *state, const uint8_t *packet,
                      size_t length, uint32_t generation);
// Validate framing and the SHA-256 of all wire bytes before acknowledging receipt.
bool ble_photo_complete(ble_photo_t *state, uint32_t id, uint32_t generation);
