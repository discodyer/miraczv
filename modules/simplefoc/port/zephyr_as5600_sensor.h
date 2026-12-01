/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SIMPLEFOC_ZEPHYR_AS5600_SENSOR_H_
#define SIMPLEFOC_ZEPHYR_AS5600_SENSOR_H_

#include <zephyr/device.h>

#include "common/base_classes/Sensor.h"

class ZephyrAs5600Sensor: public Sensor
{
      public:
	explicit ZephyrAs5600Sensor(const struct device *dev) : dev_(dev)
	{
	}

	int begin();

      protected:
	float getSensorAngle() override;

      private:
	const struct device *dev_;
};

#endif /* SIMPLEFOC_ZEPHYR_AS5600_SENSOR_H_ */
