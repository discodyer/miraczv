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
	int ret;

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

	ret = pinctrl_apply_state(PINCTRL_DT_DEV_CONFIG_GET(MOTOR_NODE),
				  PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		LOG_ERR("Motor pinctrl apply failed: %d", ret);
		return ret;
	}

	driver.pwm_frequency = CONFIG_SIMPLEFOC_PWM_FREQUENCY;
	driver.voltage_power_supply = CONFIG_SIMPLEFOC_MOTOR_SUPPLY_MV / 1000.0f;
	driver.voltage_limit = 1.0f;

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

	motor.voltage_sensor_align = 1.0f;
	motor.velocity_limit = 10.0f;

	ret = motor.init();
	if (ret < 0) {
		LOG_ERR("SimpleFOC motor init failed: %d", ret);
		return ret;
	}

	ret = motor.initFOC();
	if (ret < 0) {
		LOG_ERR("SimpleFOC sensor alignment failed: %d", ret);
		return ret;
	}

	LOG_INF("SimpleFOC ready");

	while (true) {
		motor.loopFOC();
		motor.move(0.0f);
		k_msleep(1);
	}
#else
	LOG_ERR("Motor control requires AS5600 support");
	return -ENOTSUP;
#endif
}
