# TinyCanvas CYD

A tiny stylus drawing pad for the ESP32-2432S028R / CYD 2.8 "Cheap Yellow Display".

Draw with the resistive touchscreen, pick colors, change brush size, clear the canvas, and upload drawings directly to Google Drive through a Google Apps Script web app.

## Hardware

- ESP32-2432S028R / CYD 2.8
- ILI9341 320x240 display
- XPT2046 resistive touchscreen
- Wi-Fi network reachable by ESP32, usually 2.4 GHz

## Features

- Stylus drawing canvas
- Color palette with white, red, yellow, green, cyan, blue, and magenta
- Adjustable brush size: `S`, `M`, `L`
- Clear button
- Save button that uploads a BMP to Google Drive

## Arduino Dependencies

- ESP32 board package by Espressif
- `TFT_eSPI`
- `XPT2046_Touchscreen`

This sketch expects `TFT_eSPI` to use the CYD pin setup from `TFT_User_Setup_CYD.h`.

## Setup

1. Copy `TinyCanvas_CYD/secrets.example.h` to `TinyCanvas_CYD/secrets.h`.
2. Fill in your Wi-Fi name, Wi-Fi password, Apps Script `/exec` URL, and upload token.
3. Configure `TFT_eSPI` for the CYD pins.
4. Compile for `ESP32 Dev Module`.
5. Upload to the CYD.

## Google Drive Upload

The upload path is:

```text
CYD -> Wi-Fi -> Google Apps Script web app -> Google Drive folder
```

See `docs/google-drive-apps-script.md` for the Apps Script receiver.

## Recovery

If you want to restore another firmware, flash it again with `esptool` or Arduino IDE. The CYD runs whatever firmware was most recently uploaded.
