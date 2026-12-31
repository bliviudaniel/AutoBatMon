# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview: portable voltmeter for 12 V car batteries

Firmware for a voltmeter with crocodile clips: clip it to the battery, it powers up and
shows the voltage. Currently, it is not permanently connected but in the future it will be. Wi-Fi and Bluetooth are not yet used.

- Board: Waveshare ESP32-S2-LCD-0.96 (ESP32-S2FH4, 4 MB flash, 8 MB external PSRAM)
- Toolchain: PlatformIO, Arduino framework
- Language for talking to the user: English. Project files are written in English.

## SAFETY RULE

**Never connect USB and the battery at the same time until D3 is fitted and checked.** D3 (1N5819)
isolates the L7805CV output from VSYS; without it, USB feeds back into the L7805CV. D3 was
soldered on the prototype on 2026-12-31, with the band towards VSYS (seen in the photo), but check 3
below is not done yet: ask the user. Until then:

- flash the board only with the battery disconnected.

Checks for D3, with a USB phone charger instead of a laptop:

1. battery only: VSYS = 4.6-4.8 V;
2. USB only: L7805CV OUT close to 0 V (~4.7 V means D3 is reversed or bypassed);
3. both: VSYS below 5.2 V.

Measured by the user (v0): USB only, L7805CV OUT = 3 mV (check 2 passed). Battery only, at 12.3 V:
L7805CV IN = ~12 V, OUT = 5.04 V, ADC_BAT = 1.600-1.607 V (1.613 V expected). VSYS (check 1) was not
measured directly.

D3 does not isolate the grounds: the USB ground is connected to the black clip, and F1 does not
protect that path. With both connected, use a USB isolator (ADuM3160 / ADuM4160), or a laptop
running only on its own battery, and check the clip polarity before plugging in USB.

## Folder structure

- `Docs/`: requirements, software diagrams, datasheets (third-party PDFs: link them, do not commit them).
- `Hardware/<version>/`: one folder per hardware version. Current: `v0-prototype`. The first CAD design
  goes to `Hardware/v1/`, with the fabrication files in `Hardware/v1/fabrication/`. Small corrections
  stay in the same folder and get a git tag.
- `Enclosure/<version>/`: not created yet; same version number as the PCB it fits.
- `Software/AutoBatMon/`: one firmware project for all the hardware versions. Do not copy it per
  version: add a PlatformIO environment for each board, with its own `HW_VERSION`.
- Planned git tags: `sw-vX.Y`, `hw-vX.Y`, `case-vX.Y`. Keep the version table in `README.md` up to date.

## Commands

The PlatformIO project is in `Software/AutoBatMon`, not in the repository root. `pio` is not
on the PATH; use the full path. The only environment is `bee_motion`.

```bash
~/.platformio/penv/bin/pio run -d Software/AutoBatMon                  # build
~/.platformio/penv/bin/pio run -d Software/AutoBatMon -t upload        # flash: read the SAFETY RULE first
~/.platformio/penv/bin/pio device monitor -b 115200                       # serial log
~/.platformio/penv/bin/pio run -d Software/AutoBatMon -t clean
```

There are no tests yet (`test/` holds only the PlatformIO README) and no lint configuration.

## Firmware structure

- `Docs/requirements.md` is the feature specification. Requirements are numbered (Req5.4, Req6.2, ...).
- Flow, all in `src/main.cpp`: `setup()` initializes serial, pins and LCD, shows "Measuring
  voltage", then creates the FreeRTOS task `taskMain`. Waking up from deep sleep is a reset, so
  every cycle starts again from `setup()`.
- `taskMain` is a state machine (`enum class State`) that runs every 20 ms, one ADC sample per run:
  `FIRST_MEASUREMENT` (blinking text) -> `ONGOING_MEASUREMENT` (green voltage, new average every
  2 s) -> `SHUTTING_DOWN` (dark grey voltage, LCD off, deep sleep). At `SHUTDOWN_START_MS` any state
  goes to `SHUTTING_DOWN` and the average in progress is dropped. Keep this structure: the user
  wants the logic easy to follow in a review.
- Diagrams in `Docs/software/`: `sw_statemachine.png`, `sw_arch_static.png` (modules and dependencies) and
  `sw_arch_dynamic.png` (call tree of each task). They are drawn by hand from the code, so they must be
  updated when the states, modules or calls change.
- Hard limit: at most 10 s awake, counted from the start of `setup()`, without the bootloader (Note7.5).
  The shutdown sequence takes ~1.2 s, hence `SHUTDOWN_START_MS` = 8500; 9.68 s measured on the board.
  Keep the margin when changing it.
- The entire screen is cleared before every new voltage value, even if the value is the same. The
  flicker is intentional (user decision): it shows that a new average was computed.
- Code style (user rules): at most one `return` per function, at its end; explicit boolean
  expressions (`x == true`, `x == false`, not `x` or `!x`) in conditions.
  Exception, kept on purpose by the user: `!SERIAL_PORT` in `setup()`.
  Doxygen comments (`/** @brief ... */`, `///<`) for files, functions (with `@param` and `@return`),
  global variables, macros and data types; plain `//` comments inside functions.
- Divider values, calibration gain/offset and all timings are `#define`s at the top of `main.cpp`.
- The board is awake ~10 s per hour, and USB disappears in deep sleep. If the upload does not find
  the port, hold BOOT and press RESET to enter the bootloader.
- Logging: use the `Log*` macros from `src/Logger.h`. They compile to nothing unless
  `LOG_ENABLED=1` is defined in `platformio.ini`. They do not add a newline: end messages with `\n`.
  First argument: the file (`"main"`). Second: the task the function is called from, `"setup"` or
  `"taskMain"`, not the function name.
  With logging on and no USB host, start-up waits 1 s for the serial port.
- `lib/TFT_eSPI` is a vendored copy (2.5.43). Configure it only through the build flags in
  `platformio.ini`: `USER_SETUP_LOADED=1` makes it ignore `User_Setup.h`.
  Never set `TFT_MISO=-1`: on ESP32-S2 the library replaces it with the MOSI pin, and Arduino core 3.x then
  stops the SPI bus and detaches the clock pin (blank LCD, normal log). Use a free pin (GPIO12).
- `src/gui/` and `src/gui/Fonts/` are on the include path. `main.cpp` includes only
  `gui/gui.h`, which pulls in TFT_eSPI, `colors.h` and the fonts: add new GUI headers there. Keep
  the `gui/` prefix in the include: PlatformIO's dependency finder ignores the `-I` flags, so with
  plain `gui.h` the build does not find TFT_eSPI. Fonts are Adafruit GFX headers, colors are RGB565.
  The repository is public: keep only the fonts in use, each with its license file next to it.
- The voltage uses `Voltmeter7Seg_Bold24pt7b` (47 px digits, Req6.2): the DSEG7 Classic Bold font with a
  redrawn V. It must not be named "DSEG" (reserved font name in the license). "13.5V" is 148 px wide on
  the 160 px screen, so there is no room for a larger size or more characters.

## Hardware

Schematic: `Hardware/v0-prototype/schematics_autobatmon_v0.png`. Waveshare board schematic: [PDF on the Waveshare website](https://files.waveshare.com/upload/b/be/ESP32-S2-LCD-096_Sch.pdf); the local copy `Docs/datasheets/ESP32-S2-LCD-096_Sch.pdf` is not in git (copyright).

The initial hardware version (v0) is implemented on a pref-board with manually soldered traces between components. See the pictures `pcb_autobatmon_bot_v0.jpg` and `pcb_autobatmon_top_v0.jpg` in `Hardware/v0-prototype/`.

```
Clip + ----[F1 500 mA]--+--------+--------+--[SR150]--+-- L7805CV --+--[D3 1N5819]-- VSYS (pin 39)
                        |        |                    |             |
                     R1 220k    D2 *               C1 4.7uF      C2 0.1uF
                        |     1.5KE22CA             50 V            |
                        +--- ADC0 / GPIO6 (pin 31)    |             |
                        |        |                    |             |
                     R2 33.2k    |                    |             |
                        |        |                    |             |
Clip - -----------------+--------+--------------------+-------------+-- GND (pin 38)

* D2 (TVS) is NOT populated yet.
```

Netlist:

| Net | Connections |
|---|---|
| BAT_IN | clip +, F1.1 |
| VBAT_F | F1.2, R1.1, D2.1 (not populated), D1 anode |
| VIN_REG | D1 cathode, C1 +, U1 IN |
| +5V | U1 OUT, C2.1, D3 anode |
| VSYS | D3 cathode, board pin 39 |
| ADC_BAT | R1.2, R2.1, board pin 31 (GPIO6) |
| GND | clip -, D2.2 (not populated), C1 -, U1 GND, C2.2, R2.2, board pin 38 |

| Part | Value | Status |
|---|---|---|
| F1 | 500 mA glass fuse + clips, on the positive wire, close to the clip | available |
| D1 | SR150 (Schottky, 1 A / 50 V), band towards the L7805CV | available |
| D3 | 1N5819 (Schottky, 1 A / 40 V), band towards the ESP32 board (VSYS) | fitted, check 3 to be done |
| U1 | L7805CV (IN, GND, OUT seen from the front) | available |
| C1 | 4.7 uF / 50 V electrolytic | available |
| C2 | 0.1 uF ceramic | available |
| R1 / R2 | 220k / 33.2k, 1% | available, to be measured |
| D2 (TVS) | 1.5KE22CA, bidirectional, between VBAT_F and GND | **NOT POPULATED yet** |
| Crocodile clips | 2 pcs | to be found |

- Without the TVS, measure only with the engine off. Leave room for D2 on the PCB.
- Do not move F1 to the GND side: a short between the red wire and the car body would
  bypass the fuse.
- Alternative to U1: the DD4012SA module, 5 V version (input up to 40 V, ~1.5 mA no-load,
  same pin order: VI, GND, Vo). It needs a 47 uF / 50 V electrolytic at the input.
- D3 replaces the wire between U1 OUT and pin 39; C2 stays on the U1 side. VSYS is ~4.7 V, within the
  TPS63000 input range (1.8-5.5 V). The Waveshare board already has a diode from VBUS to VSYS.
- D3 and D1 are not interchangeable: keep the 50 V SR150 at the battery input.
- The divider is connected before D1, so the diode drop does not affect the reading.
- Below ~7.3 V at the battery, the L7805CV drops out of regulation. The on-board TPS63000
  (buck-boost) keeps the 3.3 V rail up for a while longer, but the real limit has not been
  measured.

## Pins (from the Waveshare schematic)

| Function | GPIO | Notes |
|---|---|---|
| Battery voltage | 6 | ADC1, header pin 31; C33 = 100 nF to GND, already on the board |
| LCD CS | 9 | |
| LCD CLK | 10 | |
| LCD MOSI | 11 | |
| LCD DC | 18 | |
| LCD RST | 21 | |
| LCD backlight | 45 | active HIGH through an NMOS; strapping pin, no external pull-up |
| BOOT button | 0 | active LOW; usable as a button after start-up |
| TPS63000 PS/SYNC (PWR_PS) | 33 | LOW = power save; pulled up to VSYS through R19; see Deep sleep |
| USB D- / D+ | 19 / 20 | native USB, no USB-UART converter in the schematic |

LCD: 0.96", 160x80, ST7735S controller, SPI.

## Measurement

- V_battery = V_adc * (1 + R1/R2). Nominal ratio: **7.627**.
- Reference points: 12.0 V -> 1.573 V; 12.6 V -> 1.652 V; 14.4 V -> 1.888 V at the ADC.
- 11/12 dB attenuation. The recommended range on the ESP32-S2 is 0-2.5 V, i.e. ~19 V at the
  battery.
- Use `analogReadMilliVolts()`, which applies the factory calibration.
- Divider impedance ~29k with 100 nF: tau ~2.9 ms. Wait at least 15 ms after power-up
  before the first reading.
- Average several readings; a few tens per second are enough for the display.
- The ADC error is multiplied by ~7.6, so calibration against a multimeter is required.
  Keep R1, R2, gain and offset in a single place that is easy to edit.

Measured values, to be filled in:

- R1 = ____ ohm
- R2 = ____ ohm
- multimeter / displayed = ____ V / ____ V (ideally at two points, ~11 V and ~14 V)

## Features

See the file `Docs/requirements.md`. The state-of-charge and charging notes below are background; they are
not in the requirements yet.

Approximate values for a lead-acid battery that has rested for a few hours:

| Voltage | State of charge |
|---|---|
| >= 12.7 V | ~100% |
| 12.4 V | ~75% |
| 12.2 V | ~50% |
| 12.0 V | ~25% |
| <= 11.8 V | discharged |

- Above ~13.2 V the battery is probably being charged: show that state, not a percentage.
- The percentage is an estimate. Resting voltage does not show the battery's health.
- While cranking, below ~9.6 V on a charged battery is suspicious. Sample every 5-10 ms.

## Deep sleep (optional for the portable version)

- Decision: no extra button. Wake-up is done with RESET or via timer expiration.
- RESET clears `RTC_DATA_ATTR` variables. Data that must be kept goes into `Preferences`.
- Before sleeping: LCD in sleep mode, GPIO45 (backlight) LOW, GPIO33 (PWR_PS) LOW, LCD CS and RST
  HIGH. Latch them with `gpio_hold_en()` and `gpio_deep_sleep_hold_en()` (GPIO45 and GPIO33 are not
  RTC pins). Call `gpio_hold_dis()` on all of them at start-up.
- GPIO33 drives the TPS63000 PS/SYNC pin (connection confirmed by the user). Datasheet SLVS520C:
  LOW = power-save mode, HIGH = power-save disabled; VIL max 0.4 V, VIH min 1.2 V, so 3.3 V logic is
  fine. In power-save mode the converter stops switching at light load (inductor current below
  ~300 mA); quiescent current is ~50 uA. While awake the firmware drives it HIGH.
- With GPIO33 LOW, R19 (100k to VSYS) draws ~50 uA. Still to do: measure the sleep current with
  GPIO33 LOW and HIGH.

## To check at the first build

- `platformio.ini`: it is already created, using Smart Bee Motion board as replacement for Waveshare ESP32-S2 Pico LCD board
- Serial over native USB: `-DARDUINO_USB_MODE=0 -DARDUINO_USB_CDC_ON_BOOT=1`.
- The LCD library: TFT_eSPI initially, maybe replaced by LovyanGFX later


## Next stages: PCB and enclosure

Start after the prototype board test, with KiCad and FreeCAD over MCP, if those servers are
installed.

- PCB: start from the netlist above. Mark D2 as DNP. Check the footprints against the real
  parts: Waveshare board (2x20 pins, 2.54 mm pitch), F1 clips, L7805CV (TO-220).
- Connect R2 and the board GND close to pin 38.
- Enclosure: LCD window, access to RESET and USB, cable exit. The L7805CV dissipates
  ~0.6 W, so it needs airflow. Ask the user for dimensions, do not assume them.

## Later: permanent in-car version

Not part of the current version. It would need:

- D2 (TVS) populated, mandatory, and an automotive fuse next to the positive terminal;
- 1N4007 instead of SR150;
- deep sleep with timer wake-up for periodic measurements;
- a 5 V buck module with at least 40 V input and low no-load current, instead of the
  L7805CV (~5 mA). Candidates: the 6-40 V "Style 2" module (0.1 mA claimed) or DCE003
  (7-100 V, 1 mA claimed). Measure the output and the no-load current before connecting the
  board;
- 2x220k / 2x33.2k divider (same ratio, ~25 uA).
