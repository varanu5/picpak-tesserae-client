#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Usage: IDF_PATH=... tools/test_ble_photo.sh [additional Swift-generated PPC1 frames...]
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
mbed="$IDF_PATH/components/mbedtls/mbedtls"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# The ESP ROM's little-endian CRC32 has the same chaining convention as zlib.
cat > "$tmp/esp_rom_crc.h" <<'HEADER'
#include <zlib.h>
#define esp_rom_crc32_le(crc, data, len) ((uint32_t)crc32(crc, data, len))
HEADER
main="$root/firmware/main"
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
   -I "$main" -I "$tmp" -I "$mbed/include" -I "$mbed/library" \
   "$root/tests/ble_photo_host.c" "$main/ble_photo.c" "$main/framebuf.c" \
   "$mbed/library/sha256.c" "$mbed/library/platform_util.c" -lz -o "$tmp/test"
"$tmp/test" "$@"
