<h1 align="center">PicPak × Tesserae</h1>

<p align="center">
  Open-source firmware for the 4.2-inch PicPak.<br>
  Display photos, weather, calendars and dashboards on e-paper.<br>
  Get automatic updates from Tesserae or send photos from your iPhone over Bluetooth.
</p>

<p align="center">
  <strong><a href="#installing-the-firmware">First install</a></strong> ·
  <strong><a href="https://picpaktesserae.pages.dev">Open the web flasher</a></strong> ·
  <a href="#display-modes">Chroma 16</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="CHANGELOG.md">Release notes</a>
</p>

> [!IMPORTANT]
> **Coming from the factory firmware?** [Back up your own PicPak](docs/installation.md#back-up-the-stock-firmware)
> before flashing. You need that backup to restore the original firmware and your frame’s unique identity.
> The web flasher cannot create it. **Never run a full chip erase (`erase_flash`).**

**Updating an existing Tesserae installation?** [Open the web flasher](https://picpaktesserae.pages.dev)
in Chrome or Edge, connect your frame and select **Update and keep my settings**.
This preserves your Wi-Fi, server settings and pairing. If the option is unavailable,
[check the installed version](docs/installation.md#flash-the-release-build) before continuing.

## Installing the firmware

You’ll need a computer running macOS, Windows or Linux, a USB-C **data** cable and a phone for setup.
For automatic updates, have your 2.4 GHz Wi-Fi details and your [Tesserae](https://github.com/dmellok/tesserae)
server or Tesserae Cloud account ready. For photos without a server, see
[Manual Bluetooth mode](#connection-options).

### Step 1: Back up the stock firmware (required)

Follow the [backup guide for macOS, Windows or Linux](docs/installation.md#back-up-the-stock-firmware).
Allow several hours for two reads. **Check that both hashes match** and keep the verified backup
somewhere safe. You only need to do this once per frame, while it still runs the factory firmware.

### Step 2: Flash the release build

1. Connect the PicPak directly to your computer with the USB-C cable.
2. Open the **[web flasher](https://picpaktesserae.pages.dev)** in Chrome or Edge on your computer.
3. Tap the button to wake the frame if needed. Click **Connect frame** and select its USB port.
4. For a first install, choose **Fresh install / factory reset**. This clears settings and pairing.
5. Check the version shown, click **Install** and leave the cable connected until flashing finishes. Allow about two minutes.

Prefer the command line? [Download the release files](https://github.com/varanu5/picpak-tesserae-client/releases)
and follow the [manual flashing instructions](docs/installation.md#manual-flashing).

### Step 3: First boot and the setup portal

1. Wait for the setup screen to finish refreshing. Scan the Wi-Fi QR code or join the
   `Tesserae-Setup-XXXX` network shown on your frame. The password is `tesserae`.
2. Stay connected even if your phone reports no internet. If setup doesn’t open, visit
   [192.168.4.1](http://192.168.4.1) while connected to the frame.
3. Enter your **2.4 GHz Wi-Fi** details and choose a [connection](#connection-options).
   For a server on your home network, select **Local REST** and enter its address,
   for example `http://tesserae.local:8765`. Leave **Native** selected for your first photo.
4. Tap **Save & restart**. For Local REST without a pairing code, open **Settings → Devices**
   in Tesserae and click **Register** next to your PicPak.
5. Send a photo from Tesserae. Tap the button briefly to check for it now, or wait for
   the next scheduled wake. The initial interval is 15 minutes.

<p align="center">
  <img src="screenshots/picpak.jpeg" alt="PicPak showing a Tesserae weather dashboard" width="460">
</p>

## Display modes

Choose a mode in the setup portal or under **Calibration** in a compatible Tesserae server.
The frame syncs your choice when it checks in.

| Mode | Colours | When to use it |
| --- | --- | --- |
| **Native** (default) | 4 | Everyday use with the panel’s built-in refresh |
| **5 s** | 4 | Fastest updates. Colours may look softer. |
| **10 s** | 4 | Try this if 5 s looks too soft on your screen. |
| **Chroma 16** (about 30 s) | 16 shades | Photos with smoother transitions between colours |

The three experimental modes require a verified panel ID of `060101`.
Refresh times vary with the panel and temperature.

**Trying Chroma 16?** Use a compatible self-hosted server over Local REST, Relay or MQTT,
or this experimental build with a [PPC1-capable Bluetooth sender](docs/ble-photo.md#operation).
Start with **Profile A** under **Colour calibration**. Save and send a photo.
Compare the same photo with **Profile B** and **Profile C**, keeping the adjustments
unchanged. Pick the one that looks best on your frame. [More about Chroma 16](docs/chroma.md)

## Button controls

Start with the frame asleep. Release the button at the LED cue for the action you want.
A button press won’t interrupt a refresh or network request.

| Press | In Automatic mode |
| --- | --- |
| Quick tap and release | Wake and check for a new image |
| Hold about 1 second, release before the steady light | Request the next page in your deck or lineup |
| Hold about 5 seconds, release at the steady light | Request a refresh of the current page |
| Hold about 10 seconds, release when the light pulses | Open [Bluetooth maintenance](docs/ble-maintenance.md) |
| Hold about 20 seconds, release when the light flashes rapidly | Reopen setup to change Wi-Fi, connection or display mode |

Page and refresh requests work over Local REST, Cloud and Relay. MQTT skips these actions.
In **Manual (Bluetooth)** mode, a short press opens a photo transfer session.

## Connection options

| I want to… | Choose | What you need |
| --- | --- | --- |
| Use my own server at home | Local REST | Server URL and an optional six-digit pairing code |
| Use Tesserae’s hosted service | Cloud | Eight-digit claim code from Tesserae Cloud |
| Reach my home server from another network | [Relay](docs/tesserae.md#cloud-relay-remote-panels) | Relay URL and a pairing code from your server |
| Use my existing MQTT setup | [MQTT broker](docs/tesserae.md#mqtt-contract) | Broker address and credentials |
| Send photos directly from my iPhone | [Manual (Bluetooth)](docs/ble-photo.md#operation) | Tesserae Companion, no server required |

The first four options appear in the setup portal. For Bluetooth photos, open
[Bluetooth maintenance](docs/ble-maintenance.md), connect in Tesserae Companion and
choose **Screen Mode → Manual (Bluetooth)**. Close maintenance, then press the frame’s
button with the app open. Choose **Automatic (Wi-Fi)** in maintenance to resume scheduled updates.

## FAQ

<details>
<summary><strong>Do I need to run my own server?</strong></summary>

You can use Tesserae Cloud for automatic updates or send photos directly from
Tesserae Companion over Bluetooth. Chroma 16 works with the experimental Bluetooth
extension or a compatible [self-hosted Tesserae server](https://github.com/dmellok/tesserae).

</details>

<details>
<summary><strong>Can I go back to the original PicPak firmware?</strong></summary>

Yes, with the verified backup from this exact frame. Follow the
[stock restoration guide](docs/installation.md#restoring-the-stock-firmware).
A factory reset in the web flasher clears settings and leaves Tesserae installed.

</details>

<details>
<summary><strong>Will updating erase my settings?</strong></summary>

Choose **Update and keep my settings**. If it’s unavailable, stop and check the
[installation guide](docs/installation.md#flash-the-release-build) before proceeding.
**Fresh install / factory reset** clears Wi-Fi, server settings and pairing.

</details>

<details>
<summary><strong>Why can’t my computer see the frame, or why did USB disconnect?</strong></summary>

The USB port disappears during deep sleep. Tap the button to wake the frame.
If the port still doesn’t appear, try a data cable and a direct USB port.
Close any serial monitor before flashing. For logs, the web flasher’s **Monitor log**
reconnects when the frame wakes.

</details>

<details>
<summary><strong>I can see the setup QR code. Why is the Wi-Fi network missing?</strong></summary>

E-paper keeps showing the QR code after the setup network turns off. The portal times
out after 10 minutes without a connected phone. Hold the button for about 20 seconds,
release at the rapid flashes and wait for the screen refresh to finish before joining.

</details>

<details>
<summary><strong>How do I change Wi-Fi after moving the frame?</strong></summary>

Hold the button for about 20 seconds to reopen setup, or use
[Bluetooth maintenance](docs/ble-maintenance.md) to change Wi-Fi.
After initial setup, a lost connection leaves the last image on screen.
The frame sleeps and retries with the saved settings.

</details>

<details>
<summary><strong>Why does it say “Waiting for your first picture”?</strong></summary>

Check that the frame is registered and that you sent a photo to the correct device.
Tap the button briefly to check again. Relay pairing can take a couple of wakes.
For a local HTTPS server, check the [server URL and proxy settings](docs/installation.md#first-boot-and-the-setup-portal).

</details>

<details>
<summary><strong>Why is Native the only display mode available?</strong></summary>

Fast refresh and Chroma 16 require panel ID `060101`. If the frame can’t verify the ID,
it uses Native and tries again on the next wake. A confirmed different ID switches the
saved mode to Native. [Panel compatibility](docs/chroma.md#panel-compatibility)

</details>

<details>
<summary><strong>Can I send 16-shade photos over Bluetooth or Tesserae Cloud?</strong></summary>

Stock 0.9.22 supports four colours over Bluetooth. This experimental build adds
16 shades over Bluetooth with an updated Companion and a verified `060101` panel.
The Cloud connection still uses four colours.

</details>

<details>
<summary><strong>How long will the battery last?</strong></summary>

It depends on how often the frame wakes and refreshes, and how long it spends on Wi-Fi.
Increase the wake interval in Tesserae to reduce battery use. If the low-battery screen
appears, connect a charger and briefly press the button to check recovery.
[Power measurements and battery behaviour](docs/power.md)

</details>

## Documentation

- [Installation and recovery](docs/installation.md) · [Restore factory firmware](docs/installation.md#restoring-the-stock-firmware) · [Clear saved settings](docs/installation.md#reset-saved-settings)
- [Chroma 16 and calibration](docs/chroma.md) · [Hardware and controls](docs/hardware.md) · [Power and battery](docs/power.md)
- [Tesserae integration](docs/tesserae.md) · [Device logs](docs/tesserae.md#device-logs-over-rest) · [Bluetooth maintenance](docs/ble-maintenance.md) · [Bluetooth photos](docs/ble-photo.md)

## Disclaimer

This is a pure hobby project, provided as-is with no warranty of any kind. While everything works on my own devices, I take no responsibility for any damage resulting from its use, including but not limited to bricked devices, lost photos or other data, or voided warranties. Flash and use this firmware entirely at your own risk.

This is an independent, unofficial project, not affiliated with, endorsed by, or supported by
the PicPak manufacturer. "PicPak" and related names are used only to identify the hardware this
firmware runs on; all trademarks belong to their respective owners. This repository contains
**no code, firmware, or other proprietary material from the manufacturer**: the firmware is
original work (portions modelled on the AGPL-licensed Tesserae reference client), and the
hardware interface details (pin map, panel init sequence, battery calibration) were determined
by good-faith reverse engineering of the author's own device for the sole purpose of
interoperability. The stock firmware is not distributed here; every user backs up their own
device.

## Credits

The wake state machine, REST/MQTT/heartbeat contracts, captive-portal provisioning, and NVS schema
follow Tesserae's reference client
[tesserae-device-photopainter-7.3-bin](https://github.com/dmellok/tesserae-device-photopainter-7.3-bin).
The log ring and failure-report helpers include AGPL-licensed components from
[Tesserae device firmware](https://github.com/dmellok/tesserae-device-firmware).
The panel init sequence and 4-colour packing were reverse-engineered for the PicPak's specific 400×300
BWRY hardware.

Thanks to [Janos P Toth](https://github.com/tjp) for the waveform data, panel
measurements, encoder and display driver. See the [MIT notice](THIRD_PARTY_NOTICES.md#picpak-chroma).

The register layout follows [E-paper LUT research](https://github.com/jonasniesner/epaper-lut-research) by Jonas Niesner, licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The research credits Nic Limper for the finding about ending a waveform at zero volts.

## License

AGPL-3.0-or-later. © 2026 [varanu5](https://github.com/varanu5). See [LICENSE](https://github.com/varanu5/picpak-tesserae-client/blob/main/LICENSE).
