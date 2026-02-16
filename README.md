# STM32WL55JCIx_peripherals_api (STM32WL55)

Base firmware for STM32WL55 (CM4), generated with STM32CubeMX and built with CMake/Ninja.

## Structure

- `Core/`: application code
- `Drivers/`: CMSIS and HAL
- `App/Inc`, `App/Src`: portable peripheral APIs imported from the ESP32-C6 repo and adapted for STM32 HAL integration
- `cmake/`: toolchain and CubeMX integration
- `STM32WL55JCIx_peripherals_api.ioc`: CubeMX project configuration
- `.vscode/`: build/flash/debug integration for VS Code

## Requirements

- STM32CubeCLT installed
- ST-LINK and STM32CubeProgrammer
- CMake + Ninja

## Build

```bash
cmake --preset Debug
cmake --build --preset Debug -j
```

Main output artifact:

- `build/Debug/STM32WL55JCIx_peripherals_api.elf`

## Flash and Debug (VS Code)

- Flash: `Flash Debug (ST-LINK)` task
- Flash (toolbar): `STM32 Flash (Only)` launch profile
- Debug: `STM32 Debug (ST-LINK)` launch config (`F5`)

## Notes

- Project is configured for CMake (`ProjectManager.TargetToolchain=CMake` in `.ioc`)
- Code inside `USER CODE` blocks is preserved during CubeMX re-generation

## Imported APIs

The following APIs from `esp32-c6-peripherals-api` were integrated and ported to this repository:

- `dht20_api` (sensor protocol + filtering)
- `display_api` / `display_image` (ST7789-oriented drawing API)
- `knob_api` (rotary encoder polling and button events)

STM32 integration strategy:

- ESP-IDF dependencies were replaced with a lightweight status layer (`fw_status_t`).
- Hardware access is provided through callback interfaces so each board can bind its own HAL handles and GPIO mapping.
- Source paths:
  - `App/Inc/dht20_api.h`, `App/Src/dht20_api.c`
  - `App/Inc/display_api.h`, `App/Src/display_api.c`
  - `App/Inc/display_image.h`, `App/Src/display_image.c`
  - `App/Inc/knob_api.h`, `App/Src/knob_api.c`

## Wiring (Suggested)

Target board: `NUCLEO-WL55JC` (3.3V logic).

Connector pinout mapping is intentionally omitted until final board-revision validation.
GPIO function mapping below should still be validated against your schematic.

Suggested external wiring groups for imported APIs:

- DHT20 (I2C):
- `VCC` -> `3V3`
- `GND` -> `GND`
- `SCL` -> `PB8` (`I2C1_SCL`)
- `SDA` -> `PB7` (`I2C1_SDA`)

- ST7789 SPI display (4-wire SPI):
- `VCC` -> `3V3`
- `GND` -> `GND`
- `SCL/SCK` -> `PA5` (`SPI1_SCK`)
- `SDA/MOSI` -> `PA7` (`SPI1_MOSI`)
- `CS` -> `PA4`
- `DC` -> `PA1`
- `RST` -> `PA0`
- `BL` -> `PB5`

- Rotary encoder (CLK/DT/SW):
- `VCC` -> `3V3`
- `GND` -> `GND`
- `CLK` -> `PB3`
- `DT` -> `PB4`
- `SW` -> `PB6`

Notes:

- Enable and configure these peripherals/pins in `STM32WL55JCIx_peripherals_api.ioc` before using runtime wiring.
- Keep all peripherals at `3.3V` only.
- If your display module is not 3.3V tolerant, use proper level shifting.

## BOM (Suggested)

- 1x `NUCLEO-WL55JC` development board
- 1x `DHT20` I2C temperature/humidity sensor module
- 1x `ST7789` SPI TFT display module (170x320)
- 1x Incremental rotary encoder module with push button (EC11 class)
- Dupont jumper wires (male-female / male-male as needed)
- 1x Breadboard (optional)
- USB cable for NUCLEO board power/debug

## Licensing

This repository contains:

- Project-authored code: licensed under BSD-2-Clause (`LICENSE`).
- Third-party code (ST/CMSIS): remains under each component's original license terms.

Required third-party license references:

- `Drivers/STM32WLxx_HAL_Driver/LICENSE.txt`
- `Drivers/CMSIS/LICENSE.txt`
- `THIRD_PARTY_LICENSES.md`

### Compliance rules

- Do not remove/modify ST or ARM copyright/license headers.
- Do not relicense third-party files as BSD-2-Clause.
- When redistributing source or binaries, keep all applicable notices and license texts.
