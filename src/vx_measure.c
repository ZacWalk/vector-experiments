/* vx_measure.c: the calibrated timing every row uses - a batch of ops grown until it takes a fifth of the budget, then
   the fastest of five such batches - the sink that keeps a result alive, and the budget read from the command line. */
#include "vx_measure.h"

#include "vx_platform.h"

#include <stdbool.h>
#include <stddef.h>

enum
{
	VX_BATCHES_PER_MEASUREMENT = 5
};

/* The sink vx_keep_u64 writes: a volatile store is observable, so the value must be computed. */
static volatile uint64_t keep_sink;

void vx_keep_u64(uint64_t value)
{
	keep_sink = value;
}

double vx_measure(uint64_t budget_ns, vx_loop_fn* loop, const void* ctx)
{
	const uint64_t max_ops = UINT64_C(1) << 40;
	uint64_t batch_ns = budget_ns / VX_BATCHES_PER_MEASUREMENT;
	if (batch_ns < 1)
	{
		batch_ns = 1;
	}

	/* Calibrate: grow the batch until one takes a batch's worth of time. Aim straight at the length, but never grow
	   more than 64x off a single sample, which the clock may have quantised to nothing. */
	uint64_t ops = 1;
	uint64_t best = 0;
	for (;;)
	{
		const uint64_t start = vx_now_ns();
		loop(ctx, ops);
		best = vx_now_ns() - start;
		if (best >= batch_ns || ops >= max_ops)
		{
			break;
		}

		uint64_t next = ops * 2;
		if (best > 0)
		{
			const double want = (double)ops * 1.1 * (double)batch_ns / (double)best;
			if (want > (double)next)
			{
				next = (uint64_t)want;
			}
		}
		ops = next < ops * 64 ? next : ops * 64;
	}

	/* Keep the fastest batch to reduce the effect of interruptions. */
	for (size_t i = 1; i < VX_BATCHES_PER_MEASUREMENT; ++i)
	{
		const uint64_t start = vx_now_ns();
		loop(ctx, ops);
		const uint64_t elapsed = vx_now_ns() - start;
		if (elapsed < best)
		{
			best = elapsed;
		}
	}
	return (double)best / (double)ops;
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
