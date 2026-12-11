# User Guide — Embedded Smart Home System (BKIT ARM4 & Yolo:Bit)

This guide provides step-by-step instructions for **configuring CoreIoT, flashing firmware, wiring hardware, operating the system, and running verification tests** on the **BKIT ARM4 (`STM32F407ZGT6` + `ESP8266`)** and **Yolo:Bit** development kits.

## Table of Contents

1. [System Overview & Directory Structure](#1-system-overview--directory-structure)
2. [Hardware & Software Prerequisites](#2-hardware--software-prerequisites)
3. [Setup & Firmware Flashing Procedure](#3-setup--firmware-flashing-procedure)
4. [Hardware Wiring Guide](#4-hardware-wiring-guide)
5. [System Startup & Operation](#5-system-startup--operation)
6. [Verification & Test Scenarios](#6-verification--test-scenarios)
7. [Troubleshooting](#7-troubleshooting)

---

## 1. System Overview & Directory Structure

The system consists of three cooperating hardware modules:

1. **Yolo:Bit (Sensor & Actuator Node):** Reads environmental and motion sensors (`DHT20`, Light, `PIR`) and drives actuators (Mini Fan, RGB LEDs, Door Servo, `LCD1602`), communicating with STM32 via **UART (`9600 bps`)**.
2. **STM32F407ZGT6 on BKIT ARM4 (Core Controller & Local HMI):** Executes local edge automation (operates offline without Wi-Fi), runs two non-blocking Finite State Machines (System/Security FSM and Door PIN FSM) on a $50\text{ ms}$ scheduler (`TIM2`), renders the $240 \times 320$ TFT LCD, scans the $4 \times 4$ keypad, and drives the PWM buzzer.
3. **ESP8266 on BKIT ARM4 (IoT Gateway):** Powered via STM32 `PF10` (`ESP12_PWR`), connects to Wi-Fi, and acts as a bidirectional MQTT bridge between STM32 (`USART2`, `115200 bps`) and the **CoreIoT Dashboard**.

```text
BKIT_ARM4_Smart_Home/
├── STM32_BKIT_ARM4/                 # STM32CubeIDE project (C/HAL) for STM32F407ZGT6
├── ESP8266_Gateway/                 # PlatformIO (VS Code) project for onboard ESP8266
├── smart_home___bkit_arm4.json      # CoreIoT Dashboard configuration file
├── README.md                        # Project overview and technical documentation
└── USER_GUIDE.md                    # This deployment and operation manual
```

---

## 2. Hardware & Software Prerequisites

### Hardware Requirements
* **BKIT ARM4 development kit** with its **12V DC Power Adapter**.
* **Yolo:Bit + Expansion Board** with modules: `DHT20`, Light Sensor, `PIR` Motion Sensor, 4-LED RGB Strip, Mini Fan, Door Servo Motor, and `LCD1602`.
* **3 Female-to-Female Dupont Jumper Wires ($2.54\text{ mm}$)** for inter-board UART communication.
* **USB Type-C Cable** (used sequentially to flash all three MCUs; powers the Yolo:Bit during normal operation).
* **2.4 GHz Wi-Fi Network** (WPA2-Personal security).
  > **Note:** The ESP8266 does **not** support 5 GHz Wi-Fi or captive-portal networks (e.g., university/dormitory login pages). A **2.4 GHz mobile hotspot** is strongly recommended for demonstrations.

### Software Requirements
* **STM32CubeIDE** (for building and flashing STM32F407).
* **Visual Studio Code** with the **PlatformIO IDE** extension (for building and flashing ESP8266).
* **CH340 USB-to-Serial Driver** (for both the `ESP PROG` port and Yolo:Bit).
* Web browser with access to [CoreIoT](https://app.coreiot.io/) and [OhStem App](https://app.ohstem.vn/).

---

## 3. Setup & Firmware Flashing Procedure

Follow these steps in order:

### Step 1: Configure the CoreIoT Dashboard
*(Skip this step if using a pre-configured CoreIoT account — simply retrieve the device's **Access Token**).*

1. Log in to [app.coreiot.io](https://app.coreiot.io/), navigate to **Entities** $\rightarrow$ **Devices**, and click **`+`** to create a new device (e.g., `BKIT_ARM4_SmartHome`).
2. Open the newly created device and copy its **Access Token** and **Device ID**.
3. Open `smart_home___bkit_arm4.json` in VS Code or a text editor and press `Ctrl + H`:
   * **Find:** `5678e2a0-ec14-11f1-8cb1-23c5ff51d6f6`
   * **Replace:** Paste your **Device ID** $\rightarrow$ click **Replace All** $\rightarrow$ save the file.
4. Go to **Dashboards** $\rightarrow$ click **`+`** $\rightarrow$ **Import dashboard**, and upload the updated `smart_home___bkit_arm4.json`.

### Step 2: Flash STM32F407ZGT6 (BKIT ARM4)
1. Open the `STM32_BKIT_ARM4/` project in **STM32CubeIDE**.
2. On the BKIT ARM4 board, verify that DIP switch **`SW11`** (top-left) is set to **`ON-ON`**.
3. Connect the USB Type-C cable to the **`ST-LINK`** port (top-left of the board).
4. Click **Build** (`Ctrl + B`), then click **Run** to flash the firmware onto the STM32.
5. Once flashing succeeds, unplug the USB cable from `ST-LINK`.

### Step 3: Configure & Flash ESP8266 Gateway (BKIT ARM4)
1. Open the `ESP8266_Gateway/` folder in **VS Code (PlatformIO)**.
2. Open `src/main.cpp` and update the three credentials at the top of the file:
   ```cpp
   const char* WIFI_SSID     = "Your_2.4GHz_WiFi";
   const char* WIFI_PASS     = "Your_WiFi_Password";
   const char* COREIOT_TOKEN = "Your_CoreIoT_Access_Token";
   ```
3. Power the BKIT ARM4 using the **12V DC Adapter**.
4. Set both poles of DIP switch **`SW2`** (to the right of the `RST` button) to **`ON-ON`**.
5. Connect the USB Type-C cable to the **`ESP PROG`** port (bottom-right of the board).
6. In VS Code, click **PlatformIO: Upload** (`→` icon on the bottom toolbar) and wait for `[SUCCESS]`.
7. **MANDATORY:** Unplug the USB cable from `ESP PROG` and **switch `SW2` back to `OFF-OFF`** so that the ESP8266 connects to STM32 `USART2`.

### Step 4: Flash Yolo:Bit Node
1. Open the team's shared **OhStem App** project link (or import the Yolo:Bit project file) at [app.ohstem.vn](https://app.ohstem.vn/#!/share/yolobit/3MpKg42xR7jxEzKcO1DLd1eCYwE).
2. Connect Yolo:Bit to your computer via USB Type-C and click the USB icon to pair its COM port.
3. Click **Settings (gear icon)** $\rightarrow$ **Save project to device** to store the program permanently in Flash memory.

---

## 4. Hardware Wiring Guide

### 4.1. Yolo:Bit Expansion Board Modules

| Module | Yolo:Bit Expansion Port |
| :--- | :--- |
| **DHT20** (Temperature & Humidity) | **`I2C 1`** |
| **LCD1602** (Local Status Display) | **`I2C 2`** |
| **4x RGB LED Strip** | **`P0`** |
| **Light Intensity Sensor** | **`P2`** |
| **Door Servo Motor** | **`P4`** |
| **Mini Fan** | **`P10`** (`P10/P13` slot) |
| **PIR Motion Sensor** | **`P16`** (`P16/P12` slot) |

### 4.2. Inter-Board UART Wiring (Yolo:Bit $\leftrightarrow$ BKIT ARM4)

Use **3 Female-to-Female jumper wires** to connect the center male header on the Yolo:Bit expansion board (yellow row = signal, black row = `GND`) to **Port `P11`** (2x5 header on the right of STM32) on the **BKIT ARM4**:

| Yolo:Bit Pin | Yolo:Bit Role | BKIT ARM4 (`P11`) | STM32F4 Role |
| :--- | :--- | :--- | :--- |
| **`P9`** | `UART TX` | **`PC7`** | `USART6_RX` |
| **`P8`** | `UART RX` | **`PC6`** | `USART6_TX` |
| **`GND`** (Black row) | Common Ground | **`GND`** | Common Ground |

> **WARNING:** Connect **ONLY** these 3 wires (`TX`, `RX`, `GND`). **NEVER** connect power pins (`3.3V` / `5V`) between the two boards.

---

## 5. System Startup & Operation

### 5.1. Startup Sequence
1. Verify that DIP switch **`SW2`** on BKIT ARM4 is set to **`OFF-OFF`**.
2. Power BKIT ARM4 with the **12V Adapter** and Yolo:Bit with the **USB Type-C cable**.
3. Press **`RST`** on BKIT ARM4 and **Reset** on Yolo:Bit.
4. **Healthy Startup Indicators:**
   * **`DEBUG_LED` (`LED3`)** on BKIT ARM4 blinks steadily every $0.5\text{ s}$.
   * **`LED4`** (next to ESP8266) stays ON while connecting to Wi-Fi/MQTT, then turns **OFF**; the blue LED on the ESP8266 blinks every $1\text{ s}$.
   * The $240 \times 320$ TFT LCD on BKIT ARM4 displays live temperature, humidity, and light values from Yolo:Bit.
   * The CoreIoT Dashboard updates sensor cards and charts continuously.

### 5.2. Local Controls (BKIT ARM4 $4 \times 4$ Keypad)

| Key | Function |
| :--- | :--- |
| **`0`–`9`** + **`E`** | Enter 4-digit PIN (default: **`1234`**) and press **`E`** to unlock the door |
| **`B`** | Clear current PIN input buffer |
| **`Left Arrow`** *(bottom-right)* | Immediately close the door while open |
| **`Up Arrow`** | Arm / Disarm **Security Alarm** (also silences active alarm) |
| **`Down Arrow`** | Toggle **Mini Fan** manually (switches mode to `MAN`) |
| **`Right Arrow`** | Toggle **RGB LED** manually |

---

## 6. Verification & Test Scenarios

1. **Bidirectional Synchronization (CoreIoT $\leftrightarrow$ BKIT ARM4 $\leftrightarrow$ Yolo:Bit):**
   * Toggle **Fan**, **LED**, **Door**, and **Alarm** switches on the CoreIoT Dashboard $\rightarrow$ BKIT ARM4 LCD updates immediately and the corresponding actuators on Yolo:Bit respond without UI bounce-back.
   * Press the arrow keys on BKIT ARM4 $\rightarrow$ Yolo:Bit actuators respond and CoreIoT Dashboard switches synchronize automatically.
2. **Smart Door PIN Access (Door FSM):**
   * Press `1` `2` `3` `4` + `E` $\rightarrow$ Door Servo rotates to $90^\circ$ (OPEN) and automatically closes ($0^\circ$, `AUTO CLOSED`) after **$5\text{ seconds}$**.
   * Unlock the door again and press **`Left Arrow`** before $5\text{ seconds}$ $\rightarrow$ door closes immediately (`DOOR CLOSED`).
   * Enter an invalid PIN (e.g., `9999` + `E`) $\rightarrow$ buzzer emits a $300\text{ ms}$ warning beep and LCD displays `WRONG PIN!`.
3. **Intrusion Detection (Security FSM):**
   * Arm the alarm via **`Up Arrow`** or the CoreIoT Dashboard $\rightarrow$ LCD displays `Alarm: ARMED`.
   * Wave a hand in front of the `PIR` sensor on Yolo:Bit $\rightarrow$ LCD displays a red `INTRUDER ALERT!` banner, the buzzer sounds continuously ($1\text{ kHz}$ PWM), `DEBUG_LED` blinks rapidly, and the CoreIoT PIR card switches to motion detected.
   * Disarm the alarm via keypad or Dashboard $\rightarrow$ buzzer stops and the system returns to normal.
4. **Offline Edge Automation (No Wi-Fi Required):**
   * With the fan in `AUTO` mode (`OFF (AUTO)`), when the DHT20 temperature reaches $\ge 32.0^\circ\text{C}$, STM32 automatically turns the fan ON on Yolo:Bit (and turns it OFF when temperature drops to $\le 31.0^\circ\text{C}$), even if Wi-Fi is disconnected.

---

## 7. Troubleshooting

* **`LED4` next to ESP8266 stays ON continuously:** ESP8266 failed to connect to Wi-Fi or CoreIoT. Verify that your Wi-Fi is `2.4 GHz` (WPA2-Personal, no web login portal) and double-check `WIFI_SSID`, `WIFI_PASS`, and `COREIOT_TOKEN` in `main.cpp`.
* **Toggling switches on CoreIoT has no effect on BKIT ARM4:** Ensure **`SW2`** is switched to **`OFF-OFF`** (and `ESP PROG` USB is unplugged), then press **`RST`** on BKIT ARM4.
* **BKIT ARM4 LCD shows `0.0 C` and never updates:** Check the 3 UART wires at Port `P11` — ensure crossed TX/RX wiring (`P9 -> PC7`, `P8 -> PC6`) and a shared `GND` wire.
* **LEDs 6, 7, and 8 (top-right of BKIT ARM4) light up automatically:** This is normal default behavior of the unused `74HC595` shift register and does not affect system operation.