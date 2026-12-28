// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ble_photo.h"
#include "framebuf.h"
#include "mbedtls/sha256.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>

enum { ID = 9, GENERATION = 12 };
static uint8_t frame[CHROMA_BYTES];

static void set_crc(void) {
    uint32_t crc = crc32(0, frame, 8);
    crc = crc32(crc, frame + CHROMA_HEADER, 2 * EPD_FB_BYTES);
    for (int i = 0; i < 4; ++i) frame[8+i] = crc >> (8*i);
}

static void upload(size_t length, size_t chunk, bool wrong_sha, bool expect_ok) {
    uint8_t digest[32];
    assert(!mbedtls_sha256(frame, length, digest, 0));
    if (wrong_sha) digest[31] ^= 1;
    ble_photo_t state = {0};
    bool chroma = length == CHROMA_BYTES;
    assert(ble_photo_begin(&state, ID, chroma ? BLE_PHOTO_PPC1 : BLE_PHOTO_FORMAT,
                           length, chroma, digest, GENERATION));
    if (chroma) assert(framebuf_reserve_photo());
    uint8_t packet[8 + BLE_PHOTO_CHUNK_BYTES] = {0, 0, 0, ID};
    packet[7] = 1;
    assert(ble_photo_is_gap(&state, packet, 9, GENERATION));
    assert(!ble_photo_write(&state, packet, 9, GENERATION) && !state.offset);
    assert(!ble_photo_complete(&state, ID, GENERATION));
    assert(!ble_photo_write(&state, packet, sizeof packet + 1, GENERATION));
    for (size_t offset = 0; offset < length; offset += chunk) {
        size_t count = length - offset < chunk ? length - offset : chunk;
        for (int i = 0; i < 4; ++i) packet[7-i] = offset >> (8*i);
        memcpy(packet + 8, frame + offset, count);
        assert(!ble_photo_write(&state, packet, count + 8, GENERATION + 1));
        assert(ble_photo_write(&state, packet, count + 8, GENERATION));
        assert(ble_photo_write(&state, packet, count + 8, GENERATION));
        // Corrupt a duplicate, including the one spanning byte 30,012.
        packet[7 + count] ^= 1;
        assert(!ble_photo_write(&state, packet, count + 8, GENERATION));
        assert(state.offset == offset + count);
    }
    assert(!ble_photo_complete(&state, ID + 1, GENERATION));
    assert(!ble_photo_complete(&state, ID, GENERATION + 1));
    assert(ble_photo_complete(&state, ID, GENERATION) == expect_ok);
    assert(!ble_photo_complete(&state, ID, GENERATION));
    if (expect_ok) {
        assert(framebuf_matches(frame, length));
        if (chroma) {
            const chroma_frame_t *photo = framebuf_photo();
            assert(photo && photo->panel == frame[4]);
            assert(!memcmp(photo->half[0], frame + CHROMA_HEADER, EPD_FB_BYTES));
            assert(!memcmp(photo->half[1], frame + CHROMA_HEADER + EPD_FB_BYTES, EPD_FB_BYTES));
        } else assert(!framebuf_photo());
    } else assert(!framebuf_photo());
    framebuf_clear();
    assert(!framebuf_photo() && !framebuf_matches_range(CHROMA_HEADER + EPD_FB_BYTES, frame, 1));
}

int main(int argc, char **argv) {
    ble_photo_t state = {0};
    uint8_t digest[32] = {0};
    assert(!ble_photo_begin(&state, ID, BLE_PHOTO_PPC1, CHROMA_BYTES, false, digest, GENERATION));
    assert(!ble_photo_begin(&state, ID, BLE_PHOTO_PPC1, EPD_FB_BYTES, true, digest, GENERATION));
    assert(!ble_photo_begin(&state, ID, BLE_PHOTO_FORMAT, CHROMA_BYTES, true, digest, GENERATION));
    assert(!ble_photo_begin(&state, ID, BLE_PHOTO_PPC1, 90012, true, digest, GENERATION));
    for (size_t i = CHROMA_HEADER; i < sizeof frame; ++i) frame[i] = (uint8_t)(i * 37);
    upload(EPD_FB_BYTES, 192, false, true);
    upload(EPD_FB_BYTES, 57, true, false);
    memcpy(frame, "PPC1A", 5);
    set_crc();
    upload(CHROMA_BYTES, 192, false, true);
    upload(CHROMA_BYTES, 57, true, false);
    frame[CHROMA_BYTES-1] ^= 1; // Correct transfer SHA, bad PPC1 CRC.
    upload(CHROMA_BYTES, 192, false, false);
    frame[4] = 'C'; // Profile C uses mapping A.
    set_crc();
    upload(CHROMA_BYTES, 192, false, false);
    frame[4] = 'B';
    frame[5] = 1;
    set_crc();
    upload(CHROMA_BYTES, 192, false, false);
    frame[5] = 0;
    set_crc();
    upload(CHROMA_BYTES, 57, false, true);
    for (int i = 1; i < argc; ++i) {
        FILE *file = fopen(argv[i], "rb");
        assert(file && fread(frame, 1, sizeof frame, file) == sizeof frame && fgetc(file) == EOF);
        fclose(file);
        upload(CHROMA_BYTES, 192, false, true);
        upload(CHROMA_BYTES, 57, false, true);
        printf("Accepted %s (mapping %c)\n", argv[i], frame[4]);
    }
    puts("BLE photo receiver tests passed");
}
