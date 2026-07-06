# TinyCanvas CYD

A kid-friendly stylus drawing pad for the ESP32-2432S028R / CYD 2.8 "Cheap Yellow Display" with direct Google Drive upload.

TinyCanvas CYD turns the common ESP32 Cheap Yellow Display into a simple touch drawing toy: draw with the resistive touchscreen, pick colors, change brush size, clear the canvas, and save drawings to Google Drive over Wi-Fi through a small Google Apps Script web app.

Keywords: `ESP32-2432S028R`, `Cheap Yellow Display`, `CYD`, `ESP32 drawing pad`, `ILI9341`, `XPT2046`, `TFT_eSPI`, `Google Drive upload`, `Arduino ESP32`.

## Why This Exists

This project is meant to be a small, understandable starter app for the CYD 2.8 display. It is simple enough for a child to use with a stylus, but complete enough to demonstrate touchscreen input, TFT drawing, Wi-Fi, HTTPS upload, and Google Drive integration on an ESP32.

## Hardware

- ESP32-2432S028R / CYD 2.8 / Cheap Yellow Display
- ESP32-WROOM-32 style module
- ILI9341 320x240 TFT display
- XPT2046 resistive touchscreen
- Wi-Fi network reachable by ESP32, usually 2.4 GHz

## Features

- Stylus drawing canvas
- Color palette with white, red, yellow, green, cyan, blue, and magenta
- Adjustable brush size: `S`, `M`, `L`
- Clear button
- Save button that uploads a BMP to Google Drive
- Google Apps Script receiver included
- No SD card required

## Screens And Controls

The bottom toolbar includes:

- Color swatches
- Brush size button: `S`, `M`, `L`
- Red `X` clear button
- `SAVE` button for Google Drive upload

## Arduino Dependencies

- ESP32 board package by Espressif
- `TFT_eSPI`
- `XPT2046_Touchscreen`

This sketch expects `TFT_eSPI` to use the CYD pin setup from `TFT_User_Setup_CYD.h`.

## Quick Setup

1. Copy `TinyCanvas_CYD/secrets.example.h` to `TinyCanvas_CYD/secrets.h`.
2. Fill in your Wi-Fi name, Wi-Fi password, Apps Script `/exec` URL, and upload token.
3. Configure `TFT_eSPI` for the CYD pins.
4. Compile for `ESP32 Dev Module`.
5. Upload to the CYD.

Typical Arduino settings:

```text
Board: ESP32 Dev Module
Upload speed: 115200
Flash size: 4MB
PSRAM: Disabled
```

## Google Drive Upload

The upload path is:

```text
CYD -> Wi-Fi -> Google Apps Script web app -> Google Drive folder
```

See `docs/google-drive-apps-script.md` for the Apps Script receiver.

The ESP32 sends a small BMP image as base64 JSON. Apps Script decodes it and saves it into your Google Drive folder.

## Notes

- Keep `secrets.h` private. It contains your Wi-Fi password and upload token.
- The public repo includes only `secrets.example.h`.
- Google Apps Script may show an "unverified app" warning for your own private script.
- ESP32 boards generally need 2.4 GHz Wi-Fi.

## Recovery

If you want to restore another firmware, flash it again with `esptool` or Arduino IDE. The CYD runs whatever firmware was most recently uploaded.
