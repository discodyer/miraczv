<!-- SPDX-License-Identifier: Apache-2.0 -->

# MiracZV SimpleFOC

This application integrates SimpleFOC with a Zephyr three-PWM power stage and
an AS5600 magnetic encoder. SimpleFOC is fetched as a west project; only the
Zephyr adapter in `modules/simplefoc` is maintained in this repository.

## Default wiring

| Signal | HPM5300EVK pin | Header | Devicetree |
|---|---|---|---|
| Phase A PWM (UH) | PA30 | J7[7] | `pwm0` channel 6 |
| Phase B PWM (VH) | PA28 | J7[9] | `pwm0` channel 4 |
| Phase C PWM (WH) | PA26 | J7[11] | `pwm0` channel 2 |
| Driver enable | PA25 | P1[26] | `enable-gpios` |
| AS5600 module VCC | 5 V for the tested regulated module | Module supply | — |
| AS5600 GND | GND | P1[6] or P1[9] | — |
| AS5600 SCL | PB02 | P1[28] | `i2c0` |
| AS5600 SDA | PB03 | P1[27] | `i2c0` |

J7 also exposes the low-side PWM signals on pins 8, 10 and 12, and the QEI
inputs on pins 1, 3 and 5. This application uses the U/V/W high-side signals
on pins 7, 9 and 11 because the SimpleFOC Mini contains its own three
half-bridges.

The motor power supply must be provided by the SimpleFOC Mini board, not by the
EVK. Connect the EVK ground and the motor supply ground together.

The default overlay assumes the SimpleFOC Mini v1.0/v1.1 style interface: three
PWM inputs and one common enable input. Boards with separate phase-enable
inputs or current-sense outputs need a board-specific overlay and driver
extension.

The connected power stage was identified by the user as an MS8313-based V1.0
board. Its schematic and any additional phase-current sensing circuitry have
not been verified. The application currently connects only PWM and enable
signals to this board and uses voltage torque control without current feedback.
Do not infer current-sensing capability from the driver-chip name or the
V1.0 board label alone.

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
| `knob` | 36 detents per revolution with one-count spring hysteresis |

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

## Haptic knob

```sh
west build -p always -b hpm5300evk/hpm5361 -d build/simplefoc/knob \
  miraczv/apps/simplefoc -- -DEXTRA_CONF_FILE=prj_knob.conf
west flash -d build/simplefoc/knob
```

The retained profile provides 36 positions per revolution (10 degrees per
step), matching the final small-center hysteresis trial. It uses voltage
torque control with an external spring and damping calculation. The MS8313
V1.0 power stage currently has no connected phase-current feedback, so these
are voltage commands rather than measured torque.

| Setting | Knob profile |
| --- | --- |
| Spring gain | 8106 mV/rad; approximately 0.846 V peak |
| Damping gain | 80 mV/(rad/s), capped at 240 mV |
| Holding deadband | 3 encoder counts, approximately 0.264 degrees per side |
| Spring position hysteresis | 1 encoder count, approximately 0.088 degrees per side |
| Velocity filter | 5 ms |
| AS5600 slow filter | 2x; volatile CONF bits only, with readback validation |
| Output / alignment limits | 2 V / 1 V |

`CONFIG_SIMPLEFOC_APP_KNOB_POSITION_HYSTERESIS_COUNTS` controls the spatial
hysteresis applied only to spring position. Set it to zero to disable it.
Raw position still selects detents, constrains restoring direction, and
provides electrical commutation. This avoids adding a time-domain angle
filter, but does introduce a small spatial lag. The spring envelope is squared
sine, with zero slope at the holding deadband and detent midpoint.

Damping ignores filtered speed below 0.15 rad/s and is suppressed when its
direction disagrees with instantaneous movement. Strength fades with filtered
speed from 3 to 8 rad/s; normal release is limited to a full-scale change over
10 ms. Raw or filtered speed at or above 8 rad/s immediately releases output.
Strength recovers over 150 ms. Fast spinning intentionally has weaker detents.

The AS5600 adapter reads STATUS and RAW_ANGLE in one I2C burst. Velocity uses
samples at least 2 ms apart and returns to zero when position stops changing.
The control loop samples position, calculates its command, and applies it with
a fresh commutation sample. Remaining sleep targets a 1 ms period; measured
interval and maximum work time are logged every 500 ms with deferred logging.
The motor is disabled on a sensor read error or a control interval over 20 ms.

`CONFIG_SIMPLEFOC_APP_KNOB_FAST_FILTER` selects the AS5600 2x filter for knob
operation. Disabling it selects 16x instead. Filter configuration is checked
before alignment. `CONFIG_SIMPLEFOC_APP_ALIGN_RAMP_MS` softens initial field
application; alignment still deliberately moves the rotor in both directions.
Startup aborts on sensor errors or a failed pole-pair check.

The HPM PWM driver keeps its shared counter running during existing-channel
duty updates. The knob configuration also enables
`CONFIG_PWM_HPMICRO_UPDATE_ON_RELOAD` to latch updates at the period boundary;
this reserves comparator 23 from raw capture and reference-output use.
Physical waveform verification requires an oscilloscope or the PWM loopback
fixture, which is different from the motor wiring.

Run the retained host regression test from the workspace root:

```sh
g++ -std=c++17 -Wall -Wextra -Werror \
  miraczv/apps/simplefoc/tests/detent_profile.cpp -o /tmp/detent-profile-test
/tmp/detent-profile-test
```

It checks restoring direction, symmetry, periodicity, midpoint continuity,
encoder-count ripple, hysteresis tracking and peak preservation, damping,
speed release, recovery, and voltage limits.

Testing found smaller angular jumps with one-count hysteresis. Light hand
force below the detent barrier still caused a slight vibration, while the
released knob remained stable. This remains under investigation; neither
current regulation nor elimination of loaded torque ripple has been verified.

The tested AS5600 module includes a regulator and requires a 5 V module
supply; at 3.3 V its weak-magnet indication and alignment were intermittent.
This module requirement should not be applied to a bare AS5600 or a different
module without checking its circuit.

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
