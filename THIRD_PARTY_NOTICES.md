# Third-party notices

`firmware/main/vendor/tls_bundle.c` contains Espressif certificate-bundle code from ESP-IDF 5.4.4 and the ESP-IDF 6.1 candidate-CA verification implementation. Copyright 2018–2026 Espressif Systems (Shanghai) CO LTD. Licensed under Apache-2.0; see [license](licenses/Apache-2.0.txt). The project integration uses a separate attachment function and validates bundle entry bounds and complete issuer names. The SDK installation is unchanged.

Existing source notices for Monocypher, QR Code Generator and other bundled code remain in their respective files.

## PicPak Chroma

This notice covers the adapted 16-shade display driver
(`firmware/main/epd_chroma.c`) and the waveform rebuilt from the pulse
recipe (`firmware/main/assets/picpak_chroma.bin`).

```text
MIT License

Copyright (c) 2026 Janos P Toth

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
