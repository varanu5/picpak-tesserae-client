// SPDX-License-Identifier: MIT
// Adapted from the display driver by Janos P Toth. See THIRD_PARTY_NOTICES.md for the MIT notice.
#include "epd_chroma.h"
#include "panel_revision.h"
#include "log_capture.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "epd_driver.h"
#include "epd_init_seq.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <string.h>

enum { TABLE = 536, PASS = 17 + TABLE, PASSES = 20, CHUNK = 3000 };
_Static_assert(EPD_FB_BYTES % (2 * CHUNK) == 0, "Whole chunks per half required");
extern const uint8_t pulses[] asm("_binary_picpak_chroma_bin_start");
extern const uint8_t pulses_end[] asm("_binary_picpak_chroma_bin_end");
static uint8_t *out;
static spi_device_handle_t slow, fast;
#define TRY(expr) do { esp_err_t e_ = (expr); if (e_ != ESP_OK) return e_; } while (0)

static esp_err_t transfer(spi_device_handle_t device, int dc, size_t count)
{
    spi_transaction_t t = {.length = count * 8, .tx_buffer = out};
    TRY(gpio_set_level(PIN_EPD_DC, dc));
    TRY(gpio_set_level(PIN_EPD_CS, 0));
    esp_err_t result = spi_device_polling_transmit(device, &t);
    TRY(gpio_set_level(PIN_EPD_CS, 1));
    return result;
}

static esp_err_t command(uint8_t cmd, const uint8_t *args, size_t count)
{
    out[0] = cmd;
    TRY(transfer(slow, 0, 1));
    for (size_t i = 0; i < count; ++i) {
        out[0] = args[i];
        TRY(transfer(slow, 1, 1));
    }
    return ESP_OK;
}
#define CMD(c, ...) TRY(command(c, (const uint8_t[]){__VA_ARGS__}, sizeof((uint8_t[]){__VA_ARGS__})))

static esp_err_t wait_ready(int timeout_ms)
{
    vTaskDelay(pdMS_TO_TICKS(20));
    int64_t until = esp_timer_get_time() + 1000LL * timeout_ms;
    while (!gpio_get_level(PIN_EPD_BUSY)) {
        if (esp_timer_get_time() >= until) return ESP_ERR_TIMEOUT;
        vTaskDelay(pdMS_TO_TICKS(5) ? pdMS_TO_TICKS(5) : 1);
    }
    return ESP_OK;
}

static esp_err_t reset_panel(void)
{
    TRY(gpio_set_level(PIN_EPD_RST, 1));
    vTaskDelay(pdMS_TO_TICKS(20));
    TRY(gpio_set_level(PIN_EPD_RST, 0));
    vTaskDelay(pdMS_TO_TICKS(20));
    TRY(gpio_set_level(PIN_EPD_RST, 1));
    return wait_ready(5000);
}

static esp_err_t paint_pass(const chroma_frame_t *frame, const uint8_t *pass)
{
    TRY(reset_panel());
    for (size_t i = 0; i < sizeof(EPD_INIT_NATIVE); ) {
        uint8_t cmd = EPD_INIT_NATIVE[i++];
        uint8_t len = EPD_INIT_NATIVE[i++];
        TRY(command(cmd, EPD_INIT_NATIVE + i, len));
        i += len;
    }
    if (pass) {
        CMD(0x00, 0x07, 0xA9);
        CMD(0x30, pulses[4]);
        CMD(0x01, 0x07, 0x00, 0x2C, 0x14, 0x78, 0x2C);
    }
    CMD(0x10);
    uint8_t levels[16];
    chroma_levels(levels, chroma_codes(frame->panel), pass);
    for (unsigned half = 0; half < 2; ++half) {
        for (size_t offset = 0; offset < EPD_FB_BYTES; offset += 2 * CHUNK) {
            if (frame->bwry) {
                const uint8_t *src = frame->bwry + (half * EPD_FB_BYTES + offset) / 2;
                for (int k = 0; k < CHUNK; ++k) out[k] = chroma_pack_bwry(levels, src[k]);
            } else {
                const uint8_t *src = frame->half[half] + offset;
                for (int k = 0; k < CHUNK; ++k)
                    out[k] = chroma_pack(levels, src[2*k], src[2*k+1]);
            }
            TRY(transfer(fast, 1, CHUNK));
        }
    }
    if (pass) {
        CMD(0x20);
        memcpy(out, pass + 17, TABLE);
        TRY(transfer(slow, 1, TABLE));
    }
    CMD(0x04);
    TRY(wait_ready(50000));
    CMD(0x12, 0x00);
    TRY(wait_ready(50000));
    CMD(0x02, 0x00);
    TRY(wait_ready(50000));
    CMD(0x07, 0xA5);
    return ESP_OK;
}

static esp_err_t draw(const chroma_frame_t *frame)
{
    for (int i = 0; i <= PASSES; ++i) {
        const uint8_t *pass = i ? pulses + 6 + (i - 1) * PASS : NULL;
        esp_err_t err = paint_pass(frame, pass);
        if (err != ESP_OK) {
            ESP_LOGE("chroma", "pass %d failed: %s", i + 1, esp_err_to_name(err));
            if (reset_panel() == ESP_OK && command(0x02, (const uint8_t[]){0}, 1) == ESP_OK &&
                wait_ready(50000) == ESP_OK)
                command(0x07, (const uint8_t[]){0xa5}, 1);
            return err;
        }
    }
    return ESP_OK;
}

static esp_err_t present(const chroma_frame_t *frame)
{
    if (!frame || !chroma_codes(frame->panel) ||
        (!frame->bwry && (!frame->half[0] || !frame->half[1])))
        return ESP_ERR_INVALID_ARG;
    if (pulses_end - pulses != 6 + PASSES * PASS || memcmp(pulses, "PS1\0", 4) ||
        pulses[4] != 7 || pulses[5] != PASSES) return ESP_ERR_INVALID_SIZE;
    TRY(epd_release_spi());
    if (!panel_external_luts()) return ESP_ERR_NOT_SUPPORTED;
    gpio_config_t outputs = {.pin_bit_mask = (1ULL << PIN_EPD_CS) | (1ULL << PIN_EPD_DC) |
                                              (1ULL << PIN_EPD_RST) | (1ULL << 7), .mode = GPIO_MODE_OUTPUT};
    gpio_config_t input = {.pin_bit_mask = 1ULL << PIN_EPD_BUSY, .mode = GPIO_MODE_INPUT};
    TRY(gpio_set_level(7, 1)); // Deselect the IMU on the shared bus.
    TRY(gpio_set_level(PIN_EPD_CS, 1));
    TRY(gpio_set_level(PIN_EPD_RST, 1));
    TRY(gpio_config(&outputs));
    TRY(gpio_config(&input));
    spi_bus_config_t bus = {.mosi_io_num = PIN_EPD_MOSI, .miso_io_num = -1,
        .sclk_io_num = PIN_EPD_SCLK, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096};
    TRY(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    spi_device_interface_config_t dev = {.clock_speed_hz = 1000000, .spics_io_num = -1, .queue_size = 1};
    esp_err_t err = spi_bus_add_device(SPI2_HOST, &dev, &slow);
    if (err == ESP_OK) {
        dev.clock_speed_hz = 4000000;
        err = spi_bus_add_device(SPI2_HOST, &dev, &fast);
        if (err == ESP_OK) {
            err = draw(frame);
            esp_err_t removed = spi_bus_remove_device(fast);
            if (err == ESP_OK) err = removed;
        }
        esp_err_t removed = spi_bus_remove_device(slow);
        if (err == ESP_OK) err = removed;
    }
    esp_err_t released = spi_bus_free(SPI2_HOST);
    return err == ESP_OK ? released : err;
}

esp_err_t epd_present_chroma(const chroma_frame_t *frame)
{
    int64_t start = esp_timer_get_time();
    out = heap_caps_malloc(CHUNK, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    esp_err_t result = out ? present(frame) : ESP_ERR_NO_MEM;
    heap_caps_free(out);
    out = NULL;
    if (result != ESP_OK) {
        log_capture_paint_error(result == ESP_ERR_TIMEOUT ? DIAG_PAINT_READY_TIMEOUT
                                                         : DIAG_PAINT_DISPLAY_FAILED);
    } else {
        ESP_LOGI("chroma", "%s, native + 20 PLL07 passes, %ld ms",
                 frame->bwry ? "4-color source" : frame->panel == 'A' ? "Photo panel A" : "Photo panel B",
                 (long)((esp_timer_get_time() - start) / 1000));
    }
    return result;
}
