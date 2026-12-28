// main.c — PicPak custom firmware: Tesserae wake loop (REST + MQTT).
// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 varanu5 <https://github.com/varanu5>
#include "config_store.h"
#include "defaults.h"
#include "board.h"
#include "power.h"
#include "wake_align.h"
#include "epd_driver.h"
#include "epd_chroma.h"
#include "panel_revision.h"
#include "wifi_manager.h"
#include "ble_setup.h"
#include "rest_handler.h"
#include "mqtt_handler.h"
#include "relay.h"
#include "provisioning.h"
#include "setup_check.h"
#include "connection_retry.h"
#include "splash.h"
#include "lowbatt.h"
#include "manual_core.h"
#include "maintenance_screen.h"
#include "framebuf.h"
#include "led.h"
#include "log_capture.h"

#include <time.h>
#include <string.h>

#include "esp_log.h"
#include "esp_system.h"
#include "esp_random.h"
#include "button_event.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_attr.h"   // RTC_NOINIT_ATTR
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "picpak";

// Monotonic id bumped per button-refresh request, retained across deep sleep so
// the server can dedup one physical press delivered on both /frame and /status.
// RTC_NOINIT is never initialised by startup, so it is only valid after a
// deep sleep. Other resets start a fresh sequence when the radio is running.
RTC_NOINIT_ATTR static uint32_t s_button_event_seq;
RTC_DATA_ATTR static connection_retry_t s_connection_retry;
RTC_DATA_ATTR static bool s_lowbatt_splash_painted;
RTC_DATA_ATTR static bool s_unpaired_splash_painted;

static void show_lowbatt_if_needed(bool newly_locked) {
    s_unpaired_splash_painted = false;
    if (newly_locked) s_lowbatt_splash_painted = false;
    if (s_lowbatt_splash_painted || power_battery_mv() < LOWBATT_MIN_PLAUSIBLE_MV) return;
    s_lowbatt_splash_painted = splash_show_lowbatt() == ESP_OK;
    if (!s_lowbatt_splash_painted)
        ESP_LOGW(TAG, "charge screen pending, retry on a later battery check");
}

// Authorship, baked into the binary's .rodata (find it with
// `strings picpak-tesserae-client.bin | grep varanu5`) and printed once per
// boot so any serial log identifies the firmware's origin.
static const char k_credit[] =
    "picpak-tesserae-client (c) 2026 varanu5 - https://github.com/varanu5/picpak-tesserae-client";

// On this board, a WiFi-time voltage sag shows up as a brownout OR (with the
// brownout threshold lowered) as an interrupt/task watchdog reset. Treat all of
// them as "power too low right now -> back off and let the battery recover".
static bool is_power_fault_reset(esp_reset_reason_t r) {
    return r == ESP_RST_BROWNOUT || r == ESP_RST_INT_WDT ||
           r == ESP_RST_WDT      || r == ESP_RST_TASK_WDT;
}

// Run before starting a transport. Only a confirmed mismatch changes NVS.
static void prepare_display(void) {
    panel_probe();
    if (panel_revision() == PANEL_OTHER && config_save_waveform(DISPLAY_NATIVE) != ESP_OK)
        ESP_LOGW(TAG, "could not save Native fallback, enforcing it for this wake");
}

void app_main(void) {
    esp_reset_reason_t reason = esp_reset_reason();
    log_capture_init();
    ESP_LOGI(TAG, "%s", k_credit);
    ESP_LOGI(TAG, "PicPak custom fw %s boot (panel %dx%d, wake=%d)",
             FW_VERSION, EPD_W, EPD_H, (int)reason);

    ESP_ERROR_CHECK(config_init());

    // One clean blink on every wake (timer or button): a screen-free "the frame
    // woke and is working" pulse. A held button then adds the gesture progression
    // in power_boot_gesture(). GPIO21 is a free LED now that the console is on
    // USB-Serial-JTAG (see led.h / sdkconfig).
    led_init();
    led_ack();

    // A new event sequence starts after WiFi enables the hardware entropy source.
    if (reason != ESP_RST_DEEPSLEEP) s_button_event_seq = 0;
    connection_retry_begin(&s_connection_retry, reason == ESP_RST_DEEPSLEEP);
    wake_align_begin(reason == ESP_RST_DEEPSLEEP,
                     esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER);

    // Provisioning: a 20s button-hold at wake, or no usable WiFi SSID, enters the
    // captive portal. A 5-10s hold is a refresh gesture and a 10-20s hold opens
    // BLE maintenance (both classified on release; see power_boot_gesture).
    // (Also runs the flash-hold window.)
    btn_gesture_t gesture = power_boot_gesture();
    bool ble_recovery = config_take_ble_recovery();
    if (gesture == BTN_GESTURE_MAINTENANCE ||
        (ble_recovery && gesture != BTN_GESTURE_PROVISION)) {
        // The button must be released before the shared GPIO2 battery ADC is read.
        // Keep the normal low-voltage protection in front of radio/display load.
        power_measure_battery();
        if (is_power_fault_reset(reason) ||
            lowbatt_gate(power_battery_mv(), false) != LOWBATT_NORMAL) {
            show_lowbatt_if_needed(false);
            if (config_screen_is_bluetooth()) power_sleep_until_button();
            power_deep_sleep(lowbatt_wake_s());
        }
        s_lowbatt_splash_painted = false;
        s_unpaired_splash_painted = false;
        prepare_display();
        ble_setup_run(BLE_MAINTENANCE_TIMEOUT_S);
        // Start the normal network cycle with clean Wi-Fi/BLE task ownership.
        // Clear Wi-Fi requests persist a one-shot BLE recovery flag; timeout
        // then falls back to the original AP setup if credentials are still absent.
        esp_restart();
    }
    // Manual (Bluetooth) mode is decided before Wi-Fi credential / AP fallback handling.
    // Unlike the Wi-Fi path there is no server to re-fetch content from, so the low-battery
    // gate must give its own feedback: paint the charge splash when the cell goes low, and
    // clear it to a "ready" screen once it recovers. Wakes are either a button press (a user
    // is present -> advertise for a photo) or a 24 h low-power poll (battery re-check only, so
    // an untouched device still learns it needs charging). A brownout is deferred first,
    // before the gate runs, so a weak cell settles instead of stranding button-only forever.
    if (config_screen_is_bluetooth() && gesture != BTN_GESTURE_PROVISION) {
        if (is_power_fault_reset(reason)) {
            ESP_LOGW(TAG, "manual mode: power-fault wake (reason=%d): deferring %d s",
                     (int)reason, BROWNOUT_RECOVERY_SLEEP_S);
            power_deep_sleep(BROWNOUT_RECOVERY_SLEEP_S);   // no return
        }
        bool user_wake = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO ||
                         gesture == BTN_GESTURE_TAP || gesture == BTN_GESTURE_REFRESH;
        power_measure_battery();
        bool was_locked = lowbatt_locked() || config_lowbatt_screen_pending();
        lowbatt_action_t gate = lowbatt_gate(power_battery_mv(), false);
        manual_decision_t act = manual_decide(user_wake, gate, was_locked);

        if (gate == LOWBATT_NORMAL) {
            s_lowbatt_splash_painted = false;
            if (act.run_photo || act.paint == MANUAL_PAINT_READY) prepare_display();
        }
        if (act.paint == MANUAL_PAINT_LOWBATT || gate == LOWBATT_STAY_LOW) {
            ESP_LOGW(TAG, "manual mode: battery low -> charge splash + %lu s poll",
                     (unsigned long)lowbatt_wake_s());
            show_lowbatt_if_needed(gate == LOWBATT_ARM);
        } else if (act.paint == MANUAL_PAINT_READY) {
            ESP_LOGI(TAG, "manual mode: battery recovered -> ready screen");
            maintenance_screen_photo_ready(framebuf());
            if (config_set_lowbatt_screen(true) != ESP_OK || epd_present(framebuf()) != ESP_OK)
                ESP_LOGW(TAG, "ready screen pending, retry on a later wake");
            else {
                s_unpaired_splash_painted = false;
                config_set_lowbatt_screen(false);
            }
        }
        if (act.run_photo) ble_photo_run(90);
        // Diagnostic summary, printed after the session so it survives the USB-Serial-JTAG
        // re-attach that swallows the early-boot battery log on a deep-sleep wake.
        ESP_LOGI(TAG, "manual mode: battery %d mV, gate=%d, paint=%d, photo=%d",
                 power_battery_mv(), (int)gate, (int)act.paint, (int)act.run_photo);
        power_deep_sleep(lowbatt_wake_s());                // 24 h poll + button wake; no return
    }
    bool want_provision = (gesture == BTN_GESTURE_PROVISION);
    bool want_refresh   = (gesture == BTN_GESTURE_REFRESH);
    bool want_next      = (gesture == BTN_GESTURE_TAP);   // short press -> deck next (REST)
    if (!want_provision) {
        char ssid[33], pass[65];
        want_provision = !config_get_wifi(ssid, sizeof ssid, pass, sizeof pass);
    }
    // A locked (flat) cell can't afford AP-mode radio for a whole setup session, and a brownout
    // mid-provisioning would lose the creds. Refuse the deliberate 20 s re-provision gesture while
    // locked -> show the charge splash instead. Guarded on the gesture only, so a genuinely
    // unprovisioned device (no saved creds -> want_provision) still reaches setup: a fresh/reflashed
    // device is never in the locked state (RTC lock clears on cold boot).
    if (want_provision && gesture == BTN_GESTURE_PROVISION && lowbatt_locked()) {
        ESP_LOGW(TAG, "provision gesture ignored: battery locked, charge first");
        show_lowbatt_if_needed(false);
        if (config_screen_is_bluetooth()) power_sleep_until_button();
        power_deep_sleep(lowbatt_wake_s());            // no return
    }
    if (want_provision) {
        prepare_display();
        s_unpaired_splash_painted = false;
        config_clear_frame_ref();
        splash_show_setup();                           // panel shows AP name/password while you provision
        if (provisioning_run_blocking(NULL) == ESP_OK) {
            ESP_ERROR_CHECK(config_save_screen_mode(false, NULL));
            esp_restart();                             // saved -> re-enter normal path with new creds
        }
        if (config_screen_is_bluetooth()) power_sleep_until_button();
        power_deep_sleep(SLEEP_INTERVAL_DEFAULT_S);   // timeout: sleep, retry portal next wake
    }

    // Brownout-aware boot: if we reset from a brownout, the battery is too low to
    // safely run the WiFi radio. Defer and deep-sleep so it can recover instead of
    // rapid reset-looping (which drains faster than it charges).
    if (is_power_fault_reset(reason)) {
        ESP_LOGW(TAG, "power-fault wake (reason=%d): deferring %d s to let battery recover",
                 (int)reason, BROWNOUT_RECOVERY_SLEEP_S);
        power_deep_sleep(BROWNOUT_RECOVERY_SLEEP_S);   // no return
    }

    // Low-battery gate. Measure now: the button (shared with the battery ADC on GPIO2) has been
    // released by power_boot_gesture, so GPIO2 reads the cell cleanly — and it's still before
    // WiFi/EPD load the rail. At 0% (3400 mV, bottom of the battpct.h curve) -> charge screen
    // + a daily battery check until voltage recovers. A tap rechecks the battery.
    // Only a deliberate refresh hold overrides the lock in Automatic mode.
    power_measure_battery();
    bool force_resume = want_refresh;              // a 5 s hold is the deliberate override when locked
    bool was_locked   = lowbatt_locked();          // read before the gate mutates RTC state
    switch (lowbatt_gate(power_battery_mv(), force_resume)) {
        case LOWBATT_ARM:
            ESP_LOGW(TAG, "battery low: charge screen + %lu s low-power poll",
                     (unsigned long)lowbatt_wake_s());
            show_lowbatt_if_needed(true);
            power_deep_sleep(lowbatt_wake_s());     // no return
            break;
        case LOWBATT_STAY_LOW:
            show_lowbatt_if_needed(false);
            ESP_LOGW(TAG, "battery still low: %lu s low-power poll", (unsigned long)lowbatt_wake_s());
            power_deep_sleep(lowbatt_wake_s());     // no return
            break;
        case LOWBATT_NORMAL:
        default:
            break;   // healthy / recovered / override -> normal cycle
    }
    prepare_display();
    // The charge screen replaced the remembered photo on every transport.
    s_lowbatt_splash_painted = false;
    if (was_locked || config_lowbatt_screen_pending()) config_clear_frame_ref();

    // Check setup before choosing registration or connected guidance.
    bool just_provisioned = config_take_paired_pending();
    if (just_provisioned) {
        config_clear_frame_ref();
        s_unpaired_splash_painted = false;
    }

    // Transport dispatch: 0 = MQTT, 1 = REST (default; matches the portal's
    // REST-recommended default). Both loops are network-I/O-only — a new frame
    // is buffered, not painted.
    uint8_t transport = config_get_transport(1);
    // Transport selection survives pairing removal.
    bool use_relay = config_relay_configured();
    if (config_relay_revoked()) {
        if (!s_unpaired_splash_painted) {
            config_clear_frame_ref();
            s_unpaired_splash_painted = splash_show_revoked() == ESP_OK;
        }
        power_deep_sleep(86400);
    }
    bool was_unpaired = config_rest_unpaired();
    int next = (int)config_get_sleep_s(SLEEP_INTERVAL_DEFAULT_S);
    bool wifi_ok = false;
    bool transport_ok = false;
    vTaskDelay(pdMS_TO_TICKS(WIFI_SETTLE_MS));   // let the rail settle before the radio
    if (wifi_start_sta() == ESP_OK) {
        wifi_ok = true;
        if (use_relay) {
            // Relay defaults to https, so TLS validity needs a plausible clock —
            // same sanity pattern as the REST https path.
            char rurl[160] = {0};
            config_get_relay_url(rurl, sizeof rurl);
            if (strncmp(rurl, "https://", 8) == 0 && time(NULL) < CLOCK_SANE_EPOCH)
                wifi_sync_ntp();
            // Pairing may span deep sleeps; once paired, run the full relay cycle.
            if (relay_pairing_pending()) {
                switch (relay_pair_step()) {
                    case RELAY_PAIR_DONE:    ESP_LOGI(TAG, "relay pairing complete"); break;
                    case RELAY_PAIR_WAITING: ESP_LOGI(TAG, "relay pairing pending; retry next wake"); break;
                    case RELAY_PAIR_EXPIRED: ESP_LOGW(TAG, "relay pairing code expired; re-provision"); break;
                    default:                 ESP_LOGW(TAG, "relay pairing step failed; retry next wake"); break;
                }
            }
            // A button gesture now works over relay (server/relay v0.240.0+): it
            // rides the status body. tap -> BTN_TAP_BUTTON ("right"); 5 s hold -> "refresh".
            const char *btn = want_refresh ? "refresh"
                            : (want_next && BTN_TAP_BUTTON[0]) ? BTN_TAP_BUTTON
                            : NULL;
            uint32_t button_ev = btn ? button_event_next(&s_button_event_seq, esp_random()) : 0;
            if (relay_ready()) {
                next = relay_run_loop(btn, button_ev);
                // Wait for the response even when the initial fetch staged a frame.
                if (btn && !relay_pairing_revoked()) {
                    ESP_LOGI(TAG, "relay button window: up to %d s awake, polling",
                             RELAY_BUTTON_WINDOW_S);
                    int64_t deadline = esp_timer_get_time() +
                                       (int64_t)RELAY_BUTTON_WINDOW_S * 1000000;
                    while (esp_timer_get_time() < deadline && !relay_pairing_revoked()) {
                        vTaskDelay(pdMS_TO_TICKS(RELAY_BUTTON_POLL_MS));
                        if (relay_poll_frame()) break;   // NEW response staged
                    }
                    ESP_LOGI(TAG, "relay button window closed");
                }
            } else {
                next = config_get_sleep_s(SLEEP_INTERVAL_DEFAULT_S);
            }
            transport_ok = relay_connection_ok();
            relay_end_wake();
        } else if (transport == 0) {
            // MQTT has no server_time, so it is the one path that needs a real
            // clock source (mqtts:// cert validity). Sync only when the clock
            // is implausible — the C3 RTC persists across deep sleep, so this
            // normally fires once per power-on. REST stays NTP-free (0.3.0).
            if (time(NULL) < CLOCK_SANE_EPOCH) wifi_sync_ntp();
            // Button dispatch is REST-only: the server dispatches button actions
            // on its HTTP endpoints, not over MQTT's push-only frame topic.
            if (want_refresh || want_next)
                ESP_LOGW(TAG, "button gesture ignored: not supported on MQTT transport");
            next = mqtt_run_loop(reason);
            transport_ok = mqtt_connection_ok();
        } else {
            // https cert validation needs a plausible wall clock too (validity
            // window check) — same sanity pattern as mqtts. Plain http skips it.
            char srv[160] = {0};
            config_get_server_url(srv, sizeof srv);
            if (strncmp(srv, "https://", 8) == 0 && time(NULL) < CLOCK_SANE_EPOCH)
                wifi_sync_ntp();
            // A button gesture this wake gets a fresh, RTC-retained event id.
            // "refresh" (5 s hold) re-renders in place; a tap sends BTN_TAP_BUTTON
            // (deck next) unless it's disabled (empty).
            const char *btn = want_refresh ? "refresh"
                            : (want_next && BTN_TAP_BUTTON[0]) ? BTN_TAP_BUTTON
                            : NULL;
            uint32_t button_ev = btn ? button_event_next(&s_button_event_seq, esp_random()) : 0;
            next = rest_run_loop(reason, btn, button_ev);
            transport_ok = rest_connection_ok();
        }
    } else {
        ESP_LOGW(TAG, "WiFi failed; keeping last image, retry next wake");
    }
    wifi_stop();

    if (use_relay && relay_pairing_revoked()) relay_forget_revoked_pairing();
    if (config_relay_revoked() || config_rest_unpaired()) {
        if (!s_unpaired_splash_painted) {
            config_clear_frame_ref();
            s_unpaired_splash_painted = splash_show_revoked() == ESP_OK;
        }
        power_deep_sleep(86400);
    }
    // The setup flag was consumed before connecting. Later outages only retry.
    if (setup_should_reopen(just_provisioned, wifi_ok, transport_ok)) {
        const char *note;
        if (!wifi_ok && wifi_fail_looks_like_bad_password()) {
            note = "Couldn't join the WiFi network - the password "
                   "looks wrong. Please re-enter it.";
        } else if (!wifi_ok && wifi_fail_looks_like_no_ap()) {
            note = "Couldn't find the WiFi network - check the "
                   "network name. If the network has no password, leave the "
                   "password field blank.";
        } else if (!wifi_ok) {
            note = "Could not connect to WiFi. Check the network name and password, "
                   "and make sure the access point is available.";
        } else if (use_relay) {
            note = "WiFi connected, but the relay connection or pairing could not be confirmed. "
                   "Check the relay URL and pairing code, or try again when the relay is available.";
        } else if (transport == 0) {
            note = "WiFi connected, but the MQTT broker did not accept a connection. "
                   "Check the broker address, username and password, and make sure it is available.";
        } else {
            note = "WiFi connected, but the Tesserae connection could not be confirmed. "
                   "Check the server URL and pairing details, and make sure the server is available.";
        }
        ESP_LOGW(TAG, "initial setup connection failed, reopening portal");
        splash_show_setup();
        if (provisioning_run_blocking(note) == ESP_OK) {
            esp_restart();
        }
        power_deep_sleep(SLEEP_INTERVAL_DEFAULT_S);
    }

    // Transport-agnostic contract: all network I/O finishes (incl. a graceful
    // MQTT stop — no LWT), then radio off, then paint. Radio + EPD refresh
    // together is the worst-case rail load on a board that browns out on radio
    // spikes, and the radio idling through a 13-22 s refresh burns ~80 mA for
    // nothing. EPD init is lazy for the same reason: most wakes end unchanged
    // and the panel never powers up at all.
    const uint8_t *fb = use_relay        ? relay_pending_frame()
                      : (transport == 0) ? mqtt_pending_frame()
                                         : rest_pending_frame();
    bool paired = use_relay ? relay_ready() : transport == CONFIG_PROFILE_MQTT ? fb != NULL : false;
    if (!use_relay && transport != CONFIG_PROFILE_MQTT) {
        char token[80]; config_get_device_token(token, sizeof token);
        paired = token[0] != 0;
    }
    bool setup_result = just_provisioned || was_unpaired || s_unpaired_splash_painted;
    if (wifi_ok && transport_ok &&
        ((setup_result && paired) || (!fb && (setup_result || (!paired && reason != ESP_RST_DEEPSLEEP))))) {
        esp_err_t shown = (paired || use_relay) ? splash_show_paired() : splash_show_registration();
        if (shown == ESP_OK) s_unpaired_splash_painted = false;
    }
    if (fb) {
        ESP_LOGI(TAG, "painting new frame (radio off)");
        const chroma_frame_t *photo = framebuf_photo();
        // A queued Photo frame can predate a change back to four colors.
        display_setting_t display = config_display();
        esp_err_t err;
        if (photo && display.mode != DISPLAY_CHROMA) {
            ESP_LOGW(TAG, "skipping stale Chroma frame after display mode change");
            err = ESP_ERR_INVALID_STATE;
        } else {
            err = photo ? epd_present_chroma(photo) : epd_present(fb);
        }
        framebuf_release();
        if (err == ESP_OK) {
            s_unpaired_splash_painted = false;
            config_set_lowbatt_screen(false);
            // Commit only after refresh and panel shutdown have both succeeded.
            if (use_relay)           relay_frame_painted();
            else if (transport == 0) mqtt_frame_painted();
            else                     rest_frame_painted();
        } else {
            ESP_LOGW(TAG, "display failed (%s); frame reference unchanged, retry next wake",
                     esp_err_to_name(err));
        }
    }
    bool connected = wifi_ok && transport_ok;
    uint8_t previous_failures = s_connection_retry.failures;
    uint32_t sleep_s = connection_retry_sleep(&s_connection_retry, connected,
        (uint32_t)next, config_get_sleep_s(SLEEP_INTERVAL_DEFAULT_S));
    if (!connected) {
        ESP_LOGW(TAG, "%s unavailable, failed wakes %u%s, retry in %lu s",
                 !wifi_ok ? "WiFi" : use_relay ? "relay" : transport == 0 ? "MQTT" : "REST",
                 (unsigned)s_connection_retry.failures,
                 s_connection_retry.failures == CONNECTION_FAILURE_LIMIT ? " or more" : "",
                 (unsigned long)sleep_s);
        power_deep_sleep(sleep_s);   // no return
    }
    if (previous_failures)
        ESP_LOGI(TAG, "connection restored, normal wake schedule resumed");
    power_scheduled_sleep(sleep_s);   // no return
}
