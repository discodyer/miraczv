/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef MIRACZV_DETENT_PROFILE_H_
#define MIRACZV_DETENT_PROFILE_H_

#include <math.h>

class DetentProfile
{
      public:
	DetentProfile(float origin, float step, float deadband, float stiffness, float damping,
		      float voltage_limit, float position_hysteresis = 0.0f)
		: origin_(origin), step_(step), deadband_(deadband), stiffness_(stiffness),
		  damping_(damping), voltage_limit_(voltage_limit),
		  position_hysteresis_(position_hysteresis), spring_angle_(origin)
	{
	}

	float update(float angle, float velocity, float instant_velocity, float elapsed_s)
	{
		target = origin_ + roundf((angle - origin_) / step_) * step_;
		if (position_hysteresis_ > 0.0f) {
			const float delta = angle - spring_angle_;

			if (delta > position_hysteresis_) {
				spring_angle_ = angle - position_hysteresis_;
			} else if (delta < -position_hysteresis_) {
				spring_angle_ = angle + position_hysteresis_;
			}
		} else {
			spring_angle_ = angle;
		}
		const float raw_offset = angle - target;
		const float offset = spring_angle_ - target;
		const float distance = fabsf(offset);
		const float speed = fabsf(velocity);

		/*
		 * Quantized raw velocity must not modulate spring amplitude every
		 * encoder sample. Use filtered speed for the normal 3..8 rad/s fade.
		 * Raw overspeed still releases immediately, independently of lag.
		 */
		float release = clamp((speed - 3.0f) / 5.0f, 0.0f, 1.0f);

		release = release * release * (3.0f - 2.0f * release);
		const float desired_strength = 1.0f - release;

		if (fabsf(instant_velocity) >= 8.0f || speed >= 8.0f) {
			strength = 0.0f;
		} else if (desired_strength < strength) {
			strength = fmaxf(desired_strength, strength - elapsed_s / 0.01f);
		} else {
			strength = fminf(desired_strength, strength + elapsed_s / 0.15f);
		}

		/*
		 * Squared sine spreads the restoring envelope over the half-step.
		 * Zero slope at the deadband and midpoint softens force reversals.
		 */
		const float travel =
			clamp((distance - deadband_) / (0.50f * step_ - deadband_), 0.0f, 1.0f);
		const float envelope = sinf(3.14159265359f * travel);
		const float amplitude = stiffness_ * (0.40f * step_ - deadband_) * 1.60f;
		float spring = -copysignf(amplitude * envelope * envelope, offset);

		/* Never let the retained position push past the actual detent center. */
		if (fabsf(raw_offset) <= deadband_ || spring * raw_offset > 0.0f) {
			spring = 0.0f;
		}

		/* Reject near-rest quantization and bound drag independently of the spring. */
		float drag = damping_ * copysignf(fmaxf(fabsf(velocity) - 0.15f, 0.0f), velocity);

		drag = clamp(drag, -0.24f, 0.24f);
		/* A delayed velocity sample must not drive a newly reversed shaft. */
		if (drag * instant_velocity <= 0.0f) {
			drag = 0.0f;
		}

		return clamp(strength * (spring - drag), -voltage_limit_, voltage_limit_);
	}

	float target = 0.0f;
	float strength = 0.0f;

	float spring_angle() const
	{
		return spring_angle_;
	}

      private:
	static float clamp(float value, float lower, float upper)
	{
		return fminf(fmaxf(value, lower), upper);
	}

	const float origin_;
	const float step_;
	const float deadband_;
	const float stiffness_;
	const float damping_;
	const float voltage_limit_;
	const float position_hysteresis_;
	float spring_angle_;
};

#endif /* MIRACZV_DETENT_PROFILE_H_ */
