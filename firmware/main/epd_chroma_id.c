// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#include "panel_revision.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>
#include <stdint.h>

enum { IMU_CS = 7, HALF_US = 20 };
static RTC_DATA_ATTR panel_revision_t s_panel;

static void delay_ms(unsigned ms) {
    TickType_t ticks = pdMS_TO_TICKS(ms);
    vTaskDelay(ticks ? ticks : 1);
}

static bool ready(void) {
    int64_t deadline = esp_timer_get_time() + 5000000;
    while (!gpio_get_level(PIN_EPD_BUSY)) {
        if (esp_timer_get_time() >= deadline) return false;
        delay_ms(10);
    }
    delay_ms(100);
    return gpio_get_level(PIN_EPD_BUSY) != 0;
}

static bool output(int pin, int level) {
    return gpio_set_level(pin, level) == ESP_OK &&
           gpio_set_direction(pin, GPIO_MODE_OUTPUT) == ESP_OK;
}

static bool write_byte(uint8_t value) {
    if (gpio_set_level(PIN_EPD_CS, 0) != ESP_OK) return false;
    for (int bit = 7; bit >= 0; --bit) {
        if (gpio_set_level(PIN_EPD_MOSI, (value >> bit) & 1) != ESP_OK) return false;
        esp_rom_delay_us(HALF_US);
        if (gpio_set_level(PIN_EPD_SCLK, 1) != ESP_OK) return false;
        esp_rom_delay_us(HALF_US);
        if (gpio_set_level(PIN_EPD_SCLK, 0) != ESP_OK) return false;
    }
    esp_rom_delay_us(HALF_US);
    return gpio_set_level(PIN_EPD_CS, 1) == ESP_OK;
}

static bool read_id(uint32_t *id) {
    *id = 0;
    const int outputs[] = {PIN_EPD_CS, IMU_CS, PIN_EPD_RST, PIN_EPD_SCLK, PIN_EPD_DC};
    for (unsigned i = 0; i < sizeof(outputs) / sizeof(outputs[0]); ++i) {
        int pin = outputs[i];
        gpio_config_t config = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT};
        if (gpio_set_level(pin, pin != PIN_EPD_SCLK && pin != PIN_EPD_DC) != ESP_OK ||
            gpio_config(&config) != ESP_OK)
            return false;
    }
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << PIN_EPD_MOSI) | (1ULL << PIN_EPD_BUSY), .mode = GPIO_MODE_INPUT,
    };
    if (gpio_config(&config) != ESP_OK) return false;
    delay_ms(20);
    if (gpio_set_level(PIN_EPD_RST, 0) != ESP_OK) return false;
    delay_ms(20);
    if (gpio_set_level(PIN_EPD_RST, 1) != ESP_OK) return false;
    delay_ms(20);
    if (!ready() || !ready() || !output(PIN_EPD_MOSI, 0)) return false;

    if (!write_byte(0x70)) return false;
    if (gpio_set_direction(PIN_EPD_MOSI, GPIO_MODE_INPUT) != ESP_OK) return false;
    if (gpio_set_level(PIN_EPD_DC, 1) != ESP_OK) return false;
    esp_rom_delay_us(100);
    if (gpio_set_level(PIN_EPD_CS, 0) != ESP_OK) return false;
    esp_rom_delay_us(HALF_US);
    for (unsigned bit = 0; bit < 24; ++bit) {
        if (gpio_set_level(PIN_EPD_SCLK, 1) != ESP_OK) return false;
        esp_rom_delay_us(HALF_US);
        *id = (*id << 1) | (gpio_get_level(PIN_EPD_MOSI) & 1);
        if (gpio_set_level(PIN_EPD_SCLK, 0) != ESP_OK) return false;
        esp_rom_delay_us(HALF_US);
    }
    if (gpio_set_level(PIN_EPD_CS, 1) != ESP_OK) return false;
    return gpio_get_level(PIN_EPD_BUSY) != 0;
}

panel_revision_t panel_revision(void) {
    return s_panel;
}

void panel_probe(void) {
    if (s_panel != PANEL_UNVERIFIED) return;
    uint32_t first = 0, second = 0;
    bool complete = read_id(&first) && read_id(&second);
    if (complete) {
        s_panel = panel_classify(first, second);
        // An unchanged frame may leave the panel idle until the next wake.
        if (!output(PIN_EPD_MOSI, 0) || gpio_set_level(PIN_EPD_DC, 0) != ESP_OK ||
            !write_byte(0x07) || gpio_set_level(PIN_EPD_DC, 1) != ESP_OK || !write_byte(0xa5))
            ESP_LOGW("epd", "panel sleep command failed after ID read");
    }
    gpio_set_level(PIN_EPD_CS, 1);
    if (s_panel == PANEL_UNVERIFIED) {
        ESP_LOGW("epd", "panel ID unverified (%06lx/%06lx), Native only, retry next wake",
                 (unsigned long)first, (unsigned long)second);
    } else {
        ESP_LOGI("epd", "panel ID %06lx, %s", (unsigned long)first,
                 panel_external_luts() ? "5 s, 10 s and Chroma 16 available" : "Native only");
    }
}
