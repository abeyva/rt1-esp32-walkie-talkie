# RT1 // ESP32 Wi-Fi Walkie-Talkie

**RT1** is a self-hosted, offline Push-to-Talk (PTT) walkie-talkie powered by an ESP32. It spins up its own Wi-Fi Access Point and serves a tactile, Teenage Engineering / Rabbit R1-inspired web interface—allowing up to 5 people to talk over a local network using just their phone browsers, with zero internet required.

## Features

- **100% Offline:** Runs entirely on the ESP32's local SoftAP (`192.168.4.1`). No router, SIM card, or internet connection needed.
- **Hardware Standby Toggle:** Press the ESP32's built-in `BOOT` button (GPIO 0) to toggle the server on and off.
  - **Solid LED:** Standby mode (Wi-Fi off).
  - **Slow Blinking LED:** Server active and ready for connections.
- **5-User Room with Fruit Callsigns:** Automatically assigns randomized callsigns (`MANGO`, `PEACH`, `KIWI`, `BERRY`, `CITRUS`) on every session. A 6th user is greeted with a clean `ROOM // FULL` overlay.
- **Simplex Floor Control:** True walkie-talkie behavior—only one person can hold the floor at a time. Everyone else is automatically muted until the speaker releases the PTT button.
- **Real-Time Audio Streaming:** Streams 8kHz 8-bit PCM audio over WebSockets using the browser's Web Audio API, complete with a live 12-segment VU meter and radio beep cues.

## Hardware & Software Requirements

- **Board:** Any standard ESP32 development board (uses built-in `BOOT` button on GPIO 0 and onboard LED on GPIO 2).
- **IDE:** Arduino IDE with the ESP32 board package installed.
- **Library:** `WebSockets` by Markus Sattler (install via Arduino Library Manager).

## Quick Start

1. Clone this repository and open the `.ino` file in Arduino IDE.
2. Install the **WebSockets** library by Markus Sattler.
3. Select your ESP32 board and COM port, then click **Upload**.
4. Once booted (LED will stay solid), press the **BOOT** button on the ESP32 to start the server (LED will begin blinking slowly).
5. Connect your phone or laptop to the Wi-Fi network:
   - **SSID:** `RT1`
   - **Password:** `test1234`
6. Open your browser and navigate to:
   ```text
   [http://192.168.4.1](http://192.168.4.1)
