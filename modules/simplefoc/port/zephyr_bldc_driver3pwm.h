/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SIMPLEFOC_ZEPHYR_BLDC_DRIVER_3PWM_H_
#define SIMPLEFOC_ZEPHYR_BLDC_DRIVER_3PWM_H_

#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>

#include "common/base_classes/BLDCDriver.h"

class ZephyrBLDCDriver3PWM: public BLDCDriver
{
      public:
	ZephyrBLDCDriver3PWM(const struct pwm_dt_spec *phase_a, const struct pwm_dt_spec *phase_b,
			     const struct pwm_dt_spec *phase_c,
			     const struct gpio_dt_spec *enable = nullptr);

	int init() override;
	void enable() override;
	void disable() override;
	void setPwm(float ua, float ub, float uc) override;
	void setPhaseState(PhaseState sa, PhaseState sb, PhaseState sc) override;

      private:
	int setDuty(float duty, const struct pwm_dt_spec *pwm);

	const struct pwm_dt_spec *phase_[3];
	const struct gpio_dt_spec *enable_;
	uint32_t period_ns_;
};

#endif /* SIMPLEFOC_ZEPHYR_BLDC_DRIVER_3PWM_H_ */
