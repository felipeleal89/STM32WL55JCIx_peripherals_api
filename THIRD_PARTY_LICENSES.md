# Third-Party Licenses

This document summarizes third-party components included in this repository and
their respective licenses.

## Components

1. STM32WL HAL Driver
- Path: `Drivers/STM32WLxx_HAL_Driver/`
- Local reference: `Drivers/STM32WLxx_HAL_Driver/LICENSE.txt`
- Terms: applicable STM32Cube package license; if absent, BSD-3-Clause.

2. CMSIS
- Path: `Drivers/CMSIS/`
- Local reference: `Drivers/CMSIS/LICENSE.txt`
- Terms: Apache License 2.0.

3. Imported API baseline (ESP32-C6 peripherals repository)
- Origin: `esp32-c6-peripherals-api` (source repository)
- Integrated modules: `dht20_api`, `display_api`, `display_image`, `knob_api`
- Terms: 0BSD (`SPDX-License-Identifier: 0BSD` in source headers)
- Notes: APIs were adapted for STM32 portability (callbacks + HAL-friendly integration).

## Repository policy

- The `BSD-2-Clause` license in `LICENSE` applies to project-authored code.
- Third-party code keeps its original license and is not relicensed by this project.

## Practical rules

- Preserve license files and copyright notices.
- When distributing firmware/binaries, include documentation with applicable
  third-party license references.
- When adding new third-party code, register name, path, and license here.
