// image_fetcher.h — download a frame URL into a caller buffer.
// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#pragma once
#include <stdint.h>
#include <stddef.h>

// Stage a validated frame for MQTT. Returns its wire length or -1.
int image_fetch(const char *url);
