# Chroma 16

[← PicPak × Tesserae](../README.md)

Chroma 16 is an experimental photo mode for the four-colour PicPak. Multiple passes
produce 16 shades. Allow about 30 seconds for a refresh.

## Choose a calibration profile

On a verified `060101` panel, open **Calibration** after the first check-in with a compatible
Tesserae server. Select **Chroma 16 · Photo (~30 s)** and start with
**Profile A** under **Colour calibration**. Save and send a photo.
Compare the same photo with **Profile B** or **Profile C** without changing
the adjustments. Choose Native, 5 s or 10 s to return to four colours.

The setup portal marks Chroma 16 as experimental. It is available for Local
REST, Relay and MQTT. Support for the Cloud connection is in development.
Choosing Cloud while Chroma is selected preselects Native. You can also
choose 5 s or 10 s before saving.

## Panel compatibility

Fresh installs start in **Native**. The experimental modes require two matching reads of
panel ID `060101`. The frame remembers a verified ID across deep sleep and checks again on reset.

On upgrade, a supported panel keeps its saved mode, including older fast-refresh settings.
A confirmed different ID switches the saved mode to Native. If the ID cannot be verified,
the PicPak uses Native temporarily, keeps the saved choice and retries on the next wake.
In both cases, the setup portal offers only Native and the PicPak reports the restricted
capability to Tesserae at its next check-in.

## Mode changes and Bluetooth

The device reports its choice on check-in. Each change increments the revision. The newer choice
wins, with the server deciding ties. A relay or MQTT update may need another
wake. A queued 16-colour frame is skipped in four-colour mode.

In Manual mode a compatible Companion can [send a PPC1 photo over Bluetooth](ble-photo.md#operation).
Select Chroma 16 in Maintenance and choose the calibration profile on the phone.
Older Bluetooth senders and built-in screens keep their 2-bit format. In Chroma mode
the firmware maps those pixels directly to four shared shades on each pass.
The setup network starts after the screen refresh.

## How Tesserae sends an image

Tesserae uses the selected profile to dither the photo with Perceptual Direct Binary
Search (DBS). The PicPak receives a 60,012-byte frame. A 12-byte header precedes
60,000 bytes of 4-bit shade indices, two per byte, left pixel first, bottom row first.
The header contains `PPC1`, one ASCII shade mapping (`A` or `B`), three zero bytes
and a little-endian CRC32 of the first eight bytes followed by the pixel data.
Profiles A and C use mapping `A`. Profile B uses mapping `B`.

The PicPak checks the frame and requires panel ID `060101`. It paints a native
base image and 20 PLL07 passes using the embedded `picpak_chroma.bin`, with
no separate white clear. Refresh time varies with the panel and temperature.

See [four-colour frame format](tesserae.md#frame-format) and [Bluetooth photo transfers](ble-photo.md).
