set(chroma_lut "${CMAKE_CURRENT_LIST_DIR}/assets/picpak_chroma.bin")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${chroma_lut}")
file(SHA256 "${chroma_lut}" chroma_digest)
if(NOT chroma_digest STREQUAL "49b8d4f77924063dc40f5a398095b3e4b69da741dc33d63206df4545a9b9e94c")
    message(FATAL_ERROR "Unexpected PicPak Chroma waveform")
endif()

idf_component_register(
    SRCS "main.c"
         "ble_setup.c"
         "ble_setup_protocol.c"
         "ble_photo.c"
         "ble_wifi.c"
         "maintenance_screen.c"
         "vendor/qrcodegen.c"
         "epd_driver.c"
         "epd_chroma.c"
         "epd_chroma_id.c"
         "fb2bpp.c"
         "config_store.c"
         "config_profiles.c"
         "setup_request.c"
         "portal_view.c"
         "power.c"
         "wake_align.c"
         "led.c"
         "wifi_manager.c"
         "image_fetcher.c"
         "heartbeat.c"
         "log_capture.c"
         "log_ring.c"
         "diag.c"
         "rest_handler.c"
         "mqtt_parse.c"
         "mqtt_handler.c"
         "framebuf.c"
         "provision_form.c"
         "provisioning.c"
         "splash.c"
         "setup_identity.c"
         "setup_screen.c"
         "lowbatt.c"
         "relay_crypto.c"
         "relay_wire.c"
         "relay.c"
         "vendor/monocypher.c"
         "vendor/tls_bundle.c"
    INCLUDE_DIRS "." "vendor"
    EMBED_FILES "assets/picpak_chroma.bin" "assets/splash_setup.bin" "assets/splash_paired.bin" "assets/splash_lowbatt.bin"
                "assets/splash_revoked.bin" "assets/splash_register.bin"
    REQUIRES bt mbedtls esp_timer driver nvs_flash esp_wifi esp_netif esp_http_client esp_http_server
             json esp_adc lwip esp_hw_support mqtt)
