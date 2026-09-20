/* vx_distance_avx2.c: the AVX2 kernel: two 32-byte halves summed with _mm256_sad_epu8, then folded to one 64-bit total.
   Fenced for its intrinsics; CMake builds it on x86 alone, compiled for AVX2, so the kernel inlines into its timing
   loop, which the file holds too. Nothing here runs unless the CPU has AVX2. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <immintrin.h>

uint64_t vx_distance_avx2(const vx_vector64* a, const vx_vector64* b)
{
	const __m256i* va = (const __m256i*)a->h;
	const __m256i* vb = (const __m256i*)b->h;

	const __m256i d0 = _mm256_sad_epu8(_mm256_load_si256(va + 0), _mm256_load_si256(vb + 0));
	const __m256i d1 = _mm256_sad_epu8(_mm256_load_si256(va + 1), _mm256_load_si256(vb + 1));
	const __m256i d = _mm256_add_epi64(d0, d1);

	const __m128i x = _mm_add_epi64(_mm256_castsi256_si128(d), _mm256_extracti128_si256(d, 1));
	const __m128i r = _mm_add_epi64(x, _mm_unpackhi_epi64(x, x));

	/* The 64-bit move is x64's; the total fits 32 bits (64 * 255), so x86 reads the low half. */
#if defined(_M_X64) || defined(__x86_64__)
	return (uint64_t)_mm_cvtsi128_si64(r);
#else
	return (uint64_t)(uint32_t)_mm_cvtsi128_si32(r);
#endif
}

static void avx2_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_avx2(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_avx2(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, avx2_loop, in);
}
