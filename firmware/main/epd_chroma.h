// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#pragma once
#include "chroma.h"
#include "esp_err.h"

esp_err_t epd_present_chroma(const chroma_frame_t *frame);
