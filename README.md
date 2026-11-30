# BKIT ARM4 Smart Home System (STM32F4 + ESP8266 + Yolo:Bit)

![C/C++](https://img.shields.io/badge/Language-C%2FC%2B%2B-blue.svg)
![STM32F4](https://img.shields.io/badge/MCU-STM32F407ZGT6-darkblue.svg)
![ESP8266](https://img.shields.io/badge/Gateway-ESP8266-red.svg)
![Yolo:Bit](https://img.shields.io/badge/Node-Yolo%3ABit%20(ESP32)-green.svg)
![PlatformIO](https://img.shields.io/badge/Build-STM32CubeIDE%20%7C%20PlatformIO-orange.svg)
![MQTT](https://img.shields.io/badge/Protocol-MQTT%20%7C%20UART-informational.svg)

## Table of Contents

1. [Project Overview](#project-overview)
2. [Features](#features)
3. [System Architecture](#system-architecture)
4. [Hardware & Pin Mapping](#hardware--pin-mapping)
5. [Communication & MQTT Design](#communication--mqtt-design)
6. [Project Structure](#project-structure)
7. [Build & Deployment](#build--deployment)
8. [Runtime Behavior](#runtime-behavior)

---

## Project Overview

**BKIT ARM4 Smart Home** is a distributed embedded home automation and security system built around the **BKIT ARM4** development board (`STM32F407ZGT6` + onboard `ESP8266`) paired with a **Yolo:Bit** (`ESP32`) sensor/actuator node and **CoreIoT** cloud dashboard.

### System Responsibilities
The architecture separates real-time edge control from peripheral interfacing and cloud networking:
- **STM32F407ZGT6 (Core Controller & HMI)**: Executes deterministic Finite State Machines (FSMs), local edge automation rules, TFT LCD rendering, 4x4 keypad PIN authentication, and PWM buzzer alarms.
- **ESP8266 (IoT Cloud Gateway)**: Handles Wi-Fi connectivity and bidirectional MQTT communication with CoreIoT, translating JSON telemetry and RPC commands over UART.
- **Yolo:Bit (Sensor & Actuator Node)**: Acquires environmental and motion data (DHT20, Light, PIR) and drives physical actuators (Fan, RGB LED, Door Servo, LCD1602).

### Key Capabilities
- Non-blocking super-loop architecture driven by a 50 ms software timer (`TIM2`) on STM32F4
- Offline edge intelligence: automatic fan control and intruder alarm operate reliably even if Wi-Fi drops
- Four-digit PIN door access with 5-second automatic closing timeout and instant manual quick-close
- Real-time local HMI (240x320 TFT LCD, 4x4 matrix keypad, PWM buzzer) synchronized with CoreIoT Web Dashboard
- Immediate RPC acknowledgment and switch-state deduplication on ESP8266 to prevent dashboard UI bounce-back

---

## Features

### Environmental & Security Monitoring
- **DHT20 Sensor**: Ambient temperature (°C) and relative humidity (%) via I2C
- **Light Intensity Sensor**: Real-time brightness percentage (%) via ADC
- **PIR Motion Sensor**: Intrusion detection with edge-latching logic on Yolo:Bit (`PIR_LATCH`) so brief motion triggers are never missed

### Edge Automation & Security Alarm
- **Automatic Cooling Control**: Turns the fan ON when temperature $\ge 32^\circ\text{C}$ and OFF when $\le 31^\circ\text{C}$ ($1^\circ\text{C}$ hysteresis prevents relay/motor chatter); switches to manual mode upon user override
- **Anti-Theft Security Mode**: When armed (`Alarm: ARMED`), any PIR motion immediately triggers a continuous PWM buzzer alarm, fast-blinking status LED, and a red `INTRUDER ALERT!` banner on the TFT LCD

### Smart Door Access Control
- **PIN Verification**: Requires a 4-digit PIN (default `1234` + `E`) on the 4x4 keypad to unlock the door (`90°` servo position)
- **Auto-Close & Quick-Close**: Automatically re-locks the door after 5 seconds (`AUTO CLOSED`) or immediately upon pressing the `Left Arrow` key (`DOOR CLOSED`)
- **Wrong-PIN Feedback**: Sounds a 300 ms warning beep and displays `WRONG PIN!` on invalid attempts

### Local HMI & Remote Cloud Sync
- **Dirty-Flag LCD Rendering**: Redraws the 240x320 TFT LCD only when state values change, eliminating screen flicker
- **Bi-Directional CoreIoT Sync**: Publishes sensor telemetry every 2 seconds and syncs actuator states (`fan`, `led`, `door`, `alarm`) immediately upon local or remote changes

---

## System Architecture

### Distributed Hardware & Firmware Architecture

```
┌──────────────────────────────────────────────────────────────────┐
│              BKIT ARM4 SMART HOME DISTRIBUTED SYSTEM             │
├──────────────────────────────────────────────────────────────────┤
│                                                                  │
│  ┌──────────────────────────┐      ┌──────────────────────────┐  │
│  │   YOLO:BIT NODE (ESP32)  │      │  COREIOT CLOUD PLATFORM  │  │
│  ├──────────────────────────┤      ├──────────────────────────┤  │
│  │ - DHT20 (Temp / Hum)     │      │ - Broker: app.coreiot.io │  │
│  │ - Light (%) & PIR        │      │ - Port: 1883 (MQTT)      │  │
│  │ - Fan, RGB LED, Servo    │      │ - Real-time Telemetry    │  │
│  │ - LCD1602 Local Display  │      │ - Web Dashboard & RPC    │  │
│  └────────────┬─────────────┘      └────────────▲─────────────┘  │
│               │                                 │                │
│               │ UART6 (9600 bps)                │ Wi-Fi 2.4GHz   │
│               │ !T:..,H:..,L:..,P:..#           │ (MQTT Pub/Sub) │
│               ▼                                 ▼                │
│  ┌────────────────────────────────────────────────────────────┐  │
│  │               BKIT ARM4 MAIN DEVELOPMENT KIT               │  │
│  ├─────────────────────────────┬──────────────────────────────┤  │
│  │   STM32F407ZGT6 (Master)    │   ESP8266 (Wi-Fi Gateway)    │  │
│  │ - 3 Finite State Machines   │ - USART2 (115200 bps)        │  │
│  │ - Edge Auto Logic (Offline) │ - JSON Telemetry Publisher   │  │
│  │ - TFT LCD, 4x4 Key, Buzzer  │ - RPC Ack & Switch Sync      │  │
│  └─────────────────────────────┴──────────────────────────────┘  │
│                                                                  │
└──────────────────────────────────────────────────────────────────┘
```

### STM32F4 Finite State Machine (FSM) Design

The STM32 firmware avoids blocking delays (`HAL_Delay`) by executing three modular FSMs inside a 50 ms periodic scheduler driven by `TIM2`:

```
┌──────────────────────────────────────────────────────────────────┐
│                 STM32F407ZGT6 FIRMWARE SCHEDULER                 │
├──────────────────────────────────────────────────────────────────┤
│                                                                  │
│  [UART RX Interrupts: USART6 & USART2] ──► uart_comm_process()   │
│                                                                  │
│  [TIM2 50ms Tick] ──► button_scan() ──► 3 Concurrent FSMs:       │
│                                                                  │
│  ┌────────────────────┐ ┌───────────────────┐ ┌───────────────┐  │
│  │  fsm_system_run()  │ │  fsm_door_run()   │ │fsm_comm_disp()│  │
│  ├────────────────────┤ ├───────────────────┤ ├───────────────┤  │
│  │ • SYS_INIT         │ │ • DOOR_IDLE       │ │ • JSON Sync   │  │
│  │ • SYS_NORMAL       │ │ • DOOR_INPUT_PIN  │ │   (2s / event)│  │
│  │   (500ms auto fan) │ │ • DOOR_OPENED     │ │ • Dirty-Flag  │  │
│  │ • SYS_ALARM        │ │   (5s auto-close) │ │   LCD Render  │  │
│  │   (buzzer + alert) │ │ • DOOR_WRONG_PIN  │ │               │  │
│  └────────────────────┘ └───────────────────┘ └───────────────┘  │
│                                                                  │
└──────────────────────────────────────────────────────────────────┘
```

#### 1. **System & Security FSM (`fsm_system_run`)**
- **`SYS_INIT`**: Initializes default parameters (`auto_fan_mode = 1`, `temp_threshold = 32.0°C`) and transitions to `SYS_NORMAL`.
- **`SYS_NORMAL`**: Processes local keypad shortcuts (`Down`: Fan, `Right`: LED, `Up`: Arm/Disarm Alarm) and executes `edge_auto_logic_update()` every 500 ms. Transitions to `SYS_ALARM` if `alarm_mode == 1` and `pir == 1`.
- **`SYS_ALARM`**: Activates continuous 1 kHz PWM buzzer (`50%` duty), fast-blinks `DEBUG_LED`, and displays the red alert banner until disarmed locally or via CoreIoT RPC.

#### 2. **Door Access FSM (`fsm_door_run`)**
- **`DOOR_IDLE`**: Waits for the first numeric key (`0–9`) or syncs state if opened remotely via CoreIoT.
- **`DOOR_INPUT_PIN`**: Buffers up to 4 digits (`*` masked on LCD). Pressing `B` clears the buffer; pressing `E` verifies the PIN (`1234`).
- **`DOOR_OPENED`**: Commands Yolo:Bit (`!DOOR:1#`), starts a 100-tick (5-second) countdown, and closes automatically on timeout or immediately when the `Left Arrow` key is pressed.
- **`DOOR_WRONG_PIN`**: Sounds a 300 ms warning beep (`6` ticks) and returns to `DOOR_IDLE`.

#### 3. **Display & Telemetry Sync FSM (`fsm_comm_display_run`)**
- Triggers `esp8266_send_telemetry()` every 2000 ms (`40` ticks) or immediately whenever `g_home.need_esp_sync` is set.
- Calls `hmi_lcd_render()` only when `g_home.need_lcd_update` is set.

---

## Hardware & Pin Mapping

### BKIT ARM4 (STM32F407ZGT6 & ESP8266)

| Function | Peripheral | Pins | Configuration |
|----------|------------|------|---------------|
| **Yolo:Bit UART** | `USART6` (Port `P11`) | `PC6` (TX), `PC7` (RX), `GND` | 9600 bps, 8N1, RX Interrupt enabled |
| **ESP8266 UART** | `USART2` (Onboard) | `PA2` (TX), `PA3` (RX), `PF9`/`PF10` | 115200 bps, 8N1, RX Interrupt enabled |
| **240x320 TFT LCD** | `FSMC` (16-bit) | `PD0..15`, `PE3`, `PE7..15`, `PC13`, `PA8` | Bank 1 NE1, A19 (ILI9341 driver) |
| **4x4 Keypad Matrix** | `SPI1` + GPIO | `PB3..5`, `PD3` (`BTN_LOAD`) | 74HC165 shift register, 50 ms scan |
| **Security Buzzer** | `TIM13_CH1` (PWM) | `PF8` | 1 kHz PWM (PSC=839, ARR=99) |
| **System Tick & LED** | `TIM2` + GPIO | Internal `TIM2`, `PE4` (`DEBUG_LED`) | 1 ms base tick $\rightarrow$ 50 ms scheduler |

### Yolo:Bit Expansion Board Modules

| Module | Expansion Port | Notes |
|--------|----------------|-------|
| **DHT20** (Temp & Humidity) | `I2C 1` | I2C bus |
| **LCD1602** (Local Status) | `I2C 2` | I2C bus |
| **4x RGB LED** | `P0` | White = ON, Black = OFF |
| **Light Intensity Sensor (%)** | `P2` | Analog input |
| **Door Servo Motor** | `P4` | $90^\circ$ = OPEN, $0^\circ$ = CLOSED |
| **Mini Fan** | `P10` (`P10/P13`) | 70% speed = ON, 0% = OFF |
| **PIR Motion Sensor** | `P16` (`P16/P12`) | Digital input (`1` = motion detected) |

### Inter-Board UART Wiring (Yolo:Bit $\leftrightarrow$ BKIT ARM4)

Use **3 Female-to-Female Dupont jumper wires (2.54 mm)** connecting the center male pin header on the Yolo:Bit expansion board to **Port `P11`** on the BKIT ARM4:

| Yolo:Bit Pin | Yolo:Bit Role | BKIT ARM4 (`P11`) | STM32 Role |
|--------------|---------------|-------------------|------------|
| **`P9`** | `UART TX` | **`PC7`** | `USART6_RX` |
| **`P8`** | `UART RX` | **`PC6`** | `USART6_TX` |
| **`GND`** (Black row) | Common Ground | **`GND`** | Common Ground |

> **Warning:** Connect **ONLY** `TX`, `RX`, and `GND`. Do **NOT** connect `VCC` (3.3V/5V) between the two boards; power BKIT ARM4 via its 12V DC adapter and Yolo:Bit via USB Type-C.

---

## Communication & MQTT Design

### Inter-MCU UART Framing

| Direction | Interface & Baud | Frame Format | Description |
|-----------|------------------|--------------|-------------|
| **Yolo:Bit $\rightarrow$ STM32** | `USART6` (9600 bps) | `!T:30.5,H:70.0,L:80,P:1#` | Periodic (5 s) & instant PIR trigger |
| **STM32 $\rightarrow$ Yolo:Bit** | `USART6` (9600 bps) | `!FAN:1#`, `!LED:0#`, `!DOOR:1#` | Actuator control commands |
| **STM32 $\rightarrow$ ESP8266** | `USART2` (115200 bps) | `{"temp":30.5,...,"alarm":0}\n` | JSON telemetry line (2 s / on-change) |
| **ESP8266 $\rightarrow$ STM32** | `USART2` (115200 bps) | `!CMD:FAN:1#`, `!CMD:ALARM:1#` | Translated CoreIoT RPC commands |

### MQTT Broker & Topics (CoreIoT ThingsBoard Protocol)

| Parameter | Value |
|-----------|-------|
| **Broker Address** | `app.coreiot.io` |
| **Port** | `1883` (non-TLS MQTT 3.1.1) |
| **Authentication** | Device Access Token as MQTT Username |

#### 1. Publishing Topic (Device $\rightarrow$ Cloud): `v1/devices/me/telemetry`
- **Sensor Keys (Every 2s)**: `temp` (float), `hum` (float), `light` (int), `pir` (0/1)
- **Switch Keys (Published on change only)**: `fan` (0/1), `led` (0/1), `door` (0/1), `alarm` (0/1)
- **Example Payload**:
  ```json
  {
    "temp": 30.5,
    "hum": 70.0,
    "light": 80,
    "pir": 1,
    "fan": 1,
    "led": 0,
    "door": 0,
    "alarm": 1
  }
  ```

#### 2. Subscription Topic (Cloud $\rightarrow$ Device): `v1/devices/me/rpc/request/+`
- **Supported RPC Methods**: `setFan`, `setLed`, `setDoor`, `setAlarm`
- **Example Payload**:
  ```json
  {
    "method": "setFan",
    "params": true
  }
  ```

### Data Flow & Sequence Diagrams

```
┌──────────────────────────────────────────────────────────────────────┐
│                 NORMAL TELEMETRY PIPELINE (2s Cycle)                 │
│                                                                      │
│  Yolo:Bit Sensors          STM32F407                ESP8266          │
│  ┌──────────────┐          ┌───────────────┐        ┌─────────────┐  │
│  │ DHT20, Light │─UART6───►│ Parse & Edge  │──UART2►│ Deduplicate │  │
│  │ PIR Sensor   │ (9600)   │ Auto Logic    │(115k)  │ Switch Key  │  │
│  └──────────────┘          └───────────────┘        └─────┬───────┘  │
│                                                           │ MQTT     │
│                                                           ▼          │
│  ┌────────────────────────────────────────────────────────────┐      │
│  │        CoreIoT Broker (app.coreiot.io) & Dashboard         │      │
│  │  • Live cards (Temp, Hum, Light, PIR) & Historical Chart   │      │
│  └────────────────────────────────────────────────────────────┘      │
└──────────────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────────────┐
│          REMOTE RPC SEQUENCE (WITH BOUNCE-BACK PREVENTION)           │
│                                                                      │
│  User Toggles Switch on CoreIoT Dashboard                            │
│  │                                                                   │
│  └─► CoreIoT Broker publishes RPC: {"method":"setFan","params":1}    │
│      │                                                               │
│      └─► ESP8266 mqttCallback()                                      │
│          ├─ 1. Send "!CMD:FAN:1#" to STM32 via USART2                │
│          ├─ 2. Publish RPC response to v1/devices/me/rpc/response    │
│          ├─ 3. Publish {"fan":1} immediately to telemetry            │
│          └─ 4. Mute STM32 switch updates for 2.5s (anti-bounce)      │
│              │                                                       │
│              └─► STM32 updates LCD & sends "!FAN:1#" to Yolo:Bit     │
└──────────────────────────────────────────────────────────────────────┘
```

---

## Project Structure

```
BKIT_ARM4_Smart_Home/
├── STM32_BKIT_ARM4/              # STM32CubeIDE project (C/HAL) for STM32F407ZGT6
│   ├── Core/
│   │   ├── Inc/
│   │   │   ├── app_data.h        # Shared SmartHome_State_t data structure
│   │   │   ├── uart_comm.h       # UART framing & edge automation prototypes
│   │   │   ├── hmi.h             # TFT LCD, keypad PIN, and buzzer prototypes
│   │   │   └── fsm_smart_home.h  # System, Door, and Comm/Display FSM definitions
│   │   └── Src/
│   │       ├── main.c            # Peripheral init & 50ms super-loop scheduler
│   │       ├── uart_comm.c       # USART6/USART2 ISR parser, JSON & auto logic
│   │       ├── hmi.c             # ILI9341 LCD rendering & PIN helper functions
│   │       └── fsm_smart_home.c  # Implementation of the 3 Finite State Machines
│   └── SmartHome_ES.ioc          # STM32CubeMX hardware pinout configuration
│
├── ESP8266_Gateway/              # PlatformIO (VS Code) project for onboard ESP8266
│   ├── src/
│   │   └── main.cpp              # Wi-Fi, CoreIoT MQTT client, RPC & UART bridge
│   └── platformio.ini            # Board (nodemcuv2) & libs (PubSubClient, ArduinoJson)
│
├── Docs
│   └── Instructions.md           # Instructions for deploying and operating the Smart Home system
│
├── smart_home___bkit_arm4.json   # Pre-configured CoreIoT Dashboard export file
└── README.md                     # Project documentation
```

### Yolo:Bit Firmware (OhStem App)
The Yolo:Bit firmware is developed using Blockly/MicroPython on the **OhStem App** cloud IDE and can be opened/imported directly via the shared project link below:
- **OhStem Project Link**: [Yolo:Bit Smart Home Firmware](https://app.ohstem.vn/#!/share/yolobit/3MpKg42xR7jxEzKcO1DLd1eCYwE)

---

## Build & Deployment

### Prerequisites
1. **STM32CubeIDE** (for `STM32_BKIT_ARM4/`)
2. **Visual Studio Code** with **PlatformIO IDE** extension (for `ESP8266_Gateway/`)
3. **CH340 USB-Serial Driver** (required for `ESP PROG` and `Yolo:Bit`)
4. **2.4 GHz Wi-Fi Network** (WPA2-Personal; a 2.4 GHz mobile hotspot is recommended for demos)

### Step 1: Configure CoreIoT Dashboard
1. Log in to [app.coreiot.io](https://app.coreiot.io/), go to **Entities $\rightarrow$ Devices**, and add a new device (e.g., `BKIT_ARM4_SmartHome`).
2. Copy the device's **Access Token** and **Device ID**.
3. Open `smart_home___bkit_arm4.json`, replace all occurrences of `f2218510-eb9a-11f1-8cb1-23c5ff51d6f6` with your **Device ID**, and save.
4. Go to **Dashboards $\rightarrow$ `+` $\rightarrow$ Import dashboard** and upload `smart_home___bkit_arm4.json`.

### Step 2: Flash STM32F407ZGT6 (BKIT ARM4)
1. Open `STM32_BKIT_ARM4/` in **STM32CubeIDE**.
2. Ensure DIP switch **`SW11`** (top-left on BKIT ARM4) is set to **`ON-ON`**.
3. Connect a USB Type-C cable to the **`ST-LINK`** port (top-left).
4. Click **Build** (`Ctrl + B`), then **Run** to flash the MCU. Unplug the USB cable afterward.

### Step 3: Flash ESP8266 Gateway (BKIT ARM4)
1. Open `ESP8266_Gateway/` in **VS Code (PlatformIO)**.
2. Update credentials in `src/main.cpp`:
   ```cpp
   const char* WIFI_SSID     = "Your_2.4GHz_WiFi";
   const char* WIFI_PASS     = "Your_WiFi_Password";
   const char* COREIOT_TOKEN = "Your_CoreIoT_Access_Token";
   ```
3. Power BKIT ARM4 with the **12V DC Adapter**, set DIP switch **`SW2`** (next to `RST`) to **`ON-ON`**, and connect USB Type-C to **`ESP PROG`** (bottom-right).
4. Run **PlatformIO: Upload** and wait for `[SUCCESS]`.
5. **Mandatory:** Unplug USB from `ESP PROG` and switch **`SW2` back to `OFF-OFF`** to connect ESP8266 to STM32 `USART2`.

### Step 4: Flash Yolo:Bit Node
1. Open the OhStem App project link in Chrome/Edge and click **Import Project**.
2. Connect Yolo:Bit via USB Type-C, click the USB icon to pair its COM port, and select **Settings $\rightarrow$ Save project to device**.

---

## Runtime Behavior

### Startup & Health Indicators
1. With **`SW2 = OFF-OFF`**, power BKIT ARM4 via its **12V Adapter** and Yolo:Bit via **USB Type-C**, then press **`RST`** on both boards.
2. **`DEBUG_LED` (`LED3`)** on BKIT ARM4 blinks every `0.5 s`, confirming the 50 ms FSM scheduler is active.
3. **`LED4`** (next to ESP8266) stays ON while connecting to Wi-Fi/MQTT, then turns **OFF** once connected; the blue ESP8266 LED blinks every `1 s`.

### Local Controls (BKIT ARM4 4x4 Keypad)

| Key | Function |
|-----|----------|
| **`0`–`9`** + **`E`** | Enter 4-digit PIN (default: **`1234`**) and submit to open door (auto-closes in 5 s) |
| **`B`** | Clear current PIN buffer |
| **`Left Arrow`** | Immediately close door while open |
| **`Up Arrow`** | Arm / Disarm Security Alarm (silences active alarm) |
| **`Down Arrow`** | Toggle Fan manually (switches mode from `AUTO` to `MAN`) |
| **`Right Arrow`** | Toggle RGB LED manually |

### Offline Resilience
- If Wi-Fi or CoreIoT becomes unreachable, ESP8266 retries MQTT connection non-blockingly every 3 seconds while STM32 continues executing local keypad PIN access, automatic fan cooling, and intrusion alarms without interruption.