/* vx_sorting.c: the plain-C sorts - introsort and its heapsort fallback, radix (VMCRS), the bitonic network (JIT-SN),
   the k-way merge (RP-KWM) and the AVX2 merge sort's twin - and the timing loops of the three that are rows. */
#include "vx_sorting.h"

#include "vx_barrier.h"
#include "vx_base.h"
#include "vx_measure.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum
{
	VX_INTRO_THRESHOLD = 16, /* ranges this short are left for the final insertion sort */
	VX_KWAY_RUNS = 16        /* K: the number of sorted runs the k-way merge merges */
};

static void swap_u32(uint32_t* x, uint32_t* y)
{
	const uint32_t t = *x;
	*x = *y;
	*y = t;
}

/* ---- Introsort ----------------------------------------------------------------------------------------------- */

static void insertion_sort(dd_slice_u32 a)
{
	for (size_t i = 1; i < a.len; ++i)
	{
		const uint32_t v = a.p[i];
		size_t j = i;
		while (j > 0 && v < a.p[j - 1])
		{
			a.p[j] = a.p[j - 1];
			--j;
		}
		a.p[j] = v;
	}
}

/* Heapsort: a max-heap sifted down from root within the first end keys. */
static void sift_down(dd_slice_u32 a, size_t root, size_t end)
{
	for (;;)
	{
		size_t child = 2 * root + 1;
		if (child >= end)
		{
			return;
		}
		if (child + 1 < end && a.p[child] < a.p[child + 1])
		{
			++child;
		}
		if (!(a.p[root] < a.p[child]))
		{
			return;
		}
		swap_u32(&a.p[root], &a.p[child]);
		root = child;
	}
}

void vx_sort_heapsort(dd_slice_u32 a)
{
	const size_t n = a.len;
	for (size_t i = n / 2; i > 0; --i)
	{
		sift_down(a, i - 1, n);
	}
	for (size_t end = n; end > 1; --end)
	{
		swap_u32(&a.p[0], &a.p[end - 1]);
		sift_down(a, 0, end - 1);
	}
}

/* Hoare partition about the median of the first, middle and last keys, which are ordered first so that the middle one
   is the median. Returns j < a.len - 1 such that no key after j is below a key up to j. Needs at least three keys. */
static size_t partition_keys(dd_slice_u32 a)
{
	const size_t n = a.len;
	const size_t mid = (n - 1) / 2;
	if (a.p[mid] < a.p[0])
	{
		swap_u32(&a.p[mid], &a.p[0]);
	}
	if (a.p[n - 1] < a.p[0])
	{
		swap_u32(&a.p[n - 1], &a.p[0]);
	}
	if (a.p[n - 1] < a.p[mid])
	{
		swap_u32(&a.p[n - 1], &a.p[mid]);
	}
	const uint32_t pivot = a.p[mid];

	size_t i = 0;
	size_t j = n - 1;
	for (;;)
	{
		while (a.p[i] < pivot)
		{
			++i;
		}
		while (pivot < a.p[j])
		{
			--j;
		}
		if (i >= j)
		{
			return j;
		}
		swap_u32(&a.p[i], &a.p[j]);
		++i;
		--j;
	}
}

/* A range still to sort, and the partitions it may still take before it is heap sorted. */
typedef struct vx_sort_range
{
	size_t lo;
	size_t hi;
	size_t depth;
} vx_sort_range;

/* The depth limit is 2 * log2(n), so at most 2 * 63 + 1 ranges wait on the stack at once: they are pushed with strictly
   falling depths, and there are at most that many depths. */
enum
{
	VX_INTRO_STACK = 2 * 64 + 2
};

void vx_sort_introsort(dd_slice_u32 a)
{
	size_t depth_limit = 0;
	for (size_t m = a.len; m > 1; m >>= 1)
	{
		depth_limit += 2;
	}

	vx_sort_range stack[VX_INTRO_STACK];
	size_t top = 0;
	stack[top++] = (vx_sort_range){0, a.len, depth_limit};
	while (top > 0)
	{
		vx_sort_range r = stack[--top];
		while (r.hi - r.lo > VX_INTRO_THRESHOLD)
		{
			const dd_slice_u32 part = vx_slice_u32_sub(a, r.lo, r.hi - r.lo);
			if (r.depth == 0)
			{
				vx_sort_heapsort(part);
				r.hi = r.lo;
				break;
			}
			--r.depth;
			const size_t cut = r.lo + partition_keys(part);
			VX_CHECK(top < VX_INTRO_STACK);
			stack[top++] = (vx_sort_range){cut + 1, r.hi, r.depth};
			r.hi = cut + 1;
		}
	}

	/* Every range left at most VX_INTRO_THRESHOLD long is within that many places of its final position. */
	insertion_sort(a);
}

/* ---- Radix (VMCRS) ------------------------------------------------------------------------------------------- */

static inline void radix_sort(dd_slice_u32 a, dd_slice_u32 scratch)
{
	const size_t n = a.len;
	if (n < 2)
	{
		return;
	}
	VX_CHECK(scratch.len >= n);

	/* The per-byte histograms do not depend on element order, so one read pass builds all four. */
	size_t count[4][256];
	memset(count, 0, sizeof count);
	for (size_t i = 0; i < n; ++i)
	{
		const uint32_t v = a.p[i];
		++count[0][v & 0xFFu];
		++count[1][(v >> 8) & 0xFFu];
		++count[2][(v >> 16) & 0xFFu];
		++count[3][(v >> 24) & 0xFFu];
	}

	for (size_t b = 0; b < 4; ++b)
	{
		size_t sum = 0;
		for (size_t d = 0; d < 256; ++d)
		{
			const size_t c = count[b][d];
			count[b][d] = sum;
			sum += c;
		}
	}

	uint32_t* src = a.p;
	uint32_t* dst = scratch.p;
	for (uint32_t b = 0; b < 4; ++b)
	{
		const uint32_t shift = b * 8u;
		size_t* off = count[b];
		for (size_t i = 0; i < n; ++i)
		{
			const uint32_t v = src[i];
			dst[off[(v >> shift) & 0xFFu]++] = v;
		}
		uint32_t* tmp = src;
		src = dst;
		dst = tmp;
	}
	/* Four passes is an even number of swaps, so the sorted keys are back in a. */
}

void vx_sort_radix(dd_slice_u32 a, dd_slice_u32 scratch)
{
	radix_sort(a, scratch);
}

/* ---- Bitonic (JIT-SN) ---------------------------------------------------------------------------------------- */

static inline void bitonic_sort(dd_slice_u32 a)
{
	const size_t n = a.len;
	if (n < 2 || (n & (n - 1)) != 0)
	{
		vx_sort_introsort(a);
		return;
	}

	for (size_t k = 2; k <= n; k <<= 1)
	{
		for (size_t j = k >> 1; j > 0; j >>= 1)
		{
			for (size_t i = 0; i < n; ++i)
			{
				const size_t partner = i ^ j;
				if (partner > i)
				{
					const bool ascending = (i & k) == 0;
					const uint32_t x = a.p[i];
					const uint32_t y = a.p[partner];
					const uint32_t lo = x < y ? x : y;
					const uint32_t hi = x < y ? y : x;
					a.p[i] = ascending ? lo : hi;
					a.p[partner] = ascending ? hi : lo;
				}
			}
		}
	}
}

void vx_sort_bitonic(dd_slice_u32 a, dd_slice_u32 scratch)
{
	(void)scratch;
	bitonic_sort(a);
}

/* ---- K-way merge (RP-KWM) ------------------------------------------------------------------------------------ */

static inline void kmerge_sort(dd_slice_u32 a, dd_slice_u32 scratch)
{
	const size_t n = a.len;
	if (n < VX_KWAY_RUNS * 2)
	{
		vx_sort_introsort(a);
		return;
	}
	VX_CHECK(scratch.len >= n);

	size_t start[VX_KWAY_RUNS + 1];
	size_t head[VX_KWAY_RUNS];
	const size_t base = n / VX_KWAY_RUNS;
	const size_t rem = n % VX_KWAY_RUNS;
	size_t s = 0;
	for (size_t r = 0; r < VX_KWAY_RUNS; ++r)
	{
		start[r] = s;
		head[r] = s;
		const size_t len = base + (r < rem ? 1 : 0);
		vx_sort_introsort(vx_slice_u32_sub(a, s, len));
		s += len;
	}
	start[VX_KWAY_RUNS] = n;

	/* Each output key is the smallest of the K run heads, found by a scan of all K. */
	for (size_t out = 0; out < n; ++out)
	{
		uint32_t best = 0;
		size_t best_run = VX_KWAY_RUNS;
		for (size_t r = 0; r < VX_KWAY_RUNS; ++r)
		{
			if (head[r] < start[r + 1])
			{
				const uint32_t v = a.p[head[r]];
				if (best_run == VX_KWAY_RUNS || v < best)
				{
					best = v;
					best_run = r;
				}
			}
		}
		scratch.p[out] = best;
		VX_CHECK(best_run < VX_KWAY_RUNS); /* out < n, and the runs hold n keys, so some head is left */
		++head[best_run];
	}

	vx_slice_u32_copy(a, dd_view_u32_make(scratch.p, n));
}

void vx_sort_kmerge(dd_slice_u32 a, dd_slice_u32 scratch)
{
	kmerge_sort(a, scratch);
}

/* ---- The plain-C twin of the AVX2 merge sort ----------------------------------------------------------------- */

/* Eight keys, as one AVX2 register holds them, and the compare-exchange and network the AVX2 kernel runs on them, lane
   by lane. */
typedef struct vx_lanes8
{
	uint32_t v[8];
} vx_lanes8;

typedef struct vx_lanes8_pair
{
	vx_lanes8 lo;
	vx_lanes8 hi;
} vx_lanes8_pair;

/* Lane r is compared with lane partner[r]; it keeps the smaller key where keep_min[r], else the larger. */
static vx_lanes8 twin_cex8(vx_lanes8 x, const uint32_t partner[8], const bool keep_min[8])
{
	vx_lanes8 out;
	for (size_t r = 0; r < 8; ++r)
	{
		const uint32_t other = x.v[partner[r]];
		const uint32_t lo = x.v[r] < other ? x.v[r] : other;
		const uint32_t hi = x.v[r] < other ? other : x.v[r];
		out.v[r] = keep_min[r] ? lo : hi;
	}
	return out;
}

/* Sorts the eight keys ascending: a fixed bitonic network of six stages. */
static vx_lanes8 twin_sort8(vx_lanes8 v)
{
	static const uint32_t i1[8] = {1, 0, 3, 2, 5, 4, 7, 6};
	static const uint32_t i2[8] = {2, 3, 0, 1, 6, 7, 4, 5};
	static const uint32_t i4[8] = {4, 5, 6, 7, 0, 1, 2, 3};
	static const bool m1[8] = {true, false, false, true, true, false, false, true};
	static const bool m2[8] = {true, true, false, false, false, false, true, true};
	static const bool m3[8] = {true, false, true, false, false, true, false, true};
	static const bool m4[8] = {true, true, true, true, false, false, false, false};
	static const bool m5[8] = {true, true, false, false, true, true, false, false};
	static const bool m6[8] = {true, false, true, false, true, false, true, false};
	v = twin_cex8(v, i1, m1);
	v = twin_cex8(v, i2, m2);
	v = twin_cex8(v, i1, m3);
	v = twin_cex8(v, i4, m4);
	v = twin_cex8(v, i2, m5);
	v = twin_cex8(v, i1, m6);
	return v;
}

/* Merges two ascending eight-key runs: lo takes the smallest eight, hi the largest eight, both ascending. */
static vx_lanes8_pair twin_merge16(vx_lanes8 a, vx_lanes8 b)
{
	static const uint32_t rev[8] = {7, 6, 5, 4, 3, 2, 1, 0};
	static const uint32_t i1[8] = {1, 0, 3, 2, 5, 4, 7, 6};
	static const uint32_t i2[8] = {2, 3, 0, 1, 6, 7, 4, 5};
	static const uint32_t i4[8] = {4, 5, 6, 7, 0, 1, 2, 3};
	static const bool a4[8] = {true, true, true, true, false, false, false, false};
	static const bool a2[8] = {true, true, false, false, true, true, false, false};
	static const bool a1[8] = {true, false, true, false, true, false, true, false};

	vx_lanes8 br;
	for (size_t r = 0; r < 8; ++r)
	{
		br.v[r] = b.v[rev[r]];
	}

	vx_lanes8 lo;
	vx_lanes8 hi;
	for (size_t r = 0; r < 8; ++r)
	{
		lo.v[r] = a.v[r] < br.v[r] ? a.v[r] : br.v[r];
		hi.v[r] = a.v[r] < br.v[r] ? br.v[r] : a.v[r];
	}
	lo = twin_cex8(lo, i4, a4);
	lo = twin_cex8(lo, i2, a2);
	lo = twin_cex8(lo, i1, a1);
	hi = twin_cex8(hi, i4, a4);
	hi = twin_cex8(hi, i2, a2);
	hi = twin_cex8(hi, i1, a1);

	vx_lanes8_pair out = {lo, hi};
	return out;
}

static vx_lanes8 lanes_load(const uint32_t* p)
{
	vx_lanes8 v;
	memcpy(v.v, p, sizeof v.v);
	return v;
}

static void lanes_store(uint32_t* p, vx_lanes8 v)
{
	memcpy(p, v.v, sizeof v.v);
}

void vx_sort_merge_scalar(dd_slice_u32 a, dd_slice_u32 scratch)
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
		lanes_store(a.p + i, twin_sort8(lanes_load(a.p + i)));
	}

	/* Phase 2: bottom-up two-way merges, ping-ponging between a and scratch. Each merge carries its top eight forward. */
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

			vx_lanes8_pair m = twin_merge16(lanes_load(run_a), lanes_load(run_b));
			lanes_store(out + io, m.lo);
			io += 8;

			while (ia < run && ib < run)
			{
				vx_lanes8 nxt;
				if (run_a[ia] <= run_b[ib])
				{
					nxt = lanes_load(run_a + ia);
					ia += 8;
				}
				else
				{
					nxt = lanes_load(run_b + ib);
					ib += 8;
				}
				m = twin_merge16(m.hi, nxt);
				lanes_store(out + io, m.lo);
				io += 8;
			}
			while (ia < run)
			{
				m = twin_merge16(m.hi, lanes_load(run_a + ia));
				ia += 8;
				lanes_store(out + io, m.lo);
				io += 8;
			}
			while (ib < run)
			{
				m = twin_merge16(m.hi, lanes_load(run_b + ib));
				ib += 8;
				lanes_store(out + io, m.lo);
				io += 8;
			}
			lanes_store(out + io, m.hi);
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

/* ---- Timing ------------------------------------------------------------------------------------------------- */

void vx_sort_check_inputs(const vx_sort_inputs* in)
{
	VX_CHECK(in->master.len != 0);
	VX_CHECK(in->work.len == in->master.len && in->scratch.len >= in->master.len);
}

/* The copy that restores the unsorted input is charged to every contestant alike. */
static void radix_loop(const void* ctx, uint64_t ops)
{
	const vx_sort_inputs* in = ctx;
	const dd_view_u32 master = in->master;
	const dd_slice_u32 work = in->work;
	const dd_slice_u32 scratch = in->scratch;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_slice_u32_copy(work, master);
		vx_clobber_memory();
		radix_sort(work, scratch);
		vx_keep_u64(work.p[0]);
	}
}

static void bitonic_loop(const void* ctx, uint64_t ops)
{
	const vx_sort_inputs* in = ctx;
	const dd_view_u32 master = in->master;
	const dd_slice_u32 work = in->work;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_slice_u32_copy(work, master);
		vx_clobber_memory();
		bitonic_sort(work);
		vx_keep_u64(work.p[0]);
	}
}

static void kmerge_loop(const void* ctx, uint64_t ops)
{
	const vx_sort_inputs* in = ctx;
	const dd_view_u32 master = in->master;
	const dd_slice_u32 work = in->work;
	const dd_slice_u32 scratch = in->scratch;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_slice_u32_copy(work, master);
		vx_clobber_memory();
		kmerge_sort(work, scratch);
		vx_keep_u64(work.p[0]);
	}
}

double vx_bench_sort_radix(uint64_t budget_ns, const vx_sort_inputs* in)
{
	vx_sort_check_inputs(in);
	return vx_measure(budget_ns, radix_loop, in);
}

double vx_bench_sort_bitonic(uint64_t budget_ns, const vx_sort_inputs* in)
{
	vx_sort_check_inputs(in);
	return vx_measure(budget_ns, bitonic_loop, in);
}

double vx_bench_sort_kmerge(uint64_t budget_ns, const vx_sort_inputs* in)
{
	vx_sort_check_inputs(in);
	return vx_measure(budget_ns, kmerge_loop, in);
}
