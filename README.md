# ESP32-C3 E-Ink Slideshow

Wi-Fi upload slideshow for the Waveshare **4.01-inch e-Paper HAT (F)**,
640×400 seven-color panel, using an ESP32-C3-DevKitM-1.

## Wiring

Connect the HAT's eight-pin cable as follows:

| Waveshare HAT | ESP32-C3-DevKitM-1 |
| --- | --- |
| VCC | 5V |
| GND | GND |
| DIN | GPIO 6 |
| CLK | GPIO 4 |
| CS | GPIO 7 |
| DC | GPIO 5 |
| RST | GPIO 3 |
| BUSY | GPIO 1 |

The HAT includes voltage translation and is specified for 3.3V/5V
controllers. Do not connect VCC to a GPIO. Pin assignments can be changed in
`src/config.h`.

## Build and flash

1. Install [Visual Studio Code](https://code.visualstudio.com/) and the
   [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode).
2. Open this folder in PlatformIO.
3. Connect the board, then run **Upload**.
4. Open the serial monitor at 115200 baud if you need diagnostics.

The first boot formats LittleFS only if it cannot be mounted.

## Connect and upload

1. Join Wi-Fi network **EInk-Slideshow** with password **EINK1234**.
2. Open <http://192.168.4.1/>.
3. Upload one or more 128,000-byte `.bin` frames.

The first slide starts automatically. A refresh takes about 30 seconds. The
configured interval starts after that refresh finishes and has a minimum of
45 seconds.

## Convert an image

Install Pillow once:

```powershell
py -m pip install -r tools/requirements.txt
```

Convert a PNG or JPEG:

```powershell
py tools/convert_image.py photo.jpg
```

This center-crops to 640×400, boosts contrast and saturation, dithers to the
panel's seven colors, and creates `photo.bin`. Use `--contain` to preserve the
entire image with white letterboxing, or `--no-dither` for flat graphics.

For an even stronger look:

```powershell
py tools/convert_image.py photo.jpg --contrast 1.4 --saturation 1.7
```

The defaults are contrast `1.25`, saturation `1.45`, sharpness `1.15`, and
automatic black/white point adjustment. Each value can be overridden. Use
`--no-auto-contrast` if highlights or shadows become clipped.

## File format

Each full frame is exactly 128,000 bytes. Two horizontal pixels are packed per
byte, left pixel in the high nibble:

`0 black, 1 white, 2 green, 3 blue, 4 red, 5 yellow, 6 orange`.

This matches Waveshare's `epd4in01f` data format.
