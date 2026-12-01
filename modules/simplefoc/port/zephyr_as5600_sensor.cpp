/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "zephyr_as5600_sensor.h"

#include <zephyr/drivers/sensor.h>

#include "common/foc_utils.h"

int ZephyrAs5600Sensor::begin()
{
	if (!device_is_ready(dev_)) {
		return -ENODEV;
	}

	if (getSensorAngle() < 0.0f) {
		return -EIO;
	}

	Sensor::init();
	return 0;
}

float ZephyrAs5600Sensor::getSensorAngle()
{
	struct sensor_value value;
	int ret;

	ret = sensor_sample_fetch_chan(dev_, SENSOR_CHAN_ROTATION);
	if (ret < 0) {
		return -1.0f;
	}

	ret = sensor_channel_get(dev_, SENSOR_CHAN_ROTATION, &value);
	if (ret < 0) {
		return -1.0f;
	}

	return sensor_value_to_float(&value) * _PI / 180.0f;
}
