/*
 * Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SIMPLEFOC_ZEPHYR_ARDUINO_H_
#define SIMPLEFOC_ZEPHYR_ARDUINO_H_

#include <stddef.h>
#include <stdint.h>

#include <math.h>
#include <stdlib.h>

using byte = uint8_t;

class Print
{
      public:
	virtual ~Print() = default;

	virtual size_t write(uint8_t value)
	{
		(void)value;
		return 0;
	}

	virtual size_t write(const uint8_t *buffer, size_t size)
	{
		(void)buffer;
		return size;
	}

	virtual void flush()
	{
	}

	size_t print(const char *value)
	{
		(void)value;
		return 0;
	}

	size_t print(char value)
	{
		return write((uint8_t)value);
	}

	size_t print(int value)
	{
		(void)value;
		return 0;
	}

	size_t print(float value, int decimals = 2)
	{
		(void)value;
		(void)decimals;
		return 0;
	}

	size_t println()
	{
		return write((uint8_t)'\n');
	}

	size_t println(const char *value)
	{
		(void)value;
		return println();
	}

	size_t println(char value)
	{
		return write((uint8_t)value) + println();
	}
};

class Stream: public Print
{
};

unsigned long micros();
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);

template <typename T> static inline T min(T lhs, T rhs)
{
	return lhs < rhs ? lhs : rhs;
}

template <typename T> static inline T max(T lhs, T rhs)
{
	return lhs > rhs ? lhs : rhs;
}

static inline float abs(float value)
{
	return fabsf(value);
}

static inline double abs(double value)
{
	return fabs(value);
}

#define HIGH         1
#define LOW          0
#define INPUT        0
#define OUTPUT       1
#define INPUT_PULLUP 2

#ifndef F
#define F(value) (value)
#endif

#endif /* SIMPLEFOC_ZEPHYR_ARDUINO_H_ */
