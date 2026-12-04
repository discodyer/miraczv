/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "zephyr_as5600_sensor.h"

#include <zephyr/sys/util.h>

#include "common/foc_utils.h"

#define AS5600_STATUS_REG 0x0B
#define AS5600_STATUS_MD_BIT 5
#define AS5600_RAW_ANGLE_MAX 4096.0f

int ZephyrAs5600Sensor::begin()
{
	float angle;
	int ret;

	ret = readAngle(angle);
	if (ret < 0) {
		return ret;
	}

	Sensor::init();
	return 0;
}

int ZephyrAs5600Sensor::readAngle(float &angle)
{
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
		return -1.0f;
	}

	return angle;
}
