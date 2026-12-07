# Group-3  
Repository to be used by Group-3 in the Fall '26 Embedded Software Design class.  
Members:  
- Radulic, John
- Scandlin, Jason
- Taranto, Zachary

## Overview

The system monitors user proximity and ambient conditions, accepts a
six-character password, controls a servo-operated door, and reports events
to a Flask web HMI over HTTPS.

Shared drivers are reused without modifying files under `Shared/`.
Local adapters preserve the existing wiring.

## Features

- Ultrasonic user-presence detection.
- BME280 temperature, humidity, and pressure monitoring.
- Six-character keypad password entry.
- Servo-controlled door opening and timed closing.
- Password replacement after five successful uses.
- OLED status display with proximity-based power control.
- RTC timestamps for event logging.
- HTTPS reporting of status changes and password attempts.
- Web HMI displaying the current password and event history.

Through-beam detection and Modbus TCP reporting are not implemented
in this version.

## Hardware Connections

GPIO numbers refer to Pico GPIO labels, not physical pin numbers.

| Component | Signal | GPIO |
|---|---|---|
| OLED and RTC | I2C0 SDA | GP4 |
| OLED and RTC | I2C0 SCL | GP5 |
| Servo | PWM signal | GP7 |
| BME280 | SPI1 SCK | GP10 |
| BME280 | SPI1 MOSI / SDI | GP11 |
| BME280 | SPI1 MISO / SDO | GP12 |
| BME280 | Chip select | GP13 |
| Ultrasonic | Trigger | GP14 |
| Ultrasonic | Echo | GP15 |
| Keypad | Rows R1–R4 | GP17, GP18, GP19, GP20 |
| Keypad | Columns C1–C4 | GP21, GP22, GP26, GP27 |

The OLED uses I2C address `0x3C`; the DS3231 RTC uses `0x68`.
Both devices share I2C0.

Use 3.3 V-compatible sensor connections and a common ground.
Reduce a 5 V ultrasonic echo signal before connecting it to GP15.
Power the servo from a suitable supply with a ground shared with the Pico.

## Development Requirements

- Visual Studio Code with the Raspberry Pi Pico extension
- Pico SDK 2.3.1
- ARM toolchain 15_2_Rel1
- Picotool 2.3.1
- Board target: `pico2_w`
- C11 and C++17
- Python 3
- Flask and cryptography
- Compatible 2.4 GHz Wi-Fi network

Install the Python dependencies:

```powershell
python -m pip install flask cryptography
```

Initialize shared repository files after cloning:

```powershell
git submodule update --init --recursive
```

## Important Files

| File | Purpose |
|---|---|
| `Main/main.cpp` | Application initialization and control logic |
| `Drivers/drivers.c` | OLED status updates and power control |
| `Drivers/drivers.h` | Application helper declarations and door-hold setting |
| `Drivers/Display/display.h` | Guarded shared OLED header wrapper |
| `Drivers/Display/display_adapter.c` | Routes shared OLED writes to I2C0 |
| `Drivers/Ambient/ambient.h` | Ambient pass/fail checks |
| `Drivers/Ambient/bme280_shared.h` | Shared BME280 header wrapper |
| `Drivers/Ambient/bme280_shared_adapter.c` | Shared BME280 integration with corrected calibration loading |
| `Drivers/Ultrasonic/` | Distance measurement and timing |
| `Drivers/Keypad/` | Keypad scanning |
| `Drivers/Servo/` | Servo PWM control |
| `Drivers/Reporting/` | HTTPS event and password reporting |
| `Shared/Drivers/ds3231.h` | C++ RTC driver |
| `Server/server.py` | Flask server and web HMI |
| `Server/IoT_Data.txt` | Event log |
| `secrets.h` | Wi-Fi credentials and server address |
| `CMakeLists.txt` | Build configuration |

## Shared Driver Integration

Do not modify files under `Shared/`.

The shared OLED implementation selects I2C1. The local display adapter
redirects its writes to I2C0, preserving the OLED wiring on GP4/GP5.

The BME280 adapter reuses the shared driver while retaining the corrected
local calibration-loading function.

Compile only the local adapters for these two devices. Do not also compile
the original local or shared OLED/BME280 implementations directly:
the adapters already include the shared source files.

Use the local guarded headers consistently. C driver declarations used
from `main.cpp` need C linkage. Keep the C++ RTC header outside
`extern "C"`.

## Wi-Fi and Server Configuration

Create or update `secrets.h`:

```c
#ifndef SECRETS_H
#define SECRETS_H

#define WIFI_SSID     "YOUR_WIFI_NAME"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

#define FLASK_IP      "YOUR_COMPUTER_IPV4_ADDRESS"
#define FLASK_PORT    5000

#endif
```

Connect the Pico and server computer to the same reachable network.
If using a phone hotspot, connect both devices to that hotspot.

Find the computer's address using:

```powershell
ipconfig
```

Use the active adapter's IPv4 address. Do not use `127.0.0.1`,
`0.0.0.0`, or the router's address in `FLASK_IP`.

Rebuild and flash after changing `secrets.h`.
Keep credentials out of public commits.

## Build and Run

1. Open the project root in VS Code.
2. Select the `pico2_w` board.
3. Confirm CMake references `Main/main.cpp`.
4. Run **CMake: Configure**, then **Compile Project**.
5. Start Flask from the project root:

   ```powershell
   python Server/server.py
   ```

6. Confirm Flask uses:

   ```python
   app.run(
       host="0.0.0.0",
       port=5000,
       ssl_context="adhoc"
   )
   ```

7. Flash the Pico using **Run Project**.
8. Open the Pico USB serial monitor.
9. Send lowercase `c` when prompted to start the Wi-Fi connection.
10. Open the HMI:

    ```text
    https://YOUR_COMPUTER_IPV4_ADDRESS:5000
    ```

The temporary self-signed certificate may produce a browser warning.

If automatic flashing fails, hold BOOTSEL while reconnecting the Pico,
then flash again. Alternatively, copy `build/group3.uf2` to its boot drive.

## Operating Sequence

### Startup

- Initialize sensors, keypad, RTC, display, and servo.
- Start with the door commanded closed and OLED off.
- Connect to Wi-Fi after receiving `c`.
- Send the initial password to the HMI.

### Idle

- Check user proximity and ambient conditions.
- Enable the OLED when a person is detected.
- Report an initial status and subsequent status changes.

### Operational

- Accept six keypad characters when proximity and ambient checks pass.
- Compare the completed entry with the active password.
- Log correct and incorrect password attempts.
- Open the door after a correct password.
- Close it after the hold interval.
- Generate and report a replacement password after five successful uses.

The initial password is `123456`.

Passwords support `A–D`, `0–9`, `*`, and `#`.
Submission occurs after the sixth character; there is no separate submit key.

Restarting the Pico restores the initial password and resets the
in-memory use counter.

## Thresholds

| Setting | Value |
|---|---|
| Presence | Valid distance greater than 0 and less than 20 cm |
| Temperature | 18–28 °C |
| Pressure | 95–105 kPa |
| Humidity | 25–65% RH |
| Door hold | 5000 ms |
| Password replacement | Five successful uses |

Thresholds are configured in `ambient.h`, `ultrasonic.c`,
`drivers.h`, and `main.cpp`.

The current presence comparison excludes exactly 20 cm.

## RTC

The application uses:

```cpp
ds3231::init(i2c0);
ds3231_dateTime now = ds3231::read_time();
```

Initialization does not set the clock. Set the correct date and time
using `ds3231::set_time(...)` during initial setup, then disable that
one-time setting so later boots do not overwrite the clock.

Use battery backup to retain time without main power.
The year field uses two digits; `26` represents 2026.

Event timestamps use `YYYY-MM-DDTHH:MM:SS`.
Use a consistent time convention when setting the RTC.

## HTTPS Reporting

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/` | Web HMI |
| POST | `/log` | Timestamped event reporting |
| POST | `/password` | Update the displayed password |
| GET | `/passwd` | Retained password-generation test endpoint |

The `/passwd` test endpoint does not update the Pico's active password.

The application reports:

- Status changes
- Correct password attempts
- Incorrect password attempts
- Door opening and closing
- Password reset required
- Password changed

Every completed password attempt is logged, even when successive
attempts have the same result.

Logs are stored as one JSON object per line in `Server/IoT_Data.txt`.
Each record contains the RTC event time and server receive time.
The actual password is sent separately and is not included in event logs.

The HMI refreshes every two seconds and displays the latest 100 events.
The displayed password and latest-status snapshot are stored in memory
and must be received again after Flask restarts.

## Troubleshooting

| Problem | Check |
|---|---|
| Missing `Main/main.c` | Update CMake to use `Main/main.cpp` |
| Undefined C driver functions | Check `extern "C"` declarations and CMake sources |
| Multiple driver definitions | Remove duplicate implementations from CMake |
| Blank OLED | Check GP4/GP5, address, adapter selection, and presence |
| BME280 error | Check SPI wiring, chip select, power, and chip ID `0x60` |
| Wi-Fi result `-2` | Timeout: check credentials, 2.4 GHz, and WPA2 compatibility |
| Wi-Fi works but HTTPS fails | Check server IP, port, firewall, and client isolation |
| Invalid Flask bind address | Use `host="0.0.0.0"` |
| TLS error `-13` | Connection aborted; inspect TLS debug output |
| HTTP 400 | Check RTC timestamp and JSON fields |
| HMI shows UNKNOWN | No successful status report received since startup |

## Current Limitations

- Password entry, door hold, and HTTPS reporting contain blocking waits.
- Presence can remain stale while measurements are paused.
- The current reporting client has no application timeout or persistent retry queue.
- Door status represents the commanded servo position, not measured position.
- Password and usage state are not retained across Pico restarts.
- The demonstration configuration encrypts HTTPS traffic but disables server
  certificate verification.
- The HMI displays the active password without authentication.
- Hardware operation must be verified after build and wiring changes.
