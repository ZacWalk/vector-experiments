/* vx_measure.h: the calibrated timing every row uses, and the sink that keeps a result alive. */
#ifndef VX_MEASURE_H
#define VX_MEASURE_H

#include "dd.h"

#include <stdbool.h>
#include <stdint.h>

/* A timing loop: runs its kernel ops times over the inputs in ctx, the barrier in each iteration. */
typedef void vx_loop_fn(const void* ctx, uint64_t ops);

/* Nanoseconds per op of loop: the fastest of several batches, each calibrated to take a fifth of budget_ns. */
double vx_measure(uint64_t budget_ns, vx_loop_fn* loop, const void* ctx);

/* Makes value observable. Tiny kernels call this once per batch; the sort loops consume each sort's first key. */
void vx_keep_u64(uint64_t value);

/* Parses a positive whole number of milliseconds up to max. On failure out_ms is unchanged. */
bool vx_budget_ms_from_text(dd_string text, uint64_t max, uint64_t* out_ms);

#endif
