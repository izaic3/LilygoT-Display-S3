# LilygoT-Display-S3

An offline media server for the **LilyGO T-Display-S3 with the 1.9-inch, 170 × 320 ST7789 LCD**. This is an independent port of [Jcorp Nomad 5.0](https://github.com/Jstudner/jcorp-nomad/tree/9fad8cab4d96d36701c056b09fd448f494ee5773). The ESP32-S3 creates a Wi-Fi hotspot and serves movies, shows, music, books and other files from microSD to your browser.

## Hardware

- LilyGO T-Display-S3 with 16 MB flash and 8 MB octal PSRAM. The LCD is the 8-bit parallel ST7789 model. Operation uses the physical buttons and web controls.
- A microSD card formatted as exFAT or FAT32.
- The [LilyGO SD Shield](https://github.com/Xinyuan-LilyGO/T-Display-S3#pinout) or a 3.3 V microSD breakout that exposes native SD signals. The standard board has no card slot. Use a short cable and a breakout with 10 kΩ pull-ups from CMD and DAT0–DAT3 to 3.3 V, including the unused data lines. [Espressif SD pull-up requirements](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/sd_pullup_requirements.html)

| T-Display-S3 | microSD breakout |
| --- | --- |
| 3V3 | VDD |
| GND | GND |
| GPIO11 | CLK |
| GPIO13 | CMD |
| GPIO12 | DAT0 |
| 3.3 V pull-ups only | DAT1, DAT2 and DAT3 |

The firmware mounts the card in 1-bit SDMMC mode at 20 MHz and retries at 10 MHz on mount failure.

## Flash and start

1. Use a USB data cable. Hold **BOOT** (GPIO0), tap **RST**, then release **BOOT** to enter the ESP32-S3 serial bootloader.
2. Flash the merged firmware image at offset `0x0`. Replace `PORT` with the USB serial port for the board. The image includes the bootloader, partition table and app.
   ```sh
   python -m esptool --chip esp32s3 --port PORT --baud 460800 write-flash 0x0 LilygoT-Display-S3.bin
   ```
3. With a card reader, copy the **contents** of `SD_Card_Template/` into the root of the microSD card, including the hidden `.system-ui.json` file. Add your own files to `Movies`, `Shows`, `Music`, `Books`, `Gallery` or `Files`. Optional map packs and ZIM archives use the upstream folder layout.
4. Insert the card and tap **RST**. Scan the on-screen QR code or join **T-Display-S3 Media** with the temporary password `password`. Open [http://192.168.4.1/menu.html](http://192.168.4.1/menu.html) if the portal does not open. Change the hotspot password in Admin after setup.

Use **Button 2** (GPIO14) for the media server's button actions. A tap asks the board to switch to USB card reader mode. Eject the card on your computer before tapping the button to return to media mode. In Wi-Fi Mode, holding Button 2 for three seconds switches to the device hotspot. The **BOOT** button remains the flashing control.

## Build from source

Install [Arduino CLI](https://arduino.github.io/arduino-cli/) and run these commands from the repository root. The Async WebServer dependency is included in the sketch.

```sh
index=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$index"
arduino-cli core install esp32:esp32@3.3.3 --additional-urls "$index"
arduino-cli lib install "ArduinoJson@7.3.0" "Async TCP@3.6.0" "lvgl@8.3.10" "SdFat@2.3.0"
./tools/build-firmware.sh
```

The merged image is `build/LilygoT-Display-S3.bin`. The build configures 16 MB flash, octal PSRAM, the 3 MB app layout and USB-OTG (TinyUSB) for USB card reader mode.

## Changes in this port

- Ported the LCD to the ESP32-S3's parallel i80 peripheral with DMA and kept the LVGL status screens, Wi-Fi QR code, 180° rotation and brightness adjustment. The panel's backlight has 16 brightness levels.
- Moved both media mode and USB card reader mode to the LilyGO SD Shield pinout.
- Moved in-app button actions to GPIO14 and removed the RGB status LED controls from the interface.
- Replaced the stock product marks. Firmware updates use a T-Display-S3 build over USB. Web interface updates use the matching card template. The template includes the web app and games. Bring your own media.
- Based on Jcorp Nomad at commit `9fad8cab4d96d36701c056b09fd448f494ee5773`. Port changes dated November 27, 2026.

See [LICENSE](LICENSE), [LICENSING.md](LICENSING.md) and [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). LilyGO's display initialization examples are distributed under [their MIT license](tools/screen/LILYGO-LICENSE).
