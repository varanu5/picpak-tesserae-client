# Power and battery

[← PicPak × Tesserae](../README.md)

## Deep-sleep power consumption

<p align="center">
  <img src="../screenshots/deep_sleep.png" alt="PicPak deep-sleep current measurement over 1 second" width="800">
</p>

<p align="center">
  <strong>39.18 µA average</strong> · <strong>40.65 µA peak</strong><br>
  <em>Device current during deep sleep only, measured over the 1-second window shown above.<br>
  These readings exclude e-ink refreshes, LED blinking, and operation with the Wi-Fi radio on.</em>
</p>

The graph shows one second of sleep. Battery life also depends on the wake interval,
signal strength, number of refreshes and display mode.

## How the frame saves power

- **Brownout mitigation.** PicPak's power delivery is marginal: at default TX power the WiFi current
  spike browns the board out on radio-on. Fixed with a low-power profile: cap PHY TX power to 10 dBm
  (`CONFIG_ESP_PHY_MAX_WIFI_TX_POWER=10`, which caps the PHY-cal spike), CPU @ 80 MHz, trimmed WiFi buffers,
  AMPDU off, plus a brownout-aware defer (on a power-fault reset, deep-sleep to let the cell recover).
- **Low-battery gate** (`firmware/main/lowbatt*`). Two consecutive readings below 3400 mV
  trigger the charge screen and a 24-hour battery check. Normal operation resumes at 3550 mV
  or after a sufficient voltage rise indicates charging. The lock lives in RTC RAM and stays
  active if a battery reading fails. A small saved flag remembers the charge screen across
  restarts so recovery restores the server picture or the Bluetooth ready screen. Failed
  charge or ready screen updates are retried on a later wake, once per wake. Successful
  charge screens are not repainted on ordinary battery checks. In Automatic mode a deliberate
  5 second refresh hold overrides the lock. An ordinary tap only checks whether recovery
  conditions are met. Manual Bluetooth mode keeps its low battery protection. Connecting a
  charger does not itself trigger a wake. A button press can check recovery before the daily timer.
- **Battery reading** uses a batch of ADC samples early in the wake, before WiFi or the panel
  loads the supply. Its median is cached for telemetry. The percentage is an estimate from
  voltage, not a fuel-gauge measurement.
- **Radio off during the panel refresh.** All network I/O (frame fetch and status, on all four
  connection modes) finishes first, then WiFi stops, then the panel paints, so the radio never idles
  throughout the selected refresh or overlaps its load with the panel. In MQTT mode the broker
  session closes gracefully first, so normal shutdown does not trigger its last-will.
- **Lazy panel init.** The EPD is powered and initialized only when a new frame actually arrived;
  on the common "unchanged" wake (REST or relay `304`, or an MQTT retained-URL match) the panel is never touched.
- **Panel put fully to sleep after a paint** (`firmware/main/epd_driver.c`). `epd_sleep()` sends the
  Deep Sleep command *with* its required `0xA5` check-code (a bare opcode is ignored by this
  controller, leaving the panel in standby); the next wake's reset brings it back before painting.
  This lowers the panel's own standby draw between wakes.
- **Single broker session per wake (MQTT).** Fetch, config, and heartbeat share one connection:
  no second connect and no post-paint WiFi reconnect. A failed
  broker connect tears down in ~0.5 s instead of esp-mqtt's default multi-second reconnect wait.
- **Clock sync only when needed.** The C3 keeps RTC time across deep sleep. Plain HTTP REST
  gets time from server responses. MQTT, HTTPS REST and HTTPS relay attempt NTP when the clock
  is implausible, normally after power loss. A failed sync can be retried on a later wake.
- **Connection reuse.** REST and relay reuse compatible HTTP(S) connections within a wake
  when the server allows it, reducing repeated TLS handshakes. Firmware uses performance
  optimization (`-O2`) while keeping the CPU at 80 MHz.
- **WiFi fast-connect.** After the first association the AP's BSSID + primary channel are cached in
  NVS and reused on the next wake, so the radio skips the ~1 to 2 s all-channel scan (less radio-on
  time, a smaller brownout-sag window across all four connection modes). A stale hint (AP moved channel / router
  swapped) fails fast and falls back to a full scan, which re-caches the real AP: one slower wake,
  then fast again.
