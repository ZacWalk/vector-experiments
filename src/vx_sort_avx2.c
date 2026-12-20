/* vx_sort_avx2.c: the AVX2 sorts and their timing loops. Fenced for their intrinsics; CMake builds it on x86 alone.
   Nothing here runs unless the CPU has AVX2. Both sorts fall back to introsort on lengths the harness does not use.
   Their twins are vx_sort_bitonic and vx_sort_merge_scalar. */
#include "vx_sorting.h"

#include "vx_barrier.h"
#include "vx_base.h"
#include "vx_measure.h"

#include <stdbool.h>
#include <stddef.h>

#include <immintrin.h>

static __m256i load8(const uint32_t* p)
{
	return _mm256_loadu_si256((const __m256i*)p);
}

static void store8(uint32_t* p, __m256i v)
{
	_mm256_storeu_si256((__m256i*)p, v);
}

/* Compare-exchange eight lanes with their partners: lane r is paired with lane idx[r] (the permutation), and keeps the
   smaller key where keepmin's lane is all ones, else the larger. */
static __m256i cex8(__m256i v, __m256i idx, __m256i keepmin)
{
	const __m256i p = _mm256_permutevar8x32_epi32(v, idx);
	const __m256i lo = _mm256_min_epu32(v, p);
	const __m256i hi = _mm256_max_epu32(v, p);
	return _mm256_blendv_epi8(hi, lo, keepmin);
}

/* Sorts the eight keys of a register ascending: a fixed bitonic network of six stages. */
static __m256i sort8(__m256i v)
{
	const __m256i i1 = _mm256_setr_epi32(1, 0, 3, 2, 5, 4, 7, 6);
	const __m256i i2 = _mm256_setr_epi32(2, 3, 0, 1, 6, 7, 4, 5);
	const __m256i i4 = _mm256_setr_epi32(4, 5, 6, 7, 0, 1, 2, 3);
	v = cex8(v, i1, _mm256_setr_epi32(-1, 0, 0, -1, -1, 0, 0, -1));
	v = cex8(v, i2, _mm256_setr_epi32(-1, -1, 0, 0, 0, 0, -1, -1));
	v = cex8(v, i1, _mm256_setr_epi32(-1, 0, -1, 0, 0, -1, 0, -1));
	v = cex8(v, i4, _mm256_setr_epi32(-1, -1, -1, -1, 0, 0, 0, 0));
	v = cex8(v, i2, _mm256_setr_epi32(-1, -1, 0, 0, -1, -1, 0, 0));
	v = cex8(v, i1, _mm256_setr_epi32(-1, 0, -1, 0, -1, 0, -1, 0));
	return v;
}

/* Merges two ascending eight-key registers: lo takes the smallest eight, hi the largest eight, both ascending. b is
   reversed to make a bitonic sixteen, which is then bitonic-merged. */
static void merge16(__m256i a, __m256i b, __m256i* out_lo, __m256i* out_hi)
{
	const __m256i i1 = _mm256_setr_epi32(1, 0, 3, 2, 5, 4, 7, 6);
	const __m256i i2 = _mm256_setr_epi32(2, 3, 0, 1, 6, 7, 4, 5);
	const __m256i i4 = _mm256_setr_epi32(4, 5, 6, 7, 0, 1, 2, 3);
	const __m256i rev = _mm256_setr_epi32(7, 6, 5, 4, 3, 2, 1, 0);
	const __m256i a4 = _mm256_setr_epi32(-1, -1, -1, -1, 0, 0, 0, 0);
	const __m256i a2 = _mm256_setr_epi32(-1, -1, 0, 0, -1, -1, 0, 0);
	const __m256i a1 = _mm256_setr_epi32(-1, 0, -1, 0, -1, 0, -1, 0);

	const __m256i br = _mm256_permutevar8x32_epi32(b, rev);
	__m256i lo = _mm256_min_epu32(a, br);
	__m256i hi = _mm256_max_epu32(a, br);
	lo = cex8(lo, i4, a4);
	lo = cex8(lo, i2, a2);
	lo = cex8(lo, i1, a1);
	hi = cex8(hi, i4, a4);
	hi = cex8(hi, i2, a2);
	hi = cex8(hi, i1, a1);
	*out_lo = lo;
	*out_hi = hi;
}

/* The bitonic network of vx_sort_bitonic, comparing eight lanes at a time. Inter-register stages (stride
   of eight or more) are straight min and max; intra-register stages (strides 4, 2 and 1) permute within the register. */
void vx_sort_bitonic_avx2(dd_slice_u32 a, dd_slice_u32 scratch)
{
	(void)scratch;
	const size_t n = a.len;
	if (n < 16 || (n & (n - 1)) != 0)
	{
		vx_sort_introsort(a);
		return;
	}

	const __m256i all_ones = _mm256_set1_epi32(-1);

	for (size_t k = 2; k <= n; k <<= 1)
	{
		for (size_t j = k >> 1; j > 0; j >>= 1)
		{
			if (j >= 8)
			{
				/* Inter-register: lanes i..i+7 pair with l..l+7 element-wise. */
				for (size_t i = 0; i < n; i += 8)
				{
					const size_t l = i ^ j;
					if (l > i)
					{
						const __m256i vi = load8(a.p + i);
						const __m256i vl = load8(a.p + l);
						const __m256i lo = _mm256_min_epu32(vi, vl);
						const __m256i hi = _mm256_max_epu32(vi, vl);
						if ((i & k) == 0)
						{
							store8(a.p + i, lo);
							store8(a.p + l, hi);
						}
						else
						{
							store8(a.p + i, hi);
							store8(a.p + l, lo);
						}
					}
				}
				continue;
			}

			/* Intra-register: the partner of lane r is lane r ^ j, for j in {4, 2, 1}. */
			uint32_t idx_words[8];
			uint32_t pat_words[8]; /* ascending keep-min pattern: r < r ^ j */
			for (uint32_t r = 0; r < 8; ++r)
			{
				idx_words[r] = r ^ (uint32_t)j;
				pat_words[r] = (r < (r ^ (uint32_t)j)) ? UINT32_C(0xFFFFFFFF) : 0u;
			}
			const __m256i vidx = _mm256_loadu_si256((const __m256i*)idx_words);
			const __m256i pmask = _mm256_loadu_si256((const __m256i*)pat_words);

			if (k >= 8)
			{
				/* The direction is uniform across each eight-lane block. */
				const __m256i pmask_desc = _mm256_xor_si256(pmask, all_ones);
				for (size_t i = 0; i < n; i += 8)
				{
					const __m256i v = load8(a.p + i);
					const __m256i p = _mm256_permutevar8x32_epi32(v, vidx);
					const __m256i lo = _mm256_min_epu32(v, p);
					const __m256i hi = _mm256_max_epu32(v, p);
					__m256i keepmin = pmask_desc;
					if ((i & k) == 0)
					{
						keepmin = pmask;
					}
					store8(a.p + i, _mm256_blendv_epi8(hi, lo, keepmin));
				}
			}
			else
			{
				/* k is 2 or 4: the direction alternates within each block, by lane. */
				uint32_t km_words[8];
				for (uint32_t r = 0; r < 8; ++r)
				{
					const bool low = r < (r ^ (uint32_t)j);
					const bool descending = (r & (uint32_t)k) != 0;
					km_words[r] = (low != descending) ? UINT32_C(0xFFFFFFFF) : 0u;
				}
				const __m256i keepmin = _mm256_loadu_si256((const __m256i*)km_words);
				for (size_t i = 0; i < n; i += 8)
				{
					const __m256i v = load8(a.p + i);
					const __m256i p = _mm256_permutevar8x32_epi32(v, vidx);
					const __m256i lo = _mm256_min_epu32(v, p);
					const __m256i hi = _mm256_max_epu32(v, p);
					store8(a.p + i, _mm256_blendv_epi8(hi, lo, keepmin));
				}
			}
		}
	}
}

/* A bottom-up SIMD merge sort: blocks of eight are sorted in registers, then runs are merged two ways, eight keys a
   step, carrying the top eight forward. */
void vx_sort_merge_avx2(dd_slice_u32 a, dd_slice_u32 scratch)
{
	const size_t n = a.len;
	if (n < 16 || (n & (n - 1)) != 0)
	{
		vx_sort_introsort(a);
		return;
	}
	VX_CHECK(scratch.len >= n);

	/* Phase 1: sort each block of eight in a register. */
	for (size_t i = 0; i < n; i += 8)
	{
		store8(a.p + i, sort8(load8(a.p + i)));
	}

	/* Phase 2: bottom-up merges, ping-ponging between a and scratch. */
	uint32_t* src = a.p;
	uint32_t* dst = scratch.p;
	for (size_t run = 8; run < n; run <<= 1)
	{
		for (size_t i = 0; i < n; i += 2 * run)
		{
			const uint32_t* run_a = src + i;
			const uint32_t* run_b = src + i + run;
			uint32_t* out = dst + i;
			size_t ia = 8;
			size_t ib = 8;
			size_t io = 0;

			__m256i lo = _mm256_setzero_si256();
			__m256i hi = _mm256_setzero_si256();
			merge16(load8(run_a), load8(run_b), &lo, &hi);
			store8(out + io, lo);
			io += 8;

			/* Pull the next eight from whichever run has the smaller head, merge them with the carried top eight, and
			   emit the new bottom eight. */
			while (ia < run && ib < run)
			{
				__m256i nxt;
				if (run_a[ia] <= run_b[ib])
				{
					nxt = load8(run_a + ia);
					ia += 8;
				}
				else
				{
					nxt = load8(run_b + ib);
					ib += 8;
				}
				merge16(hi, nxt, &lo, &hi);
				store8(out + io, lo);
				io += 8;
			}
			while (ia < run)
			{
				const __m256i nxt = load8(run_a + ia);
				ia += 8;
				merge16(hi, nxt, &lo, &hi);
				store8(out + io, lo);
				io += 8;
			}
			while (ib < run)
			{
				const __m256i nxt = load8(run_b + ib);
				ib += 8;
				merge16(hi, nxt, &lo, &hi);
				store8(out + io, lo);
				io += 8;
			}
			store8(out + io, hi);
		}
		uint32_t* tmp = src;
		src = dst;
		dst = tmp;
	}

	if (src != a.p)
	{
		vx_slice_u32_copy(a, dd_view_u32_make(src, n));
	}
}

/* The copy that restores the unsorted input is charged to every contestant alike. */
static void bitonic_avx2_loop(const void* ctx, uint64_t ops)
{
	const vx_sort_inputs* in = ctx;
	const dd_view_u32 master = in->master;
	const dd_slice_u32 work = in->work;
	const dd_slice_u32 scratch = in->scratch;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_slice_u32_copy(work, master);
		vx_clobber_memory();
		vx_sort_bitonic_avx2(work, scratch);
		vx_keep_u64(work.p[0]);
	}
}

static void merge_avx2_loop(const void* ctx, uint64_t ops)
{
	const vx_sort_inputs* in = ctx;
	const dd_view_u32 master = in->master;
	const dd_slice_u32 work = in->work;
	const dd_slice_u32 scratch = in->scratch;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_slice_u32_copy(work, master);
		vx_clobber_memory();
		vx_sort_merge_avx2(work, scratch);
		vx_keep_u64(work.p[0]);
	}
}

double vx_bench_sort_bitonic_avx2(uint64_t budget_ns, const vx_sort_inputs* in)
{
	vx_sort_check_inputs(in);
	return vx_measure(budget_ns, bitonic_avx2_loop, in);
}

double vx_bench_sort_merge_avx2(uint64_t budget_ns, const vx_sort_inputs* in)
{
	vx_sort_check_inputs(in);
	return vx_measure(budget_ns, merge_avx2_loop, in);
}
