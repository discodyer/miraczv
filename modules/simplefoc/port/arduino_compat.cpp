/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#include <zephyr/kernel.h>

unsigned long micros()
{
	return (unsigned long)k_cyc_to_us_floor64(k_cycle_get_64());
}

void delay(unsigned long ms)
{
	k_msleep((int32_t)ms);
}

void delayMicroseconds(unsigned int us)
{
	k_busy_wait(us);
}

unsigned long _micros()
{
	return micros();
}

void _delay(unsigned long ms)
{
	delay(ms);
}
