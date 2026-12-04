/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "../src/detent_profile.h"

static constexpr float step = 6.28318530718f / 36.0f;
static constexpr float deadband = 6.28318530718f / 4096.0f * 3.0f;

static DetentProfile settled_profile()
{
	DetentProfile profile(0.0f, step, deadband, 8.106f, 0.08f, 2.0f);

	profile.update(0.0f, 0.0f, 0.0f, 0.2f);
	return profile;
}

int main()
{
	auto profile = settled_profile();
	assert(fabsf(step * 180.0f / 3.14159265359f - 10.0f) < 1e-6f);

	assert(profile.update(deadband * 0.5f, 0.0f, 0.0f, 0.001f) == 0.0f);
	for (int i = 1; i < 500; i++) {
		const float offset = step * 0.5f * i / 500.0f;
		const float positive = profile.update(offset, 0.0f, 0.0f, 0.001f);
		const float negative = profile.update(-offset, 0.0f, 0.0f, 0.001f);

		assert(positive <= 0.0f);
		assert(fabsf(positive + negative) < 1e-6f);
		/* A full-step offset adds float angle rounding; allow 2 uV at this gain. */
		assert(fabsf(positive - profile.update(offset + step, 0.0f, 0.0f, 0.001f)) < 2e-6f);
	}

	/* Crossing a midpoint must not produce the old restoring-voltage step. */
	for (int i = -36; i <= 36; i++) {
		const float midpoint = (i + 0.5f) * step;
		const float left = profile.update(midpoint - 1e-5f, 0.0f, 0.0f, 0.001f);
		const float right = profile.update(midpoint + 1e-5f, 0.0f, 0.0f, 0.001f);

		assert(fabsf(left - right) < 1e-5f);
	}

	/* Approach the deadband quadratically instead of a sudden stiffness step. */
	const float near_center = deadband + 0.0001f;
	const float center_voltage = profile.update(near_center, 0.0f, 0.0f, 0.001f);
	const float twice_displacement = profile.update(deadband + 0.0002f, 0.0f, 0.0f, 0.001f);

	assert(fabsf(twice_displacement / center_voltage - 4.0f) < 0.001f);
	const float barrier = profile.update((step * 0.5f + deadband) * 0.5f, 0.0f, 0.0f, 0.001f);

	assert(barrier < -0.8f && barrier > -0.9f);
	assert(fabsf(profile.update(step * 0.5f, 0.0f, 0.0f, 0.001f)) < 1e-6f);

	/* Bound voltage ripple from one 12-bit encoder count across the whole step. */
	const float count = 6.28318530718f / 4096.0f;

	for (int i = -1000; i <= 1000; i++) {
		const float angle = step * i / 1000.0f;
		const float before = profile.update(angle, 0.0f, 0.0f, 0.001f);
		const float after = profile.update(angle + count, 0.0f, 0.0f, 0.001f);

		assert(fabsf(after - before) < 0.05f);
	}

	assert(profile.update(0.0f, 2.0f, 2.0f, 0.001f) < 0.0f);
	assert(profile.update(0.0f, -2.0f, -2.0f, 0.001f) > 0.0f);
	assert(profile.update(0.0f, 2.0f, -2.0f, 0.001f) == 0.0f);
	assert(profile.update(0.0f, 2.0f, 0.0f, 0.001f) == 0.0f);
	assert(profile.update(0.0f, 0.1f, 0.1f, 0.001f) == 0.0f);

	/* Check the damping dead zone, cap and speed-fade scaling. */
	assert(fabsf(profile.update(0.0f, 2.0f, 2.0f, 0.2f) + 0.148f) < 1e-6f);
	assert(fabsf(profile.update(0.0f, -2.0f, -2.0f, 0.2f) - 0.148f) < 1e-6f);
	assert(fabsf(profile.update(0.0f, 5.0f, 5.0f, 0.2f) + 0.15552f) < 1e-6f);
	assert(fabsf(profile.update(0.0f, -5.0f, -5.0f, 0.2f) - 0.15552f) < 1e-6f);

	/* Disabling damping must preserve the spring field. */
	DetentProfile spring_only(0.0f, step, deadband, 8.106f, 0.0f, 2.0f);
	const float test_angle = step * 0.25f;
	const float spring = spring_only.update(test_angle, 1.5f, 1.5f, 0.2f);
	const float with_damping = profile.update(test_angle, 1.5f, 1.5f, 0.2f);

	assert(fabsf(with_damping - spring + 0.108f) < 1e-6f);
	assert(fabsf(spring_only.update(test_angle, -1.5f, -1.5f, 0.2f) - spring) < 1e-6f);

	/* Reject adjacent-count dithering while a finger holds a spring load. */
	DetentProfile held(0.0f, step, deadband, 8.106f, 0.0f, 2.0f, count);

	held.update(0.0f, 0.0f, 0.0f, 0.2f);
	const float low_angle = count * 13.0f;
	const float high_angle = count * 14.0f;

	held.update(low_angle, 0.0f, 0.0f, 0.001f);
	held.update(high_angle, 0.0f, 0.0f, 0.001f);
	const float held_voltage = held.update(low_angle, 0.0f, 0.0f, 0.001f);

	for (int i = 0; i < 256; i++) {
		const float angle = i % 2 == 0 ? high_angle : low_angle;
		const float voltage = held.update(angle, 0.0f, 0.0f, 0.001f);

		assert(fabsf(voltage - held_voltage) < 1e-5f);
		assert(fabsf(held.spring_angle() - angle) <= count + 1e-7f);
	}
	/* Motion beyond the spatial band must still update promptly. */
	held.update(high_angle + count * 3.0f, 0.0f, 0.0f, 0.001f);
	assert(held.spring_angle() > high_angle);
	DetentProfile held_peak(0.0f, step, deadband, 8.106f, 0.0f, 2.0f, count);

	held_peak.update(0.0f, 0.0f, 0.0f, 0.2f);
	const float held_barrier =
		held_peak.update((step * 0.5f + deadband) * 0.5f + count, 0.0f, 0.0f, 0.001f);

	assert(fabsf(held_barrier - barrier) < 1e-6f);
	/* Reversals and detent changes must never push away from the raw center. */
	for (int direction = -1; direction <= 1; direction += 2) {
		for (int i = -1000; i <= 1000; i++) {
			const float angle = direction * step * 2.0f * i / 1000.0f;
			const float voltage = held.update(angle, 0.0f, 0.0f, 0.001f);

			assert(isfinite(voltage));
			assert(voltage * (angle - held.target) <= 0.0f);
			assert(fabsf(held.spring_angle() - angle) <= count + 1e-6f);
		}
	}
	assert(held.update(test_angle, 0.0f, 8.0f, 0.001f) == 0.0f);

	/* Raw quantization around the fade threshold must not pump spring strength. */
	const float stable_spring = spring_only.update(test_angle, 2.9f, 2.8f, 0.2f);

	for (int i = 0; i < 40; i++) {
		const float raw_speed = i % 2 == 0 ? 2.8f : 3.5f;
		const float voltage = spring_only.update(test_angle, 2.9f, raw_speed, 0.001f);

		assert(fabsf(voltage - stable_spring) < 1e-6f);
		assert(spring_only.strength == 1.0f);
	}
	/* Ordinary release is bounded; genuine raw overspeed still cuts immediately. */
	const float prior_strength = spring_only.strength;

	spring_only.update(test_angle, 7.9f, 7.9f, 0.001f);
	assert(spring_only.strength >= prior_strength - 0.100001f);
	assert(spring_only.update(test_angle, 2.9f, 8.0f, 0.001f) == 0.0f);

	/* Raw speed releases output immediately even if filtering still lags. */
	assert(profile.update(step * 0.25f, 0.0f, 9.0f, 0.001f) == 0.0f);
	assert(profile.strength == 0.0f);
	profile.update(0.0f, 0.0f, 0.0f, 0.001f);
	assert(profile.strength > 0.0f && profile.strength < 0.007f);
	for (int i = 0; i < 160; i++) {
		profile.update(0.0f, 0.0f, 0.0f, 0.001f);
	}
	assert(profile.strength == 1.0f);

	DetentProfile limited(0.0f, step, deadband, 10000.0f, 100.0f, 0.1f);

	for (int i = -1000; i <= 1000; i++) {
		const float voltage = limited.update(i * 0.001f, 2.0f, 2.0f, 0.2f);

		assert(isfinite(voltage) && fabsf(voltage) <= 0.1f);
	}

	puts("PASS: restoring force, symmetry, periodicity, soft center, encoder step,"
	     " detent barrier,"
	     " midpoint continuity, damping direction, matched peak,"
	     " held-count rejection, hysteresis tracking and restoring direction,"
	     " quantized-speed immunity, bounded release, speed release,"
	     " gradual recovery, voltage limit");
}
