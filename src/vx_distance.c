/* vx_distance.c: what every distance kernel shares - its vectors, made from 64 bytes of text, and the check its inputs
   pass - and the auto-vectorised kernel: the scalar baseline's loop, left for the compiler to vectorise, with its
   timing loop. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_base.h"
#include "vx_measure.h"

#include <string.h>

vx_vector64 vx_make_hash(dd_string text)
{
	vx_vector64 v;
	VX_CHECK(text.len == VX_VECTOR_BYTES);
	memcpy(v.h, text.p, VX_VECTOR_BYTES);
	return v;
}

void vx_distance_check_inputs(const vx_distance_inputs* in)
{
	VX_CHECK(in->a != NULL && in->b != NULL);
	VX_CHECK(((uintptr_t)in->a & (VX_VECTOR_BYTES - 1)) == 0);
	VX_CHECK(((uintptr_t)in->b & (VX_VECTOR_BYTES - 1)) == 0);
}

/* The same loop as the scalar baseline, with auto-vectorisation left to the compiler. */
uint64_t vx_distance_autovec(const vx_vector64* a, const vx_vector64* b)
{
	uint64_t distance = 0;
	for (size_t i = 0; i < VX_VECTOR_BYTES; ++i)
	{
		const int32_t d = (int32_t)a->h[i] - (int32_t)b->h[i];
		/* In int32_t, not around the cast: a cast on the whole ?: is pushed into its arms, which hides the abs from the
		   vectorizer, and it then keeps 32-bit lanes. */
		const int32_t magnitude = d < 0 ? -d : d;
		distance += (uint64_t)magnitude;
	}
	return distance;
}

static void autovec_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_autovec(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_autovec(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, autovec_loop, in);
}
