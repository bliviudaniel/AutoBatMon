# AutoBatMon - ESP32-S2 Car Battery Voltmeter

AutoBatMon is a small voltmeter for **12 V car batteries**, based on the **Waveshare ESP32-S2-LCD-0.96** board. Clip it to the battery: it powers up, shows the voltage on the LCD for a few seconds, then goes to deep sleep and measures again every hour.

> [!NOTE]
> **Project status:** prototype. The firmware and the display work on the real board, but the voltage calibration is not done yet.

## 🌟 Key Features

### 🔋 Voltage Measurement
- **Averaged Reading:** 100 ADC samples, one every 20 ms, so a new average is shown every 2 seconds.
- **Factory-Calibrated ADC:** Uses `analogReadMilliVolts()`, plus a gain and an offset that can be adjusted against a multimeter.
- **Range:** Up to ~19 V at the battery, within the recommended ADC range.

### 🖥️ Display
- **Large Digits:** The voltage is shown in green with a 47-pixel seven-segment font (e.g. `12.6V`).
- **Visible Activity:** "Measuring voltage" blinks cyan / yellow until the first average is ready. A short flicker of the screen shows that a new average was computed.

  <img src="Hardware/v0-prototype/lcd_screens_v0.jpg" alt="The four screens: start, blinking text, voltage, shutdown" width="600">

  *The screens in order: start, blinking text, voltage (green), last voltage before sleep (dark grey). Without a battery the display shows 0.2V. The blue tint comes from the camera.*

### 🌙 Low Power
- **Short Wake Time:** Awake for at most 10 seconds, then 1 hour of deep sleep.
- **Everything Off:** During sleep the LCD and its backlight are off, and the on-board power converter is in power-save mode.
- **Wake-Up:** By timer or with the RESET button.

## 🛠 Hardware Specifications

![Schematic](Hardware/v0-prototype/schematics_autobatmon_v0.png)

> **Note:** The current hardware (v0) is built on a **perfboard** with hand-soldered connections. A PCB designed in a CAD tool and an enclosure are planned for v1.

### Core Components
- **Board:** Waveshare ESP32-S2-LCD-0.96 ([schematic](https://files.waveshare.com/upload/b/be/ESP32-S2-LCD-096_Sch.pdf))
  - ESP32-S2FH4, single-core processor, 4 MB flash.
  - 0.96" LCD (ST7735S driver), 160x80 pixels.

| Part | Value | Role |
| :--- | :--- | :--- |
| **F1** | 500 mA fuse | Protects the positive wire, close to the clip |
| **D1** | SR150 | Reverse polarity protection |
| **D2** | 1.5KE22CA (TVS) | Protection against voltage spikes. **Not fitted on v0** |
| **D3** | 1N5819 | Keeps the USB voltage away from the regulator output |
| **U1** | L7805CV | 5 V regulator that supplies the board |
| **C1 / C2** | 4.7 µF / 0.1 µF | Regulator input / output capacitors |
| **R1 / R2** | 220 kΩ / 33.2 kΩ, 1% | Voltage divider for the ADC |

### Pin Mapping (ESP32-S2)

| Function | Pin | Description |
| :--- | :--- | :--- |
| **Battery Voltage** | GPIO 6 | ADC1 input, from the voltage divider |
| **Display CS** | GPIO 9 | SPI Chip Select |
| **Display SCLK** | GPIO 10 | SPI Serial Clock |
| **Display MOSI** | GPIO 11 | SPI Master Out Slave In |
| **Display D/C** | GPIO 18 | Data/Command selection |
| **Display RST** | GPIO 21 | Display Reset |
| **Display Backlight** | GPIO 45 | Active high |
| **Power Save** | GPIO 33 | TPS63000 converter mode: low = power save |

## 🏗️ Architecture

The firmware is built on the **Arduino** framework using **FreeRTOS**. The full specification is in [Docs/requirements.md](Docs/requirements.md).

### Software Modules

![Static Architecture](Docs/software/sw_arch_static.png)

### FreeRTOS Tasks

- **Arduino loop task:** Runs `setup()`, which initializes the board and creates the main task. Then `loop()` deletes this task.
- **`taskMain`** (20 ms period): Runs the state machine: measurement, display and shutdown.

![Dynamic Architecture](Docs/software/sw_arch_dynamic.png)

---

## 🔋 Voltage Measurement — How It Works

### State Machine

Waking up from deep sleep is a reset, so every cycle starts again from `setup()`:

![State Machine](Docs/software/sw_statemachine.png)

- **`FIRST_MEASUREMENT`:** Takes the first 100 samples while the text blinks.
- **`ONGOING_MEASUREMENT`:** Shows the voltage and refreshes it with every new average.
- **`SHUTTING_DOWN`:** Starts 8.5 s after reset. Shows the last voltage in dark grey for 1 second, turns off the LCD and enters deep sleep.

### Voltage Divider

The ADC cannot measure 12 V directly, so R1 and R2 divide the battery voltage by **7.627**:

```text
V_battery = V_adc × (1 + R1 / R2) = V_adc × (1 + 220 / 33.2)
```

| Battery | ADC Input |
| :--- | :--- |
| 12.0 V | 1.573 V |
| 12.6 V | 1.652 V |
| 14.4 V | 1.888 V |

The divider is connected before D1, so the voltage drop of the diode does not affect the reading.

### Calibration

ADC errors are multiplied by ~7.6 too. For a precise reading, measure R1 and R2, compare the display with a multimeter, and adjust the resistor, gain and offset values at the top of [main.cpp](Software/AutoBatMon/src/main.cpp).

---

## 📁 Repository Structure

```text
.
├── Docs/
│   ├── requirements.md              # Feature specification
│   └── software/                    # State machine and architecture diagrams
├── Hardware/
│   └── v0-prototype/                # Schematic and photos of the perfboard version
├── Software/
│   └── AutoBatMon/                  # Firmware (PlatformIO project)
│       ├── src/                     # Main code, logger, display fonts and colors
│       ├── lib/                     # TFT_eSPI display library
│       └── platformio.ini           # Build settings, versions and display pins
├── CLAUDE.md                        # Detailed technical notes, also used by Claude Code
├── LICENSE
└── README.md
```

### Versions

| Hardware | Description | Enclosure | Firmware | Status |
| :--- | :--- | :--- | :--- | :--- |
| [v0-prototype](Hardware/v0-prototype) | Perfboard, hand-soldered | none | v0.1 | in test |
| v1 | PCB designed in a CAD tool | v1 | | planned |

- Each hardware version has its own folder. Small corrections stay in the same folder and get a git tag.
- One firmware project serves all the boards, with one PlatformIO environment per hardware version.
- Git tags: `sw-vX.Y` for firmware, `hw-vX.Y` for hardware, `case-vX.Y` for the enclosure.

---

## 🛠️ Build & Configuration

The project is managed via **PlatformIO**.

### Build Environment
- **Environment:** `bee_motion` (ESP32-S2 board definition used in place of the Waveshare board)
- **Framework:** Arduino

### Build Flags (`platformio.ini`)

| Flag | Purpose |
| :--- | :--- |
| `LOG_ENABLED` | `1` = log messages over USB serial; any other value removes them from the firmware |
| `SW_VERSION` / `HW_VERSION` | Versions shown in the start-up log |
| `TFT_...` | Display pins and size |

### Commands

> [!WARNING]
> **Disconnect the battery before connecting USB.** See [Safety](#-physical-assembly--safety).

```bash
cd Software/AutoBatMon

# Compile firmware
pio run

# Upload to device
pio run -t upload

# Open serial monitor
pio device monitor --baud 115200
```

The board is awake for only ~10 seconds per hour, and USB disappears during deep sleep. If the upload does not find the port, hold **BOOT** and press **RESET**.

---

## 🔧 Physical Assembly & Safety

> [!CAUTION]
> **A car battery can deliver hundreds of amps. A short circuit can cause burns or fire.**
>
> - **Never connect USB and the battery at the same time** until diode D3 is fitted and checked (on the v0 prototype it is fitted, but the test with both connected is not done yet). Without it, the USB voltage feeds back into the regulator.
> - **D3 does not isolate the grounds:** the USB ground is connected to the black clip. Check the polarity of the clips before plugging in USB.
> - **Keep fuse F1 on the positive wire,** close to the clip.
> - **Measure only with the engine off** while the TVS diode D2 is not fitted.
> - This is a personal project and it is not certified. **Replicate at your own risk.**

### Top Side

<img src="Hardware/v0-prototype/pcb_autobatmon_top_v0.jpg" alt="Prototype - top side" width="400">

- **Waveshare board** (left) — microcontroller, LCD, USB-C connector, BOOT and RESET buttons.
- **Screw terminal** (top right) — battery input.
- **Voltage divider and power supply** (right) — R1, R2, D1, C1, C2 and the L7805CV regulator.
- **Diode D3** (center) — between the regulator output and the Waveshare board, with the band towards the board.
- **Fuse F1** (above the board) — in series with the red battery wire.

### Bottom Side

<img src="Hardware/v0-prototype/pcb_autobatmon_bot_v0.jpg" alt="Prototype - bottom side" width="400">

The connections are made with solder and short wires.

---

## 📝 License

This project is released under the [MIT License](LICENSE). Third-party parts keep their own licenses:

- **TFT_eSPI** display library: [license](Software/AutoBatMon/lib/TFT_eSPI/license.txt).
- **[DSEG](https://github.com/keshikan/DSEG)** font by keshikan, converted to an Adafruit GFX header, with a redrawn letter V and renamed `Voltmeter7Seg`: [SIL Open Font License 1.1](Software/AutoBatMon/src/gui/Fonts/DSEG-LICENSE.txt).
