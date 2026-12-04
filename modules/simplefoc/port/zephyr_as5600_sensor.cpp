/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "zephyr_as5600_sensor.h"

#include <zephyr/sys/util.h>

#include "common/foc_utils.h"

#define AS5600_STATUS_REG       0x0B
#define AS5600_CONF_REG         0x07
#define AS5600_SLOW_FILTER_MASK 0x03
#define AS5600_STATUS_MD_BIT    5
#define AS5600_RAW_ANGLE_MAX    4096.0f

int ZephyrAs5600Sensor::begin()
{
	float angle;
	int ret;

	ret = readAngle(angle);
	if (ret < 0) {
		return ret;
	}

	Sensor::init();
	return read_errors_ == 0U ? 0 : -EIO;
}

int ZephyrAs5600Sensor::configure_control_filter(bool fast, uint16_t &readback)
{
	uint8_t config[2];
	int ret = i2c_burst_read_dt(&i2c_, AS5600_CONF_REG, config, sizeof(config));

	if (ret < 0) {
		return ret;
	}
	/* SF=11 selects 2x filtering. Preserve power, hysteresis, FTH and output setup. */
	const uint8_t filter = fast ? AS5600_SLOW_FILTER_MASK : 0U;
	const uint8_t expected = (config[0] & ~AS5600_SLOW_FILTER_MASK) | filter;

	if (expected != config[0]) {
		/* Volatile CONF only. Never access the OTP/BURN register. */
		ret = i2c_reg_write_byte_dt(&i2c_, AS5600_CONF_REG, expected);
		if (ret < 0) {
			return ret;
		}
		ret = i2c_burst_read_dt(&i2c_, AS5600_CONF_REG, config, sizeof(config));
		if (ret < 0) {
			return ret;
		}
		if (config[0] != expected) {
			return -EIO;
		}
	}
	readback = ((uint16_t)config[0] << 8) | config[1];
	return 0;
}

int ZephyrAs5600Sensor::readAngle(float &angle)
{
	/* STATUS followed by RAW_ANGLE, matching the upstream SimpleFOC register. */
	uint8_t buffer[3];
	uint16_t raw;
	int ret;

	ret = i2c_burst_read_dt(&i2c_, AS5600_STATUS_REG, buffer, sizeof(buffer));
	if (ret < 0) {
		return ret;
	}

	if ((buffer[0] & BIT(AS5600_STATUS_MD_BIT)) == 0U) {
		return -ENODATA;
	}

	raw = (((uint16_t)buffer[1] << 8) | buffer[2]) & 0x0FFF;
	angle = (float)raw * (2.0f * _PI / AS5600_RAW_ANGLE_MAX);
	return 0;
}

float ZephyrAs5600Sensor::getSensorAngle()
{
	float angle;

	if (readAngle(angle) < 0) {
		read_errors_++;
		return -1.0f;
	}

	return angle;
}

float ZephyrAs5600Sensor::getVelocity()
{
	const uint32_t elapsed_us = (uint32_t)angle_prev_ts - (uint32_t)vel_angle_prev_ts;

	/* Accumulate several samples to reduce 12-bit angle quantization noise. */
	if (elapsed_us < 2000U) {
		return velocity;
	}

	const float delta =
		(angle_prev - vel_angle_prev) + (float)(full_rotations - vel_full_rotations) * _2PI;

	/*
	 * Update even for an unchanged angle. The upstream implementation keeps
	 * the last nonzero velocity at rest, which creates a false damping torque.
	 */
	velocity = delta / (elapsed_us * 1e-6f);
	vel_angle_prev = angle_prev;
	vel_full_rotations = full_rotations;
	vel_angle_prev_ts = angle_prev_ts;
	return velocity;
}
