/* vx_distance_sse2.c: the SSE2 kernel, with _mm_sad_epu8 doing the whole sum of absolute differences. Fenced for its
   intrinsics; CMake builds it on x86 alone, compiled for SSE2. The file holds the timing loop too, so the kernel inlines
   into it. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <emmintrin.h>

uint64_t vx_distance_sse2(const vx_vector64* a, const vx_vector64* b)
{
	const __m128i* va = (const __m128i*)a->h;
	const __m128i* vb = (const __m128i*)b->h;

	/* _mm_sad_epu8 sums the absolute differences of 16 byte lanes into two 64-bit totals. */
	const __m128i d0 = _mm_add_epi64(_mm_sad_epu8(_mm_load_si128(va + 0), _mm_load_si128(vb + 0)),
	                                 _mm_sad_epu8(_mm_load_si128(va + 1), _mm_load_si128(vb + 1)));
	const __m128i d1 = _mm_add_epi64(_mm_sad_epu8(_mm_load_si128(va + 2), _mm_load_si128(vb + 2)),
	                                 _mm_sad_epu8(_mm_load_si128(va + 3), _mm_load_si128(vb + 3)));

	const __m128i d = _mm_add_epi64(d0, d1);
	const __m128i r = _mm_add_epi64(d, _mm_unpackhi_epi64(d, d));

	/* The 64-bit move is x64's; the total fits 32 bits (64 * 255), so x86 reads the low half. */
#if defined(_M_X64) || defined(__x86_64__)
	return (uint64_t)_mm_cvtsi128_si64(r);
#else
	return (uint64_t)(uint32_t)_mm_cvtsi128_si32(r);
#endif
}

static void sse2_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_sse2(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_sse2(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, sse2_loop, in);
}
