/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SIMPLEFOC_ZEPHYR_AS5600_SENSOR_H_
#define SIMPLEFOC_ZEPHYR_AS5600_SENSOR_H_

#include <zephyr/drivers/i2c.h>

#include "common/base_classes/Sensor.h"

class ZephyrAs5600Sensor: public Sensor
{
      public:
	explicit ZephyrAs5600Sensor(const struct i2c_dt_spec &i2c) : i2c_(i2c)
	{
	}

	int begin();
	int readAngle(float &angle);

      protected:
	float getSensorAngle() override;

      private:
	const struct i2c_dt_spec i2c_;
};

#endif /* SIMPLEFOC_ZEPHYR_AS5600_SENSOR_H_ */
