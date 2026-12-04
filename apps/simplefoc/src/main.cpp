/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "BLDCMotor.h"
#include "Arduino.h"
#include "zephyr_as5600_sensor.h"
#include "zephyr_bldc_driver3pwm.h"
#include "detent_profile.h"

LOG_MODULE_REGISTER(simplefoc_app, CONFIG_LOG_DEFAULT_LEVEL);

#define MOTOR_NODE DT_NODELABEL(simplefoc)

static const struct pwm_dt_spec phase_a = PWM_DT_SPEC_GET_BY_IDX(MOTOR_NODE, 0);
static const struct pwm_dt_spec phase_b = PWM_DT_SPEC_GET_BY_IDX(MOTOR_NODE, 1);
static const struct pwm_dt_spec phase_c = PWM_DT_SPEC_GET_BY_IDX(MOTOR_NODE, 2);
static const struct gpio_dt_spec enable_gpio = GPIO_DT_SPEC_GET_OR(MOTOR_NODE, enable_gpios, {0});

PINCTRL_DT_DEFINE(MOTOR_NODE);

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_SENSOR_ENABLE)
static const struct i2c_dt_spec as5600_i2c = I2C_DT_SPEC_GET(DT_NODELABEL(as5600));
#endif

static ZephyrBLDCDriver3PWM driver(&phase_a, &phase_b, &phase_c, &enable_gpio);
#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_SENSOR_ENABLE)
static ZephyrAs5600Sensor sensor(as5600_i2c);
#endif
static BLDCMotor motor(CONFIG_SIMPLEFOC_MOTOR_POLE_PAIRS);

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_SENSOR_ENABLE)
static void probe_sensor()
{
	float angle;
	float degrees;
	int32_t whole;
	int32_t millionths;
	uint8_t status;
	uint8_t agc;
	uint8_t magnitude_hi;
	uint8_t magnitude_lo;
	uint8_t config[2];
	int ret;

	if (i2c_burst_read_dt(&as5600_i2c, 0x07, config, sizeof(config)) == 0) {
		LOG_INF("AS5600 startup CONF=0x%04x SF=%u", ((uint16_t)config[0] << 8) | config[1],
			config[0] & 3U);
	}
	ret = i2c_reg_read_byte_dt(&as5600_i2c, 0x0B, &status);
	if (ret == 0 && i2c_reg_read_byte_dt(&as5600_i2c, 0x1A, &agc) == 0 &&
	    i2c_reg_read_byte_dt(&as5600_i2c, 0x1B, &magnitude_hi) == 0 &&
	    i2c_reg_read_byte_dt(&as5600_i2c, 0x1C, &magnitude_lo) == 0) {
		LOG_INF("AS5600 status=0x%02x agc=%u magnitude=%u", status, agc,
			(((uint16_t)magnitude_hi & 0x0FU) << 8) | magnitude_lo);
	}

	ret = sensor.readAngle(angle);
	if (ret < 0) {
		LOG_ERR("AS5600 sample failed: %d", ret);
		return;
	}

	degrees = angle * 180.0f / 3.14159265358979323846f;
	whole = (int32_t)degrees;
	millionths = (int32_t)((degrees - whole) * 1000000.0f);
	LOG_INF("AS5600 angle: %d.%06d degrees", whole, abs(millionths));
}
#endif

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_BRINGUP_TEST)
static int run_bringup_test(void)
{
	const struct pwm_dt_spec *phases[] = {&phase_a, &phase_b, &phase_c};
	const char phase_names[] = {'A', 'B', 'C'};
	const uint32_t period_ns = NSEC_PER_SEC / CONFIG_SIMPLEFOC_PWM_FREQUENCY;
	uint32_t start_us;
	uint32_t elapsed_us;
	uint64_t cycles;
	int ret;

	if (period_ns == 0U) {
		LOG_ERR("Invalid PWM frequency");
		return -EINVAL;
	}

	LOG_INF("Bring-up test: PWM period %u ns", period_ns);

	for (size_t i = 0; i < ARRAY_SIZE(phases); i++) {
		ret = pwm_get_cycles_per_sec(phases[i]->dev, phases[i]->channel, &cycles);
		if (ret < 0 || cycles == 0U) {
			LOG_ERR("PWM %c clock query failed: %d", phase_names[i], ret);
			return -EIO;
		}

		ret = pwm_set_dt(phases[i], period_ns, 0);
		if (ret < 0) {
			LOG_ERR("PWM %c zero-duty failed: %d", phase_names[i], ret);
			return ret;
		}

		ret = pwm_set_dt(phases[i], period_ns, period_ns / 4U);
		if (ret < 0) {
			LOG_ERR("PWM %c 25%% duty failed: %d", phase_names[i], ret);
			return ret;
		}

		ret = pwm_set_dt(phases[i], period_ns, 0);
		if (ret < 0) {
			LOG_ERR("PWM %c restore failed: %d", phase_names[i], ret);
			return ret;
		}

		LOG_INF("PWM %c: device=%s channel=%u clock=%llu Hz OK", phase_names[i],
			phases[i]->dev->name, phases[i]->channel, cycles);
	}

	if (enable_gpio.port != NULL) {
		ret = gpio_pin_set_dt(&enable_gpio, 0);
		if (ret < 0) {
			LOG_ERR("Enable GPIO low check failed: %d", ret);
			return -EIO;
		}

		ret = gpio_pin_set_dt(&enable_gpio, 1);
		if (ret < 0) {
			LOG_ERR("Enable GPIO high check failed: %d", ret);
			return -EIO;
		}

		ret = gpio_pin_set_dt(&enable_gpio, 0);
		if (ret < 0) {
			LOG_ERR("Enable GPIO restore failed: %d", ret);
			return -EIO;
		}

		LOG_INF("Enable GPIO %s pin %u: LOW/HIGH/LOW writes OK", enable_gpio.port->name,
			enable_gpio.pin);
	}

	start_us = (uint32_t)micros();
	k_msleep(2);
	elapsed_us = (uint32_t)micros() - start_us;
	if (elapsed_us < 1000U || elapsed_us > 100000U) {
		LOG_ERR("micros() check failed: %u us", elapsed_us);
		return -EIO;
	}

	LOG_INF("micros() 2 ms sleep measured as %u us", elapsed_us);
	driver.disable();
	LOG_INF("BRINGUP TEST PASSED");

	return 0;
}
#endif

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_DETENT_KNOB)
static void run_detent_knob(void)
{
	const float count = _2PI / 4096.0f;
	const float step = _2PI / CONFIG_SIMPLEFOC_APP_DETENT_COUNT;
	DetentProfile profile(
		motor.shaft_angle, step, count * CONFIG_SIMPLEFOC_APP_KNOB_DEADBAND_COUNTS,
		CONFIG_SIMPLEFOC_APP_KNOB_STIFFNESS_MV_RAD / 1000.0f,
		CONFIG_SIMPLEFOC_APP_KNOB_DAMPING_MV_S_RAD / 1000.0f, motor.voltage_limit,
		count * CONFIG_SIMPLEFOC_APP_KNOB_POSITION_HYSTERESIS_COUNTS);
	LowPassFilter velocity_filter(CONFIG_SIMPLEFOC_APP_KNOB_VELOCITY_FILTER_MS / 1000.0f);
	int64_t next_status = k_uptime_get() + 500;
	uint32_t previous_us = (uint32_t)micros();
	uint32_t interval_min_us = UINT32_MAX;
	uint32_t interval_max_us = 0U;
	uint32_t work_max_us = 0U;

	motor.move(0.0f);
	LOG_INF("Haptic knob: %d detents/rev, spring %d mV/rad, damping %d mV/(rad/s)",
		CONFIG_SIMPLEFOC_APP_DETENT_COUNT, CONFIG_SIMPLEFOC_APP_KNOB_STIFFNESS_MV_RAD,
		CONFIG_SIMPLEFOC_APP_KNOB_DAMPING_MV_S_RAD);

	while (true) {
		const uint32_t now_us = (uint32_t)micros();
		const uint32_t elapsed_us = now_us - previous_us;

		previous_us = now_us;
		sensor.update();
		if (sensor.read_errors() != 0U || elapsed_us > 20000U) {
			motor.disable();
			LOG_ERR("Knob stopped: sensor errors=%u loop interval=%u us",
				sensor.read_errors(), elapsed_us);
			return;
		}

		const float angle = motor.shaftAngle();
		const float instant_velocity = (float)motor.sensor_direction * sensor.getVelocity();
		const float velocity = velocity_filter(instant_velocity);
		const float voltage =
			profile.update(angle, velocity, instant_velocity, elapsed_us * 1e-6f);

		motor.move(voltage);
		/* Apply this iteration's command with a fresh commutation angle. */
		motor.loopFOC();
		if (sensor.read_errors() != 0U) {
			motor.disable();
			LOG_ERR("Knob stopped: sensor errors=%u", sensor.read_errors());
			return;
		}

		interval_min_us = MIN(interval_min_us, elapsed_us);
		interval_max_us = MAX(interval_max_us, elapsed_us);
		work_max_us = MAX(work_max_us, (uint32_t)micros() - now_us);
		if (k_uptime_get() >= next_status) {
			LOG_INF("knob angle=%d target=%d mrad velocity=%d mrad/s Uq=%d mV",
				(int32_t)(angle * 1000.0f), (int32_t)(profile.target * 1000.0f),
				(int32_t)(velocity * 1000.0f), (int32_t)(voltage * 1000.0f));
			LOG_INF("Knob loop interval=%u..%u us work max=%u us", interval_min_us,
				interval_max_us, work_max_us);
			interval_min_us = UINT32_MAX;
			interval_max_us = 0U;
			work_max_us = 0U;
			next_status = k_uptime_get() + 500;
		}

		const uint32_t spent_us = (uint32_t)micros() - now_us;

		if (spent_us < 1000U) {
			k_usleep(1000U - spent_us);
		} else {
			k_yield();
		}
	}
}

#endif

int main(void)
{
	int ret;

	LOG_INF("MiracZV SimpleFOC skeleton");

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_SENSOR_ENABLE)
	if (!i2c_is_ready_dt(&as5600_i2c)) {
		LOG_ERR("AS5600 I2C bus is not ready");
		return -ENODEV;
	}
#else
	LOG_INF("AS5600 support disabled; sensorless bring-up mode");
#endif

	ret = pinctrl_apply_state(PINCTRL_DT_DEV_CONFIG_GET(MOTOR_NODE), PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		LOG_ERR("Motor pinctrl apply failed: %d", ret);
		return ret;
	}

	driver.pwm_frequency = CONFIG_SIMPLEFOC_PWM_FREQUENCY;
	driver.voltage_power_supply = CONFIG_SIMPLEFOC_MOTOR_SUPPLY_MV / 1000.0f;
	/* The driver needs modulation headroom; motor.voltage_limit limits Uq. */
	driver.voltage_limit = driver.voltage_power_supply;

	ret = driver.init();
	if (ret < 0) {
		LOG_ERR("SimpleFOC PWM driver init failed: %d", ret);
		return ret;
	}

	motor.linkDriver(&driver);
#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_SENSOR_ENABLE)
	motor.linkSensor(&sensor);

	if (IS_ENABLED(CONFIG_SIMPLEFOC_APP_PROBE_SENSOR)) {
		probe_sensor();
	}
#endif

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_BRINGUP_TEST)
	ret = run_bringup_test();
	if (ret < 0) {
		LOG_ERR("Bring-up test failed: %d", ret);
		return ret;
	}
#endif

	if (!IS_ENABLED(CONFIG_SIMPLEFOC_APP_MOTOR_ENABLE)) {
		LOG_INF("Motor output disabled; set CONFIG_SIMPLEFOC_APP_MOTOR_ENABLE=y to run");

		while (true) {
			k_msleep(1000);
		}
	}

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_SENSOR_ENABLE)
	ret = sensor.begin();
	if (ret < 0) {
		LOG_ERR("AS5600 sensor init failed: %d", ret);
		return ret;
	}

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_DETENT_KNOB)
	uint16_t sensor_config;

	ret = sensor.configure_control_filter(IS_ENABLED(CONFIG_SIMPLEFOC_APP_KNOB_FAST_FILTER),
					      sensor_config);
	if (ret < 0) {
		motor.disable();
		LOG_ERR("AS5600 filter configuration failed: %d", ret);
		return ret;
	}
	LOG_INF("AS5600 CONF=0x%04x SF=%u", sensor_config, (sensor_config >> 8) & 3U);
	k_msleep(3);
	motor.voltage_limit = CONFIG_SIMPLEFOC_APP_DETENT_VOLTAGE_MV / 1000.0f;
	motor.voltage_sensor_align =
		MIN(CONFIG_SIMPLEFOC_APP_ALIGN_VOLTAGE_MV / 1000.0f, motor.voltage_limit);
	motor.velocity_limit = 20.0f;
	motor.controller = MotionControlType::torque;
	motor.torque_controller = TorqueControlType::voltage;
	motor.LPF_velocity.Tf = CONFIG_SIMPLEFOC_APP_KNOB_VELOCITY_FILTER_MS / 1000.0f;
#else
	motor.voltage_limit = 1.0f;
	motor.voltage_sensor_align =
		MIN(CONFIG_SIMPLEFOC_APP_ALIGN_VOLTAGE_MV / 1000.0f, motor.voltage_limit);
	motor.velocity_limit = 10.0f;
#endif

	ret = motor.init();
	if (ret <= 0) {
		LOG_ERR("SimpleFOC motor init failed: status %d", (int)motor.motor_status);
		return -EIO;
	}

	/*
	 * SimpleFOC starts its alignment sweep with a full-voltage step to
	 * 3*PI/2, so the rotor snaps to the new field position and oscillates
	 * before the sweep begins. Ramp the voltage at that same angle first
	 * so the rotor is already settled when the sweep starts.
	 */
	if (CONFIG_SIMPLEFOC_APP_ALIGN_RAMP_MS > 0) {
		const int ramp_steps = 100;
		const int ramp_step_ms = MAX(1, CONFIG_SIMPLEFOC_APP_ALIGN_RAMP_MS / ramp_steps);

		for (int i = 0; i <= ramp_steps; i++) {
			motor.setPhaseVoltage(motor.voltage_sensor_align * (float)i / ramp_steps,
					      0.0f, _3PI_2);
			k_msleep(ramp_step_ms);
		}

		k_msleep(200);
	}

	ret = motor.initFOC();
	if (ret <= 0 || sensor.read_errors() != 0U || !motor.pp_check_result) {
		motor.disable();
		LOG_ERR("SimpleFOC alignment failed: status=%d sensor errors=%u pole pairs OK=%d",
			(int)motor.motor_status, sensor.read_errors(), motor.pp_check_result);
		return -EIO;
	}

#if IS_ENABLED(CONFIG_SIMPLEFOC_APP_DETENT_KNOB)
	LOG_INF("SimpleFOC ready, dir %d zero %.2f rad", (int)motor.sensor_direction,
		(double)motor.zero_electric_angle);
	run_detent_knob();
#else
	LOG_INF("SimpleFOC ready");
	while (true) {
		motor.loopFOC();
		if (sensor.read_errors() != 0U) {
			motor.disable();
			LOG_ERR("Motor stopped: sensor errors=%u", sensor.read_errors());
			return -EIO;
		}
		motor.move(0.0f);
		k_msleep(1);
	}
#endif
#else
	LOG_ERR("Motor control requires AS5600 support");
	return -ENOTSUP;
#endif
}
