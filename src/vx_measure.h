/* vx_measure.h: the calibrated timing every row uses, and the sink that keeps a result alive. */
#ifndef VX_MEASURE_H
#define VX_MEASURE_H

#include "dd.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A timing loop: runs its kernel ops times over the inputs in ctx, the barrier in each iteration. */
typedef void vx_loop_fn(const void* ctx, uint64_t ops);

/* A monotonic clock in nanoseconds: the platform's (vx_now_ns) for vx_measure, a scripted one for a test. */
typedef uint64_t vx_clock_fn(void);

enum
{
	VX_BATCHES_PER_MEASUREMENT = 5
};

/* Nanoseconds per op of loop: the fastest of several batches, each calibrated to take a fifth of budget_ns, on the
   platform's clock. */
double vx_measure(uint64_t budget_ns, vx_loop_fn* loop, const void* ctx);

/* vx_measure's calibration over the clock now. It is inline, so each caller's clock is a direct call: vx_measure passes
   the platform's, and the tests pass a scripted one, so the calibration is checked without the real clock. */
static inline double vx_measure_on_clock(uint64_t budget_ns, vx_loop_fn* loop, const void* ctx, vx_clock_fn* now)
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
		const uint64_t start = now();
		loop(ctx, ops);
		best = now() - start;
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
		const uint64_t start = now();
		loop(ctx, ops);
		const uint64_t elapsed = now() - start;
		if (elapsed < best)
		{
			best = elapsed;
		}
	}
	return (double)best / (double)ops;
}

/* Makes value observable. Tiny kernels call this once per batch; the sort loops consume each sort's first key. */
void vx_keep_u64(uint64_t value);

/* Parses a positive whole number of milliseconds up to max. On failure out_ms is unchanged. */
bool vx_budget_ms_from_text(dd_string text, uint64_t max, uint64_t* out_ms);

#endif
