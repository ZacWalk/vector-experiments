/* vx_distance_scalar.c: the scalar baseline, with auto-vectorisation disabled; the plain-C definition every distance
   kernel is held to. Fenced: the directives that keep the loop scalar are compiler specific. GCC's function-level
   optimisation attribute prevents inlining into the timing loop. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <stddef.h>

/* GCC has no per-loop switch, so the whole function opts out. */
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("no-tree-vectorize")))
#endif
uint64_t vx_distance_scalar(const vx_vector64* a, const vx_vector64* b)
{
	uint64_t distance = 0;
#if defined(__clang__)
#pragma clang loop vectorize(disable) interleave(disable)
#elif defined(_MSC_VER)
#pragma loop(no_vector)
#endif
	for (size_t i = 0; i < VX_VECTOR_BYTES; ++i)
	{
		const int32_t d = (int32_t)a->h[i] - (int32_t)b->h[i];
		/* In int32_t, not around the cast: see vx_distance_autovec. */
		const int32_t magnitude = d < 0 ? -d : d;
		distance += (uint64_t)magnitude;
	}
	return distance;
}

static void scalar_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_scalar(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_scalar(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, scalar_loop, in);
}
