/* vx_measure.c: the measurement on the platform's clock, the calibration being vx_measure_on_clock in vx_measure.h, the
   sink that keeps a result alive, and the budget read from the command line. */
#include "vx_measure.h"

#include "vx_platform.h"

#include <stdbool.h>
#include <stddef.h>

/* The sink vx_keep_u64 writes: a volatile store is observable, so the value must be computed. */
static volatile uint64_t keep_sink;

void vx_keep_u64(uint64_t value)
{
	keep_sink = value;
}

double vx_measure(uint64_t budget_ns, vx_loop_fn* loop, const void* ctx)
{
	return vx_measure_on_clock(budget_ns, loop, ctx, vx_now_ns);
}

bool vx_budget_ms_from_text(dd_string text, uint64_t max, uint64_t* out_ms)
{
	size_t i = 0;
	/* Preserve support for leading white space and an optional plus sign. */
	while (i < text.len && (text.p[i] == ' ' || (text.p[i] >= '\t' && text.p[i] <= '\r')))
	{
		++i;
	}
	if (i < text.len && text.p[i] == '+')
	{
		++i;
	}

	uint64_t value = 0;
	for (; i < text.len; ++i)
	{
		const uint8_t c = text.p[i];
		if (c < '0' || c > '9')
		{
			return false;
		}
		const uint64_t digit = (uint64_t)(c - '0');
		if (value > max / 10 || (value == max / 10 && digit > max % 10))
		{
			return false;
		}
		value = value * 10 + digit;
	}
	if (value == 0)
	{
		return false;
	}
	*out_ms = value;
	return true;
}
