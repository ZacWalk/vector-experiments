/* vx_distance_avx512.c: one 512-bit SAD and a reduction. Fenced for its intrinsics, with the timing loop in the same
   file. The runtime check covers both the SAD and the narrower instructions compilers generate for the reduction. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <immintrin.h>

uint64_t vx_distance_avx512(const vx_vector64* a, const vx_vector64* b)
{
	const __m512i d = _mm512_sad_epu8(_mm512_load_si512(a->h), _mm512_load_si512(b->h));
	return (uint64_t)_mm512_reduce_add_epi64(d);
}

static void avx512_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_avx512(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_avx512(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, avx512_loop, in);
}
