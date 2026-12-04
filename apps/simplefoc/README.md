<!-- SPDX-License-Identifier: Apache-2.0 -->

# MiracZV SimpleFOC

This application integrates SimpleFOC with a Zephyr three-PWM power stage and
an AS5600 magnetic encoder. SimpleFOC is fetched as a west project; only the
Zephyr adapter in `modules/simplefoc` is maintained in this repository.

## Default wiring

| Signal | HPM5300EVK pin | Header | Devicetree |
|---|---|---|---|
| Phase A PWM (UH) | PA30 | J7[5] | `pwm0` channel 6 |
| Phase B PWM (VH) | PA28 | J7[9] | `pwm0` channel 4 |
| Phase C PWM (WH) | PA26 | J7[11] | `pwm0` channel 2 |
| Driver enable | PA25 | P1[26] | `enable-gpios` |
| AS5600 VCC | 3.3 V | P1[1] or P1[17] | — |
| AS5600 GND | GND | P1[6] or P1[9] | — |
| AS5600 SCL | PB02 | P1[28] | `i2c0` |
| AS5600 SDA | PB03 | P1[27] | `i2c0` |

J7 also exposes the low-side PWM signals on pins 7, 10 and 12. This
application uses the U/V/W high-side signals because the SimpleFOC Mini
contains its own three half-bridges.

The motor power supply must be provided by the SimpleFOC Mini board, not by the
EVK. Connect the EVK ground and the motor supply ground together.

The default overlay assumes the SimpleFOC Mini v1.0/v1.1 style interface: three
PWM inputs and one common enable input. Boards with separate phase-enable
inputs or current-sense outputs need a board-specific overlay and driver
extension.

## Build

```sh
west update simplefoc
export ZEPHYR_EXTRA_MODULES=/path/to/hpm-zephyr
west build -b hpm5300evk/hpm5361 -d build/simplefoc miraczv/apps/simplefoc
west flash -d build/simplefoc
```

Run the complete build matrix with:

```sh
miraczv/apps/simplefoc/scripts/build-matrix.sh
```

The matrix builds:

| Profile | Purpose |
|---|---|
| `default` | AS5600 enabled, motor output disabled |
| `bringup` | Sensorless PWM/GPIO/time self-test |
| `motor-safety` | Motor enabled build; startup must abort when AS5600 is absent |
| `ram` | `CONFIG_XIP=n` RAM build |

The current board runner downloads a RAM image but does not resume it. Use:

```sh
miraczv/apps/simplefoc/scripts/flash-ram.sh
```

The script reads the ELF entry point and passes it to OpenOCD as a post-load
`resume` command.

The default configuration does not enable the motor. It initializes the PWM
peripheral, probes the AS5600 and then idles. This is intentional: verify the
sensor and power-stage wiring before enabling closed-loop control.

To enable motor calibration and the control loop:

```conf
CONFIG_SIMPLEFOC_APP_MOTOR_ENABLE=y
```

The application is configured for the 12N14P, 220KV 2804 motor:

```conf
# 12N14P: 14 magnets / 2 = 7 pole pairs
CONFIG_SIMPLEFOC_MOTOR_POLE_PAIRS=7
# 12 V bench supply
CONFIG_SIMPLEFOC_MOTOR_SUPPLY_MV=12000
```

`12N14P` means 14 permanent magnets, so SimpleFOC uses 7 pole pairs. The
220KV rating is not a commutation parameter; it only predicts approximately
2640 RPM at 12 V with no load. SimpleFOC uses the pole-pair count, supply
voltage and measured phase resistance/inductance for control. If the motor is
run from a different supply, update `CONFIG_SIMPLEFOC_MOTOR_SUPPLY_MV`
accordingly.

## Current status

The skeleton builds and boots on the HPM5300EVK. PWM0 initializes with PA30,
PA28 and PA26 as the three phase outputs, with the driver enable held low. The
AS5600 is accessed directly over I2C0 at address `0x36`; only the `MD` status
bit is required, so a marginal magnet that reports `ML` can still be used for
bring-up. If the sensor is not wired or powered, startup reports an I2C error
and then leaves the motor output disabled.

The `bringup` profile does not require the AS5600 and checks:

- PWM period and per-channel clock rate.
- Zero-duty, 25% duty and zero-duty writes on all three phases.
- PA25 enable GPIO low/high/low writes.
- The SimpleFOC `micros()` time base against a 2 ms sleep.
- Final PWM zero and enable-low state.

Expected bring-up log:

```text
I: Bring-up test: PWM period 40000 ns
I: PWM A: device=pwm@f0318000 channel=6 clock=160000000 Hz OK
I: PWM B: device=pwm@f0318000 channel=4 clock=160000000 Hz OK
I: PWM C: device=pwm@f0318000 channel=2 clock=160000000 Hz OK
I: Enable GPIO gpio@0 pin 25: LOW/HIGH/LOW writes OK
I: micros() 2 ms sleep measured as 2033 us
I: BRINGUP TEST PASSED
```

`motor-safety` is expected to stop with `AS5600 sensor init failed: -5` while
the sensor is absent. This confirms the firmware does not enter motor
calibration without a valid encoder.

The current tests verify the driver API calls and internal timing. Physical PWM
waveforms and the PA25 voltage level still need a logic analyzer, oscilloscope
or meter once the power stage is connected.

Before enabling `CONFIG_SIMPLEFOC_APP_MOTOR_ENABLE`, verify:

- The SimpleFOC Mini power stage and the EVK share a common ground.
- The motor supply is connected only to the power stage, not to an EVK header.
- PA30, PA28 and PA26 reach the three phase inputs in the expected order.
- The AS5600 responds on I2C0 and the magnet is centered over the sensor.
- `CONFIG_SIMPLEFOC_MOTOR_POLE_PAIRS` and the supply voltage match the motor.
