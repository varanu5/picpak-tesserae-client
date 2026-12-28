# Tesserae integration

[← PicPak × Tesserae](../README.md)

[Connections](tesserae.md#transport-modes) · [Relay](#cloud-relay-remote-panels) · [Frames](#frame-format) · [REST](#rest-contract) · [Logs](#device-logs-over-rest) · [MQTT](#mqtt-contract)

For your first connection, follow the [setup guide](installation.md#first-boot-and-the-setup-portal).
In Automatic mode the PicPak checks for updates, reports status and turns off Wi-Fi before
refreshing the panel. In [Manual mode](#manual-bluetooth-photos) it receives photos from a nearby phone.

## Transport modes

Choose **Local REST**, **Cloud**, **Relay**, or **MQTT broker** in setup. Each connection
retains its own endpoint, identity, credentials and server sleep interval. Wi-Fi and
refresh speed are shared. Switching connections refreshes the displayed image reference.

| Connection | Pairing and settings |
| --- | --- |
| Local REST | Your server URL and optional Device ID; optional six-digit pairing code, or register through Settings > Devices |
| Cloud | Fixed `https://cloud.tesserae.ink` endpoint; its own optional Device ID and eight-digit claim code, with spaces accepted |
| Relay | Its own HTTPS endpoint and server-generated pairing code; identity comes from the server |
| MQTT broker | Its own broker URI, Device ID, username and password; uses retained topics, without a pairing-code exchange |

A blank code keeps a matching existing pairing, including after switching back from
another connection. A new code or changed endpoint/ID resets only that connection.
Device IDs do not require a `picpak-` prefix: use 2–32 lowercase letters, digits, hyphens
or underscores, starting with a letter. A new blank ID gets the MAC-based fallback.
The setup header shows saved device ID, connection, endpoint, firmware and setup AP IP.

Confirmed removal from Local REST, Cloud or Relay shows the same Unpaired instructions
and sleeps for 24 hours. Relay stays selected instead of falling back to REST or MQTT.
REST/Cloud first attempt token and identity recovery; only a valid discovery response
confirming unregistration marks removal. MQTT has no server-removal signal: missing
retained messages and broker failures do not establish that a device is unpaired.

The initial sleep interval is **15 minutes**. Tesserae can change it after connection,
with supported relative intervals from 30 seconds to 7 days. This schedule is separate from
the selected display mode.

Connection failures are counted once per wake across WiFi and the selected transport.
The first two failed wakes keep the normal retry interval. From the third consecutive
failure, retries sleep for at least 15 minutes, preserving a longer saved interval.
A successful service connection clears the count and resumes normal scheduling.
An unchanged image or an empty mailbox is still a successful connection. Button wake
remains available during the longer sleep. The counter lives in retained RAM, does not
write to flash, and resets on a restart or power loss.

This detects loss of WiFi, the REST service, the MQTT broker or the cloud relay.
A reachable broker or relay cannot tell the frame whether Tesserae itself is offline.
Initial setup validation, pairing recovery and low battery protection keep their existing
behaviour. Connection attempts take additional time before the sleep interval starts.

## Cloud relay (remote panels)

A relay panel and your home Tesserae instance both connect **outbound** to a small mailbox Worker;
home seals each rendered frame and `PUT`s it, the panel polls and decrypts it, so the home server is
never exposed to the internet. The relay is **zero-knowledge**: at pairing the two ends exchange
X25519 **public** keys through it and each derive the same AES-256-GCM frame key locally (the key is
never transmitted). Frame content is encrypted, while the relay still sees routing information
and request timing. A frame with a failed authentication tag is never painted. Frame crypto is in `firmware/main/relay_crypto.c` (X25519
via vendored Monocypher, HKDF-SHA256 + AES-GCM via mbedTLS).

**Provisioning:** in the setup portal pick **Relay**, enter the HTTPS relay URL (for example,
`https://relay.tesserae.ink`) and a single-use pairing code from your Tesserae server
(*Settings → Cloud relay → Add a remote panel*). No server URL is needed. Pairing may take a couple of
wakes to complete. While pending, the frame checks once per wake using its saved sleep interval
(15 minutes if unset). A quick button wake checks sooner. After pairing, each wake fetches the
current frame, posts telemetry and reads the server-set sleep interval. A `204` response means
there is no frame in the mailbox yet.

**Removing or re-pairing:** to retire a relay panel, use the per-device **Remove** button on
*Settings → Cloud relay* (it revokes the relay mailbox and deletes the device). To move a panel to a
fresh pairing (or to recover a deleted/re-added one), reopen setup (20 s button hold) and enter a
new pairing code; the panel drops its old pairing and re-pairs cleanly (no factory reset needed). The
device-id field is hidden on relay, since a relay panel's identity comes from pairing, not that field.

**Button gestures work over relay on Tesserae server/relay v0.240.0+.** The press rides the status
body (`button` + `button_event_id`). A brief hold sends `right`, and a 5 s hold sends `refresh`.
After a press, while pairing is valid, the panel opens a 45 second polling window,
even if the initial fetch downloaded a refreshed copy of the current page. It waits
5 seconds before each check and stops when a different frame arrives. A frame already
downloaded remains available for painting if later polls fail or the window expires. Request time adds to the spacing, and the final request can finish
after the window ends. WiFi then turns off before painting. On an older server the button
fields are ignored (harmless). MQTT does not dispatch button actions. *(A revoked panel also
auto-recovers on v0.240.0+: two consecutive `401` wakes → the panel drops its pairing, paints an
**"Unpaired"** screen, stays in Relay mode with daily sleep, and re-pairs on a fresh code via the 20 s-hold portal, URL pre-filled.)*

Relay requests reuse one connection during the wake, including button polling, when
the relay permits it. A stale connection can retry a GET once. Status and pairing
POSTs are not automatically replayed within a request. Interrupted pairing checks for
completion on the next attempt, then resubmits the same saved key if still pending.
The connection closes before WiFi turns off.
Certificate verification and encrypted frame authentication remain enabled.

## Frame format

**Four colours.** Raw, headerless, exactly **30 000 bytes** (`400 × 300 ÷ 4`), **2 bits per pixel**, 4 pixels per byte,
**MSB-first** (leftmost pixel in bits 7:6). Palette indices: `0`=Black, `1`=White, `2`=Yellow, `3`=Red.
Rows are packed **bottom-to-top** (the panel scans that way; the renderer flips vertically before
packing, otherwise the image paints upside-down).

The heartbeat reports `kind: "picpak_client"` and `panel_w: 400, panel_h: 300`. The matching
renderer and `picpak_client` device kind ship **built into the Tesserae server**.

**Chroma 16.** See the [60,012-byte image format and shade mappings](chroma.md#how-tesserae-sends-an-image).

## Heartbeat schema

Sent during a connected wake on REST and MQTT: REST `POST`s it to `/api/v1/device/<id>/status`, MQTT
publishes it retained (QoS 1) to `tesserae/<id>/status`. After the frame fetch attempt, before any
paint (the radio is turned off for the panel refresh, so on repaint wakes the server's "last seen"
precedes the paint by the selected refresh duration):

```json
{
  "battery_mv": 4164,
  "battery_pct": 96,
  "rssi": -63,
  "ip": "10.0.20.40",
  "fw_version": "0.9.22",
  "picpak_chroma": 1,
  "picpak_mode": 2,
  "picpak_rev": 0,
  "kind": "picpak_client",
  "panel_w": 400,
  "panel_h": 300,
  "sleep_interval_s": 900,
  "next_sleep_s": 900,
  "wake_reason": "timer",
  "sleep_until": 1784592900
}
```

`battery_pct` uses a piecewise-linear Li-Po discharge curve (`firmware/main/battpct.h`); `battery_mv`
comes from ADC1 ch2 (20-sample median + `adc_cali` curve-fitting, ×1.45 divider), measured once early
each wake before WiFi/EPD load the rail. `sleep_until` is the absolute epoch the device intends to
wake next, estimated before the status response and paint. It is sent only with a plausible clock.
The server cross checks it against `next_sleep_s` and replaces that estimate when issuing `wake_at`.

## REST contract

REST uses the following API paths over HTTP, or HTTPS when the server URL uses it
(validated against ESP-IDF's built-in CA bundle; publicly-trusted certificates only):

| Method + path | Purpose |
| --- | --- |
| `POST /api/v1/device/discover` | Unauthenticated. Posts identity (`device_id`, `kind`, `panel_w/h`, `fw_version`, `mac`). `device_id` is the portal's custom **Device id**, or `picpak-<mac3>` when left blank. `registered:false` → deep-sleep + retry next wake; `registered:true` → returns `device_token`. Default first-boot path. |
| `POST /api/v1/device/register` | Opt-in: same body + `X-Pairing-Code` header (from the portal's optional Pairing-code field). Returns `device_token` (server auto-claims, no admin click). `403` clears the code and backs off; the code is single-use and burned on success. |
| `GET /api/v1/device/<id>/frame` | `Authorization: Bearer <device_token>` + optional `If-None-Match`. `200` → `{url, format, panel_w, panel_h}` + `ETag` (fetch `url`, paint); `304` → skip; `204` → not rendered yet. |
| `POST /api/v1/device/<id>/status` | `Bearer` auth. Body = the heartbeat JSON. Response `{config, next_poll_s, server_time, wake_at?}`. Firmware saves `config.sleep_interval_s`, updates the clock, and uses a valid `wake_at` for this sleep. `next_poll_s` remains the relative fallback. |
| `POST /api/v1/device/<id>/log` | `Bearer` auth. Uploads a bounded plain text log when the status response contains `logs: {upload: true}`. |

The `device_token` is persisted to NVS on first pairing; later wakes go straight to the frame GET. A
`401` or `403` on a frame or status request wipes the token and forces re-pairing. A relative `url`
in the frame response is resolved against the server origin.

REST reuses connections within a wake when the scheme, host and port match and the
server permits persistent connections. Image requests do not carry the device token
or pairing headers. A closed connection can retry a GET once, while POST requests
are not automatically replayed. All connections close before painting and sleeping.

## Device logs over REST

On servers with device log collection, the device page offers **Logs** after the next REST
status check. Choose 1, 5 or 20 wakes to collect logs. Collection works over HTTP and HTTPS
and starts at the next normal wake or button wake. It does not wake a sleeping frame remotely.
MQTT and cloud relay do not upload logs in this version.

The firmware keeps a 3 KiB tail of application logs in retained RAM, with no flash writes.
An upload can include the unsent tail of the previous wake and the current wake. This helps
capture painting and sleep messages, which happen after the network connection closes.
Old entries are overwritten as the buffer fills, and removing power clears the buffer.
These are recent diagnostic messages, not a complete serial recording or crash backtrace.

REST status adds `logs: {schema: 1, ring_bytes: 3072}` and, when needed, a `diag` report for
display failures, panics, watchdog resets or brownouts. Reports remain pending until a status
request succeeds. A painting failure is normally reported on the next connected wake.
Tesserae can request logs automatically after a failure when that server setting is enabled.
Servers without this feature continue using the normal frame and status exchange.

Each requested upload adds one POST with a 10 second network timeout and no automatic retry
or redirects. A failed upload preserves pairing, leaves retained log bytes eligible for a
later request, and keeps the normal sleep schedule. Collection temporarily adds network time
and memory use, so stop collection when troubleshooting is finished.

Captured messages redact bearer tokens, known credential fields, URL credentials and URL
queries. Network names, addresses and other diagnostic details can remain. Review downloaded
logs before sharing them. Tesserae stores accepted uploads on the server and controls retention.

## REST wake timing

When Tesserae sends `wake_at`, the frame calculates the remaining time just before sleep,
after painting and waiting for button release. For example, a target 900 seconds away followed
by a 20 second paint leaves about 880 seconds to sleep. The target applies to this wake only.

Enable **Synchronized wake** on the device page in Tesserae to use clock alignment. The server
also supplies absolute targets when sleeping through quiet hours. Without a target the frame
uses `next_poll_s`, or the saved interval when no valid status response arrives. Missing,
invalid, expired, or implausibly late targets use that same fallback. Targets less than
30 seconds away also use the fallback to preserve the minimum sleep interval.

REST responses supply the clock through HTTP `Date` and JSON `server_time`. Successive normal
timer wakes estimate clock drift, smooth it, and adjust the sleep timer by at most 6 percent.
Drift correction can still apply to relative sleep when Synchronized wake is off.
The estimate stays in RTC memory during deep sleep and clears after a reset. Button wakes do
not train it. Very short samples and large clock jumps are excluded. No extra requests or
flash writes are needed. Network latency and timestamps rounded to seconds still limit precision.

This affects normal REST sleep only. MQTT, cloud relay, manual Bluetooth photos, low battery
checks, brownout recovery and setup retries keep their existing sleep behavior. Alignment targets
the wake time. Connecting and painting still take time after waking, and Tesserae may request an
earlier wake to account for that.

## MQTT contract

One broker session per wake. Topics live under `tesserae/<device_id>/` (`device_id` from the
portal, or `picpak-<mac3>` when left blank; same fallback as REST):

| Topic | Direction | Payload |
| --- | --- | --- |
| `frame/bin` | server → device, **retained** | URL of the current frame binary, either a bare URL or `{"url": …}` JSON, both accepted |
| `config` | server → device, retained | `{"sleep_interval_s": N}` (validated 30 s to 7 d, saved to NVS) |
| `status` | device → broker, retained, QoS 1 | the heartbeat JSON above |

On each wake the frame connects to the broker, subscribes to both incoming topics and waits
up to eight seconds for the retained frame message. Username and password are optional.
The client supports `mqtts://`.

If the URL matches the last painted image, the frame skips the download. Otherwise it fetches
the image over HTTP(S) and validates the [frame format](#frame-format). It publishes the
heartbeat, disconnects from the broker and turns off Wi-Fi before painting any new image.

There is no pairing token on MQTT: the retained heartbeat is what makes an unclaimed frame appear
under Tesserae's **Settings → Devices** for the admin to claim. The session carries a
**non-retained** last-will (`{"state":"offline"}`) so an ungraceful drop is visible to live
subscribers without ever clobbering the retained heartbeat. Wakes that find the broker down keep
the last image and retry on the next cycle; the frame never blanks.

## Manual Bluetooth photos

In compatible Tesserae Companion, enter Bluetooth maintenance and select **Manual (Bluetooth)**
as the Screen Mode. This authorizes the phone to send photos locally. Close maintenance,
then press the frame's button with Companion open to send a photo. No Tesserae server or
WiFi connection is needed for this mode.

Bluetooth is active only during a requested session. Between sessions the frame sleeps,
with a silent daily battery check. Return to **Automatic (Wi-Fi)** in maintenance to resume
server updates using the saved connection settings. See [Bluetooth maintenance](ble-maintenance.md)
and [manual photo operation](ble-photo.md) for session limits and app compatibility.
