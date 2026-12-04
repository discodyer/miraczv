<!-- SPDX-License-Identifier: Apache-2.0 -->

# SimpleFOC Zephyr adapter

This module provides the Zephyr integration for
[SimpleFOC](https://github.com/simplefoc/Arduino-FOC). The upstream library is
not copied into this repository; it is fetched as a west project:

| Item | Value |
|---|---|
| Upstream | `simplefoc/Arduino-FOC` |
| Version | 2.4.0 |
| Commit | `b3d8f3931342ae68a980d0140e24b9048eba098b` |
| West path | `modules/lib/simplefoc` |
| License | MIT |

Run `west update simplefoc` after cloning or after changing the revision in
[`west.yml`](../../west.yml).

`port/` contains the MiracZV-owned adaptation:

- `Arduino.h`: minimal Arduino C++ compatibility types and declarations.
- `arduino_compat.cpp`: Zephyr time and delay wrappers.
- `zephyr_bldc_driver3pwm.*`: SimpleFOC `BLDCDriver` implementation using the
  Zephyr PWM and GPIO APIs.
- `zephyr_as5600_sensor.*`: SimpleFOC `Sensor` wrapper that reads the AS5600
  raw angle over I2C and requires only the magnet-detected status bit.

The build compiles only the upstream sources required by the application. It
does not compile SimpleFOC command-line, debug, Arduino Wire, or
Arduino-hardware-specific drivers. Debug output is disabled with
`SIMPLEFOC_DISABLE_DEBUG` so the integration does not depend on Arduino
`Print` or `String`.
