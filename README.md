# AutoBatMon

Voltmeter for 12 V car batteries, based on the Waveshare ESP32-S2-LCD-0.96 board. Clip it to the
battery: it measures the voltage, shows it on the LCD for a few seconds, then goes to deep sleep and
repeats every hour.

> **Safety:** do not connect USB and the battery at the same time until diode D3 is fitted and
> checked. Details in [CLAUDE.md](CLAUDE.md#safety-rule).

## Versions

| Hardware | Description | Enclosure | Firmware | Status |
|---|---|---|---|---|
| [v0-prototype](Hardware/v0-prototype) | Perfboard, hand-soldered | none | v0.1 | in test |
| v1 | PCB designed in a CAD tool | v1 | | planned |

## Folders

| Folder | Content |
|---|---|
| [Docs](Docs) | [Requirements](Docs/requirements.md), software diagrams, [schematic of the Waveshare board](https://files.waveshare.com/upload/b/be/ESP32-S2-LCD-096_Sch.pdf) |
| [Hardware](Hardware) | One folder per hardware version: schematic, PCB, photos, fabrication files |
| Enclosure | Not created yet. One folder per version, with the number of the PCB it fits |
| [Software/AutoBatMon](Software/AutoBatMon) | Firmware (PlatformIO), shared by all the hardware versions |

## Version rules

- New hardware folder only for a really different design. Small corrections (v1.1) stay in the same
  folder and get a git tag.
- One firmware project for all the boards: each hardware version gets its own environment in
  `platformio.ini`, with its pins and resistor values.
- Git tags: `sw-vX.Y` for firmware, `hw-vX.Y` for hardware, `case-vX.Y` for the enclosure.

## Build

Open `Software/AutoBatMon` in VS Code with the PlatformIO extension, or run:

```bash
pio run -d Software/AutoBatMon
```

## License

[MIT](LICENSE). Third-party parts keep their own licenses: the TFT_eSPI library
([license](Software/AutoBatMon/lib/TFT_eSPI/license.txt)) and the
[DSEG](https://github.com/keshikan/DSEG) font by keshikan, converted to an Adafruit GFX header
([SIL Open Font License 1.1](Software/AutoBatMon/src/gui/Fonts/DSEG-LICENSE.txt)).
