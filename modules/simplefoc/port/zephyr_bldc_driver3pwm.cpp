/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "zephyr_bldc_driver3pwm.h"

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "common/defaults.h"
#include "common/foc_utils.h"

LOG_MODULE_REGISTER(simplefoc_pwm, CONFIG_PWM_LOG_LEVEL);

ZephyrBLDCDriver3PWM::ZephyrBLDCDriver3PWM(const struct pwm_dt_spec *phase_a,
					   const struct pwm_dt_spec *phase_b,
					   const struct pwm_dt_spec *phase_c,
					   const struct gpio_dt_spec *enable)
	: phase_{phase_a, phase_b, phase_c}, enable_(enable), period_ns_(0)
{
	voltage_power_supply = DEF_POWER_SUPPLY;
	voltage_limit = NOT_SET;
	pwm_frequency = NOT_SET;
}

int ZephyrBLDCDriver3PWM::init()
{
	if (pwm_frequency == NOT_SET || pwm_frequency <= 0) {
		pwm_frequency = 25000;
	}

	period_ns_ = NSEC_PER_SEC / (uint32_t)pwm_frequency;
	if (period_ns_ == 0U) {
		return -EINVAL;
	}

	if (voltage_limit == NOT_SET || voltage_limit > voltage_power_supply) {
		voltage_limit = voltage_power_supply;
	}

	for (size_t i = 0; i < ARRAY_SIZE(phase_); i++) {
		if (!device_is_ready(phase_[i]->dev)) {
			LOG_ERR("PWM device %s is not ready", phase_[i]->dev->name);
			return -ENODEV;
		}
	}

	if (enable_ != nullptr && enable_->port != nullptr) {
		if (!gpio_is_ready_dt(enable_)) {
			LOG_ERR("Enable GPIO device is not ready");
			return -ENODEV;
		}

		if (gpio_pin_configure_dt(enable_, GPIO_OUTPUT_INACTIVE) < 0) {
			LOG_ERR("Failed to configure enable GPIO");
			return -EIO;
		}
	}

	for (size_t i = 0; i < ARRAY_SIZE(phase_); i++) {
		if (pwm_set_dt(phase_[i], period_ns_, 0) < 0) {
			LOG_ERR("Failed to configure PWM channel %u", phase_[i]->channel);
			return -EIO;
		}
	}

	initialized = true;
	return 0;
}

void ZephyrBLDCDriver3PWM::enable()
{
	if (enable_ != nullptr && enable_->port != nullptr) {
		gpio_pin_set_dt(enable_, 1);
	}

	setPwm(0.0f, 0.0f, 0.0f);
}

void ZephyrBLDCDriver3PWM::disable()
{
	setPwm(0.0f, 0.0f, 0.0f);

	if (enable_ != nullptr && enable_->port != nullptr) {
		gpio_pin_set_dt(enable_, 0);
	}

}

int ZephyrBLDCDriver3PWM::setDuty(float duty, const struct pwm_dt_spec *pwm)
{
	uint32_t pulse;

	if (duty < 0.0f) {
		duty = 0.0f;
	} else if (duty > 1.0f) {
		duty = 1.0f;
	}

	pulse = (uint32_t)((uint64_t)period_ns_ * (uint32_t)(duty * 1000000.0f) / 1000000U);
	return pwm_set_dt(pwm, period_ns_, pulse);
}

void ZephyrBLDCDriver3PWM::setPwm(float ua, float ub, float uc)
{
	ua = CLAMP(ua, 0.0f, voltage_limit);
	ub = CLAMP(ub, 0.0f, voltage_limit);
	uc = CLAMP(uc, 0.0f, voltage_limit);

	dc_a = CLAMP(ua / voltage_power_supply, 0.0f, 1.0f);
	dc_b = CLAMP(ub / voltage_power_supply, 0.0f, 1.0f);
	dc_c = CLAMP(uc / voltage_power_supply, 0.0f, 1.0f);

	(void)setDuty(dc_a, phase_[0]);
	(void)setDuty(dc_b, phase_[1]);
	(void)setDuty(dc_c, phase_[2]);
}

void ZephyrBLDCDriver3PWM::setPhaseState(PhaseState sa, PhaseState sb, PhaseState sc)
{
	if (enable_ == nullptr || enable_->port == nullptr) {
		return;
	}

	if (sa == PHASE_ON && sb == PHASE_ON && sc == PHASE_ON) {
		gpio_pin_set_dt(enable_, 1);
	} else {
		gpio_pin_set_dt(enable_, 0);
	}
}
