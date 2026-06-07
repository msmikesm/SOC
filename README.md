# RF Activity Radar

A portable RF activity scanner built on ESP32 with a color TFT display. The device monitors the surrounding environment for Bluetooth and Wi-Fi activity, presenting a visual "crowdedness" indicator and a list of nearby BLE devices.

> **This is a "for fun" project** – built out of curiosity and for personal experimentation. It's not intended for production use, serious security auditing, or professional RF analysis.

## Features

- **Radar indicator** – color-coded visualizer of RF activity levels
- **BLE scanner** – detects Bluetooth Low Energy devices with RSSI measurement
- **Wi-Fi scanner** – counts wireless networks with strong router filtering
- **Top list** – ranking of the most persistent nearby devices
- **Button control** – switch between three display views
- **Trend analysis** – rising/falling/stable activity detection
- **Ghost cleanup** – automatic removal of inactive devices from memory

## Display Modes

| Mode            | Description                                                                          |
| --------------- | ------------------------------------------------------------------------------------ |
| **Radar**       | Color-coded activity level indicator: 🟢 low, 🟡 medium, 🔴 high + trend information |
| **Area**        | Raw count of BLE devices and Wi-Fi networks                                          |
| **Top Devices** | List of 5 most active BLE devices with last MAC bytes and RSSI                       |

## Activity Index Logic

The activity index is calculated using the formula:

```c
activity = (BLE_count × 10) × 0.7 + (WiFi_count × 5) × 0.3
```

- **BLE factor**: 70% weight, each device adds 10 points (capped at 10 devices)
- **Wi-Fi factor**: 30% weight, each network adds 5 points (capped at 10 networks)
- Routers with RSSI stronger than -50 dBm are filtered out as noise

## Visual Indicators

| Condition                      | Color     | Meaning           |
| ------------------------------ | --------- | ----------------- |
| Activity > 60% AND rising fast | 🔴 Red    | High alert        |
| Activity > 30%                 | 🟡 Yellow | Moderate activity |
| Activity ≤ 30%                 | 🟢 Green  | Low activity      |

## Device Scoring System

Tracked BLE devices accumulate a "persistence score":

| Event                             | Score Change |
| --------------------------------- | ------------ |
| New device discovered             | +5           |
| Device seen again (each scan)     | +2           |
| Device not seen (decay per cycle) | -1           |

- Maximum score: **255**
- Device removed when score reaches **0**
- Trend arrows show RSSI direction (↑ improving, ↓ weakening, → stable)

## Hardware Requirements

- **ESP32** development board
- **ST7735S** TFT display (80×160, SPI)
- **Push button** (GPIO 0, internal pull-up)
- **Backlight control** on GPIO 38

### Display Connections

| Display Pin | ESP32 GPIO |
| ----------- | ---------- |
| SCLK        | 10         |
| MOSI        | 11         |
| DC          | 13         |
| CS          | 12         |
| RST         | 14         |
| Backlight   | 38         |

## Dependencies

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) – display library
- [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) – BLE stack
- Arduino Core for ESP32

## Getting Started

1. Install the required libraries via PlatformIO or Arduino Library Manager
2. Connect the TFT display and button to your ESP32 as shown above
3. Flash the firmware
4. Press the button to cycle through views:
   - **View 0** – Radar
   - **View 1** – Area stats
   - **View 2** – Top devices

## Scan Parameters

| Parameter           | Value                  |
| ------------------- | ---------------------- |
| BLE scan duration   | 2 seconds              |
| BLE scan interval   | 60 (×0.625ms = 37.5ms) |
| BLE scan window     | 20 (×0.625ms = 12.5ms) |
| Wi-Fi scan interval | 6 seconds minimum      |
| Display refresh     | ~650ms per cycle       |
| SPI frequency       | 27 MHz                 |

## How It Works

1. **Setup phase**: Initializes display, Wi-Fi, and BLE stacks
2. **Main loop** (every ~650ms):
   - Reads button state and switches views if pressed
   - Scans Wi-Fi networks (every 6 seconds)
   - Scans BLE devices (2-second active scan)
   - Updates device scores and removes ghosts
   - Calculates composite activity index
   - Renders the current view
3. **Device tracking**: BLE devices are stored in a 10-slot array with scoring that rewards repeated detection and penalizes absence

## Notes

- Wi-Fi scanning filters out access points with RSSI > -50 dBm to reduce false positives from nearby routers
- BLE scan uses active scanning for faster device discovery
- The device name is shown as the last 5 characters of the MAC address in the Top view
- Ghost cleanup decays scores gradually, preventing brief appearances from dominating the list
