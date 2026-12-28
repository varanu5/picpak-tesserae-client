# Installation and recovery

[← PicPak × Tesserae](../README.md)

[Back up](#back-up-the-stock-firmware) · [Flash](#flash-the-release-build) · [Set up](#first-boot-and-the-setup-portal) · [Restore stock](#restoring-the-stock-firmware) · [Reset settings](#reset-saved-settings)

**First installation from stock?** Use a USB-C data cable and allow several hours for a verified
backup. You need a computer for the backup and flash, then a phone for setup.

**Already running this firmware?** [Update in the browser](https://picpaktesserae.pages.dev)
with **Update and keep my settings**. If the option is unavailable, stop and check the installed
version and layout before proceeding. A fresh install clears saved settings and pairing.

> ⚠️ **Never `erase_flash` this board.** A full chip erase of the 32 MB part fails partway and
> leaves the device half-wiped (recovery: just flash again, since small region writes work). No separate full erase
> is needed. Flashing erases only the regions being written. To clear saved settings, see
> [Factory reset](#reset-saved-settings).

**Tested configuration: hardware rev v0.0.1, official firmware v1.1.11.** On this unit the
ESP32-C3's security eFuses are **not burned** (no Secure Boot, no Flash Encryption, USB
download mode unlocked), which is what makes the backup, this firmware, and a later stock
restore possible at all. eFuses are one-time-programmable: if the manufacturer ever ships
units (or an update that burns fuses) with these protections enabled, none of this will
work. If unsure, check first. `espefuse.py --chip esp32c3 -p <PORT> summary` should
show Secure Boot and Flash Encryption disabled before you proceed.

## Back up the stock firmware

> This is the long, one-time step: two reads of your own device, followed by a checksum
> comparison. The actual firmware flashing afterwards takes about two minutes.

**Your own backup is the only way back to stock.** The web flasher cannot create it.
Use `esptool` from the command line. Before starting, plug the frame directly into
your computer with a USB-C data cable, close any serial monitor and prevent the computer
from sleeping. Keep the frame connected until both reads finish.

### Install esptool

`esptool` is the small tool that reads and writes the frame's memory. Install it once. **Pick the
one line for your computer and ignore the others:**

- **macOS**: run `brew install esptool`
- **Windows**: install [Python](https://python.org/downloads) (**tick "Add python.exe to PATH"**
  during setup), then run `pip install esptool`
- **Linux**: run `pipx install esptool` (or your distro's package, e.g. `apt install esptool`)

The examples below use the esptool v4 spelling, `esptool.py`. Esptool v5 still accepts
these commands with deprecation warnings. If your installation provides `esptool` instead,
replace `esptool.py` with `esptool` in each command. On Windows you can also use
`py -m esptool`. See Espressif's [v5 migration guide](https://docs.espressif.com/projects/esptool/en/latest/esp32/migration-guide.html).

<details>
<summary><b>Didn't work, or want no Python at all? Other install methods & command names</b></summary>

- **Standalone binary (no Python needed)**: grab it from
  [esptool releases](https://github.com/espressif/esptool/releases) (`esptool-*-macos*.zip`,
  `esptool-*-windows-amd64.zip`, or `esptool-*-linux-amd64.zip`), unzip, and run the binary
  directly. The command name is then `./esptool` (macOS/Linux) or `esptool.exe` (Windows), run
  from the unzipped folder.
- **macOS note**: Homebrew bundles its own Python; a plain `pip install esptool` into Homebrew's
  Python fails with `externally-managed-environment`, which is why `brew install esptool` is
  recommended above.
- **Windows note**: Windows Python has no `externally-managed` restriction, so `pip install`
  just works. If `python` isn't found, use `py -m pip …` and `py -m esptool …`.
- **Linux note**: a distro-managed Python also rejects a bare `pip install`, so prefer `pipx`.

All of these are the same tool; `esptool.py`, `python -m esptool`, `./esptool`, and `esptool.exe`
are interchangeable in every command below.

</details>

### Find the USB port

- **macOS**: `ls /dev/cu.usbmodem*` (e.g. `/dev/cu.usbmodem1101`).
- **Linux**: `ls /dev/ttyACM*` (e.g. `/dev/ttyACM0`).
- **Windows**: Device Manager → Ports (COM & LPT) → **"USB Serial Device (COMx)"**; use `COM<x>`.

The number changes when you replug into a different USB port, so re-check rather than reusing last
time's name.

### Read the lower 16 MiB twice with `--no-stub`

> ⚠️ **`<PORT>` is a placeholder; don't paste it literally.** Replace it with your actual port from
> the step just above (e.g. `/dev/cu.usbmodem1101` on a Mac, `/dev/ttyACM0` on Linux, `COM5` on
> Windows). If you leave `<PORT>` in, the command fails.

Do not unplug or reset the frame between reads. The first command leaves it in the ROM loader,
and the second reads without starting the installed firmware.

**macOS / Linux:** run this chained command. The second read starts automatically only if
the first succeeds. Replace both occurrences of `<PORT>` with the same port.

```sh
esptool.py --chip esp32c3 -p <PORT> -b 921600 --no-stub --after no_reset read_flash 0x0 0x1000000 stock_backup_1.bin && \
esptool.py --chip esp32c3 -p <PORT> -b 921600 --no-stub --before no_reset read_flash 0x0 0x1000000 stock_backup_2.bin
```

**Windows (PowerShell or Command Prompt):** run these commands **one at a time**.
Continue to the second only after the first succeeds. Replace both occurrences of `<PORT>`
with the same port, for example `COM5`.

```sh
esptool.py --chip esp32c3 -p <PORT> -b 921600 --no-stub --after no_reset read_flash 0x0 0x1000000 stock_backup_1.bin
esptool.py --chip esp32c3 -p <PORT> -b 921600 --no-stub --before no_reset read_flash 0x0 0x1000000 stock_backup_2.bin
```

### Verify that both hashes match

Compare both files to check that the reads produced identical data.

- **macOS**: `shasum -a 256 stock_backup_1.bin stock_backup_2.bin`
- **Linux**: `sha256sum stock_backup_1.bin stock_backup_2.bin`
- **Windows (PowerShell)**: `Get-FileHash stock_backup_1.bin, stock_backup_2.bin -Algorithm SHA256`
- **Windows (Command Prompt)**: `certutil -hashfile stock_backup_1.bin SHA256` (repeat for file 2)

**If the hashes differ, stop.** Repeat both reads without restarting the frame between them.
Once the hashes match, keep a copy of the backup and its checksum somewhere safe.
You can now [flash the release build](#flash-the-release-build).

The `--after no_reset` / `--before no_reset` flags above are what make that possible. If esptool
is allowed to reset the chip between the two reads (its default), the frame boots, wakes, and
repaints — which rewrites its photo cache (the `framestore` partition) and can touch saved
settings. Those changed bytes can make the dumps differ even when both reads succeeded.
Keeping the chip in the ROM loader across both reads stops the firmware from running in between, so
the bytes stay put.

> **esptool v4 vs v5:** the underscore spelling above (`read_flash`, `no_reset`, `esptool.py`) works
> on **both** v4 and v5. On v5 it just prints a harmless deprecation warning. v5's own native
> spelling uses hyphens (`read-flash`, `--after no-reset`, and the `esptool` command without `.py`),
> but that hyphen form does **not** work on v4, so the underscores shown here are the safe choice if
> you're not sure which version you have.

**Why 16 MB when the chip says 32?** On the tested unit, the flash identifies itself as 32 MB,
but two full dumps showed the upper half reading back as a **mirror of the lower half**.
Its stock partitions all sit below 16 MiB, and restoring the lower-16 MiB backup was verified
to boot stock. This firmware and its installer use only that lower 16 MiB. Never *write* anything above the 16 MB boundary,
because on this chip such writes can wrap around and corrupt the bootloader.

**Why `--no-stub`?** esptool's default *stub* flasher is unreliable for large transfers on
this flash chip (it can report success while the data is actually corrupt), so the backup
must go through the ROM loader instead. The ROM loader moves data in small acknowledged
chunks, so **expect a long wait of roughly 1.5 to 2 hours per read**; a higher baud rate won't
help (this board's native USB ignores it). Keep the frame plugged in and prevent your
computer from sleeping.

The backup is **per-device**. The stock settings region at `0x9000` holds factory data unique to your unit
(including the stock device identity), and a fresh install clears it, so
someone else's backup or a shared stock image cannot fully restore your frame.

## Flash the release build

In Chrome or Edge on a computer, open the [web flasher](https://picpaktesserae.pages.dev)
and choose **Connect frame**. Select the PicPak USB port. Choose **Fresh install / factory reset**
only for a first install or a deliberate reset. For updates, select **Update and keep my settings**.
Click **Install** and wait for completion. On a fresh install, continue to
[first boot](#first-boot-and-the-setup-portal).

### Manual flashing

Download the [firmware release package](https://github.com/varanu5/picpak-tesserae-client/releases).
Use the [esptool installation steps](#install-esptool) if needed.

Version 0.9.9 and later use the layout below. Use a browser installer that supports this layout
to migrate an older device. Update preserves settings and pairing. Fresh install
clears settings and opens setup. The firmware package contains individual images,
`manifest.json` and `SHA256SUMS`. Use all files from the **same release**, and run the commands
from the extracted package folder. Do not use an older combined image for this migration.
The browser may offer a different release from the source checkout, so check its displayed version.

Before a manual flash, compare the downloaded files with the release's `SHA256SUMS`.
On macOS run `shasum -a 256 -c SHA256SUMS`, or on Linux run `sha256sum -c SHA256SUMS`.
On Windows, use `Get-FileHash *.bin -Algorithm SHA256` in PowerShell and compare each hash
with its entry in `SHA256SUMS`. Stop if any file is missing or a checksum differs.

| File | Flash offset | Purpose |
| --- | --- | --- |
| `bootloader.bin` | `0x0` | Bootloader with future OTA rollback support |
| `partition-table.bin` | `0x8000` | New layout |
| `nvs_blank.bin` | `0x9000` | Fresh install only. Omit when updating |
| `ota_data_initial.bin` | `0x10000` | Select slot A after installation |
| `picpak-tesserae-client.bin` | `0x20000` | Application in slot A |
| `ota_1_blank.bin` | `0x420000` | Clear the inactive slot header so stale firmware cannot boot |

The layout reserves two 4 MiB application slots, 64 KiB for future crash diagnostics,
and 7.8125 MiB for future photo storage. NVS remains at `0x9000`, size `0x6000`.
OTA downloads and offline photo storage are not implemented yet. Firmware images must fit
within one 4 MiB slot. All partitions remain below 16 MiB.

The migration needs the bootloader, partition table, application and boot selection files
together. An application written at the old `0x10000` address will not work with this layout.
The browser installer writes and verifies the application first, then updates the boot layout,
clears the inactive slot header and resets boot selection. The command-line examples below
write the same files, but do not provide that application-first ordering. Let the complete
command finish before disconnecting. If interrupted, repeat the full command.

After a successful installation, these release files select slot A, including when a device
previously ran from slot B. The reserved photo area is not written by these commands, but its
location changed in 0.9.9. Storage from an older layout is not migrated.

**Finding the port:** the C3's native USB-Serial-JTAG shows up as `/dev/cu.usbmodem*` on macOS
(`/dev/ttyACM*` on Linux; on Windows as "USB Serial Device (COMx)" under Device Manager →
Ports (COM & LPT), use `COM<x>`). List it with `ls /dev/cu.usbmodem*`. The number encodes the
USB port/hub position, so it **changes when you replug into a different port**; re-check it
rather than assuming last time's name.

Update an existing PicPak custom firmware installation, keeping saved settings
(replace `<PORT>` with the actual serial port):

```sh
esptool.py --chip esp32c3 -p <PORT> -b 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_size 16MB --flash_freq 80m 0x0 bootloader.bin 0x8000 partition-table.bin 0x10000 ota_data_initial.bin 0x20000 picpak-tesserae-client.bin 0x420000 ota_1_blank.bin
```

For a **fresh install**, including the first installation from stock, use the command below.
It clears saved settings and pairing. Back up the stock firmware first.

```sh
esptool.py --chip esp32c3 -p <PORT> -b 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_size 16MB --flash_freq 80m 0x0 bootloader.bin 0x8000 partition-table.bin 0x9000 nvs_blank.bin 0x10000 ota_data_initial.bin 0x20000 picpak-tesserae-client.bin 0x420000 ota_1_blank.bin
```

Neither command requires a full chip erase. **Downgrading to a release before 0.9.9** needs
that release's complete matching bootloader, partition table and application at its original
addresses. Use its installation instructions, not the commands above. Flashing only an old
application at `0x10000` corrupts the current layout. Saved settings may also be incompatible
with an older release, so preserving NVS does not guarantee a working downgrade.

If the connection drops or fails to sync, use a different USB-C **data** cable and a direct
port (no hub); the baud rate doesn't matter on this board's native USB. *"The port is busy or
doesn't exist"* means something else holds the port, usually an open serial monitor; close it
and re-run.

The manufacturer's update tools do not support this custom firmware. Restore your own stock
backup to return to the manufacturer's firmware and partition layout.

## First boot and the setup portal

Set up Wi-Fi and the server in the frame’s setup portal (`firmware/main/provisioning.c`). Public builds contain no preset WiFi, REST or MQTT credentials and are built
without `secrets.h`. Setup opens automatically when no WiFi network is saved, or on demand
when you [hold the button for about 20 seconds](../README.md#button-controls). The portal also lets you pick a
**display mode** of **Native (default)**, 5 s, 10 s or Chroma 16. A fresh installation with
no saved refresh setting uses Native for the first setup screen and preselects Native in the
portal. The 5 s, 10 s and Chroma 16 modes require two matching reads of panel ID
`060101`. The firmware remembers a verified ID across deep sleep and checks again on reset.

On upgrade, a supported panel keeps its saved mode, including older fast-refresh settings.
A confirmed different ID switches the saved mode to Native. If the ID cannot be verified,
the PicPak uses Native temporarily, keeps the saved choice and retries on the next wake.
In both cases, the setup portal offers only Native and the PicPak reports the restricted
capability to Tesserae at its next check-in.

Each frame shows its setup network name on the display. `XXXX` is the last four
hexadecimal characters of its WiFi station MAC address, for example `27CC`.
The name stays the same after restarting or clearing settings. The suffix distinguishes most
nearby frames, but two devices can still share the same last four MAC characters. Scan the QR code on
the left with your phone to join this network, or enter the displayed name and
password manually. If the setup page does not open, visit `http://192.168.4.1`
after joining. The QR contains only the setup network details.

Join **`Tesserae-Setup-XXXX`** with password `tesserae`. Stay connected even if your phone
reports no internet access. Choose a [connection](tesserae.md#transport-modes).
For **Local REST**, enter the following details.

- **WiFi** network + password. A blank password keeps the saved password only when the
  network name is unchanged. For a different open network, leave the password blank.
- **Server URL**: the Tesserae server, either its LAN IP or `<host>.local:8765` (the C3 resolves
  `.local` via mDNS on the same network). For HTTPS, use the hostname covered by the
  certificate, with DNS that resolves from the frame's network. A private LAN address behind
  that hostname works, and the server does not need to be publicly reachable. The certificate
  must chain to the firmware's trusted CA bundle, such as Let's Encrypt. Self-signed
  certificates are not supported.
- **Device ID** *(optional)*: a custom name (`kitchen`, no required prefix, validated `^[a-z][a-z0-9_-]{1,31}$`); blank
  auto-derives `picpak-<mac>`. This is the id the device claims and shows in Tesserae.
- **Pairing code** *(optional)*: a 6-digit code from Tesserae's **Pair new device** to self-claim
  without an admin click; blank uses the discovery flow (admin clicks **Register**).

Select **Save & restart**. The frame checks its connection once after restarting. If WiFi fails, or the selected
Tesserae server, MQTT broker or cloud relay connection cannot be confirmed, the setup screen
and portal reopen with a message explaining what to check. After the connection attempt,
an unclaimed Local REST device shows **Register device** with **Settings > Devices**
instructions; a confirmed pairing shows **Connected** while waiting for its first picture.
A device waiting to be claimed, relay pairing still pending, or a connection with no image
yet does not count as a failure. REST token renewal
continues on the next wake without reopening setup. Cloud relay keeps its existing
revocation check across two wakes.

This automatic check runs only after saving setup. A service outage during that initial
attempt can also reopen the portal. Later WiFi or service outages keep the saved settings
and use the normal sleep and retry cycle. If the portal times out without another save,
the frame also returns to normal retries. Hold the button for about 20 seconds to reopen
setup manually. MQTT checks broker acceptance, and cloud relay checks the relay connection.
Neither can confirm that the Tesserae server behind it is online.

The portal shuts down after **10 minutes with no phone connected**. This idle timer pauses
while a phone remains associated. After a timeout the frame sleeps for 15 minutes. If no
WiFi network is saved, the next wake opens setup again. If settings are already saved, the
next wake retries them instead. A 20 second hold opens setup manually. The e-paper setup
screen remains visible while the setup WiFi is off. With saved settings, the next
successful network cycle restores the server image even if that image has not changed.

### HTTPS and reverse proxies

For HTTPS behind NGINX, Caddy or another reverse proxy, check Tesserae's **Public URL**
if downloads fail after a successful connection. Set it to the HTTPS address reachable by
the frame, including a nonstandard port if needed, without a trailing slash. The image URL
must return the image directly. Image downloads do not follow redirects. Configure
the final HTTP or HTTPS server address: API redirects are accepted only within the
same scheme, hostname and port, so authentication cannot be forwarded elsewhere.
Normal certificate renewal does not require re-pairing, provided the hostname and trusted
certificate chain remain valid.

### Finding the frame on your network

On the LAN the frame advertises its DHCP hostname as its **device id** (e.g. `picpak-red`; the
router's client list matches Tesserae's device list; `_` becomes `-`). An unnamed frame advertises
`tesserae-picpak-<mac>` (last three MAC bytes) so multiple PicPaks stay distinguishable.

## Restoring the stock firmware

Flash your `stock_backup_1.bin` back at offset `0x0`, but **not** as one monolithic stub-mode
write (it silently fails to persist on this chip). Two ways that work, **both
hardware-verified**:

- **ESP Launchpad** (easiest): <https://espressif.github.io/esp-launchpad/> in Chrome/Edge,
  DIY tab → add the backup at address `0x0` → flash.
- **esptool with `--no-stub`**:

  ```sh
  esptool.py --chip esp32c3 -p <PORT> --no-stub write_flash --flash_size 16MB 0x0 stock_backup_1.bin
  ```

  Unlike the backup, the restore is **fast, about 5 to 10 minutes total**. It starts with a
  silent `Erasing flash...` phase of a minute or two with no progress output. **It looks
  stuck; it isn't. Don't unplug.** Then the write runs with a progress counter and ends with
  `Hash of data verified` (esptool confirming the data actually persisted).

  The check that matters is the boot: if the frame comes up running stock, the restore worked.
  If it doesn't boot, or the write fails partway, re-enter bootloader mode (unplug → hold the
  button → replug while holding → release when the port appears) and re-run with the same
  backup; repeating is safe.

## Reset saved settings

For a PicPak already running Tesserae, **Fresh install / factory reset** in the
[web flasher](https://picpaktesserae.pages.dev) reinstalls the firmware and clears settings.
The command below clears Wi-Fi, server settings and pairing while keeping the installed
Tesserae firmware. The frame returns to the setup portal on restart.

> [!WARNING]
> **Never run this command on stock firmware.** The same region contains the original
> settings and unique device identity. Erasing it loses that data unless you have your own backup.

```sh
esptool.py --chip esp32c3 -p <PORT> erase_region 0x9000 0x6000
```
