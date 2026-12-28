// image_fetcher.c — download a frame URL into a caller buffer.
// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#include "image_fetcher.h"
#include "framebuf.h"
#include "esp_http_client.h"
#include "tls_bundle.h"
#include "esp_log.h"

#include <string.h>

static const char *TAG = "fetch";

int image_fetch(const char *url) {
    esp_http_client_config_t cfg = { .url = url, .timeout_ms = 20000 };
    // Same conditional as rest_handler: CA bundle only on https URLs.
    if (strncmp(url, "https://", 8) == 0)
        cfg.crt_bundle_attach = tls_bundle_attach;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return -1;
    if (esp_http_client_open(c, 0) != ESP_OK) { esp_http_client_cleanup(c); return -1; }
    int64_t declared = esp_http_client_fetch_headers(c);

    int status = esp_http_client_get_status_code(c);
    if (status != 200 || declared < 0 || (declared > 0 && declared != EPD_FB_BYTES && declared != CHROMA_BYTES)) {
        ESP_LOGE(TAG, "HTTP %d; not reading body", status);
        esp_http_client_close(c);
        esp_http_client_cleanup(c);
        return -1;
    }

    char chunk[1024];
    int total = 0, r;
    while ((r = esp_http_client_read(c, chunk, sizeof chunk)) > 0) {
        if (!framebuf_write(total, chunk, r)) break;
        total += r;
    }
    bool complete = r == 0 && esp_http_client_is_complete_data_received(c);
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
    if (!complete || !framebuf_finish(total)) {
        framebuf_release();
        return -1;
    }

    ESP_LOGI(TAG, "fetched %d bytes (HTTP %d)", total, status);
    return total;
}
