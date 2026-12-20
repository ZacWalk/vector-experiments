/* sort_tests.c: the sorts against qsort, and each SIMD sort against its plain-C twin, on every size that crosses a
   kernel's block boundary and on keys random, sorted, reversed, all equal, of a few distinct values, and in organ pipe,
   which is where a partition goes wrong. A sort the CPU lacks is skipped, and the skip is noted. */
#include "vx_suites.h"

#include "vx_base.h"
#include "vx_contestants.h"
#include "vx_random.h"

#include <stdio.h>

enum
{
	VX_TEST_MAX_KEYS = 65536
};

typedef enum vx_key_pattern
{
	VX_KEYS_RANDOM,
	VX_KEYS_ASCENDING,
	VX_KEYS_DESCENDING,
	VX_KEYS_EQUAL,
	VX_KEYS_FEW,
	VX_KEYS_ORGAN_PIPE
} vx_key_pattern;

static const vx_key_pattern key_patterns[] = {
	VX_KEYS_RANDOM, VX_KEYS_ASCENDING, VX_KEYS_DESCENDING, VX_KEYS_EQUAL, VX_KEYS_FEW, VX_KEYS_ORGAN_PIPE,
};

static const size_t key_counts[] = {0,  1,  2,  3,   7,   8,   9,   15,   16,   17,
                                    31, 32, 33, 100, 255, 256, 257, 1000, 4096, VX_TEST_MAX_KEYS};

/* A sort under test: its name, what the CPU must have, and the plain-C twin it must agree with exactly, or null. */
typedef struct vx_sort_case
{
	dd_string name;
	vx_isa isa;
	vx_sort_fn* sort;
	vx_sort_fn* twin;
} vx_sort_case;

typedef struct vx_sort_cases
{
	const vx_sort_case* p;
	size_t len;
} vx_sort_cases;

static void fill_keys(dd_slice_u32 s, vx_key_pattern pattern, vx_mt19937* g)
{
	for (size_t i = 0; i < s.len; ++i)
	{
		switch (pattern)
		{
		case VX_KEYS_RANDOM: s.p[i] = vx_mt19937_next(g); break;
		case VX_KEYS_ASCENDING: s.p[i] = (uint32_t)i; break;
		case VX_KEYS_DESCENDING: s.p[i] = (uint32_t)(s.len - i); break;
		case VX_KEYS_EQUAL: s.p[i] = 7u; break;
		case VX_KEYS_FEW: s.p[i] = vx_mt19937_next(g) & 3u; break;
		/* 1, 3, 5, ... then ..., 6, 4, 2: a permutation of 1..n. Median-of-three partitions split it badly, so
		   introsort runs out of depth and takes its heapsort fallback at the suite's sizes of 255 keys and up. */
		case VX_KEYS_ORGAN_PIPE:
		{
			const size_t odds = (s.len + 1) / 2;
			s.p[i] = i < odds ? (uint32_t)(2 * i + 1) : (uint32_t)(2 * (s.len - i));
			break;
		}
		}
	}
}

static void note_failure(dd_test* t, const char* what, dd_string name, size_t n, vx_key_pattern pattern)
{
	char line[128];
	(void)snprintf(line, sizeof line, "%.*s %s on %zu keys (pattern %d)", (int)name.len, (const char*)name.p, what, n,
	               (int)pattern);
	dd_test_note(t, line);
}

/* Every case the CPU has sorts every input as qsort does, and as its twin does when it has one. */
static void check_sorts(dd_test* t, vx_sort_cases cases)
{
	const vx_cpu_features cpu = vx_cpu_detect();
	size_t runnable = 0;
	for (size_t c = 0; c < cases.len; ++c)
	{
		if (vx_cpu_has(&cpu, cases.p[c].isa))
		{
			++runnable;
		}
		else
		{
			char line[96];
			(void)snprintf(line, sizeof line, "skipped %.*s: this CPU does not have it", (int)cases.p[c].name.len,
			               (const char*)cases.p[c].name.p);
			dd_test_note(t, line);
		}
	}
	if (runnable == 0)
	{
		dd_test_skip(t, "no sort here that this build has and this CPU runs");
		return;
	}

	dd_arena arena;
	dd_arena_init_growable(&arena, t->alloc, 0);
	const dd_slice_u32 input = vx_arena_u32(&arena, VX_TEST_MAX_KEYS);
	const dd_slice_u32 work = vx_arena_u32(&arena, VX_TEST_MAX_KEYS);
	const dd_slice_u32 scratch = vx_arena_u32(&arena, VX_TEST_MAX_KEYS);
	const dd_slice_u32 want = vx_arena_u32(&arena, VX_TEST_MAX_KEYS);
	const dd_slice_u32 twin = vx_arena_u32(&arena, VX_TEST_MAX_KEYS);
	if (!DD_EXPECT(t, !arena.failed))
	{
		dd_arena_free(&arena);
		return;
	}

	vx_mt19937 g;
	vx_mt19937_seed(&g, 0x50A7u);
	for (size_t s = 0; s < sizeof key_counts / sizeof key_counts[0]; ++s)
	{
		for (size_t pi = 0; pi < sizeof key_patterns / sizeof key_patterns[0]; ++pi)
		{
			const size_t n = key_counts[s];
			const vx_key_pattern pattern = key_patterns[pi];
			const dd_slice_u32 in = vx_slice_u32_sub(input, 0, n);
			const dd_slice_u32 sc = vx_slice_u32_sub(scratch, 0, n);
			const dd_slice_u32 ref = vx_slice_u32_sub(want, 0, n);
			fill_keys(in, pattern, &g);
			vx_slice_u32_copy(ref, dd_slice_u32_view(in));
			vx_sort_qsort(ref, sc);

			for (size_t c = 0; c < cases.len; ++c)
			{
				const vx_sort_case* k = &cases.p[c];
				if (!vx_cpu_has(&cpu, k->isa))
				{
					continue;
				}
				const dd_slice_u32 w = vx_slice_u32_sub(work, 0, n);
				vx_slice_u32_copy(w, dd_slice_u32_view(in));
				k->sort(w, sc);
				if (!DD_EXPECT(t, vx_view_u32_equal(dd_slice_u32_view(w), dd_slice_u32_view(ref))))
				{
					note_failure(t, "differs from qsort", k->name, n, pattern);
				}
				if (k->twin != NULL)
				{
					const dd_slice_u32 tw = vx_slice_u32_sub(twin, 0, n);
					vx_slice_u32_copy(tw, dd_slice_u32_view(in));
					k->twin(tw, sc);
					if (!DD_EXPECT(t, vx_view_u32_equal(dd_slice_u32_view(w), dd_slice_u32_view(tw))))
					{
						note_failure(t, "differs from its plain-C twin", k->name, n, pattern);
					}
				}
			}
		}
	}
	dd_arena_free(&arena);
}

static void introsort_case(dd_slice_u32 a, dd_slice_u32 scratch)
{
	(void)scratch;
	vx_sort_introsort(a);
}

static void heapsort_case(dd_slice_u32 a, dd_slice_u32 scratch)
{
	(void)scratch;
	vx_sort_heapsort(a);
}

/* The portable sorts, and the building blocks the contestants are made of. */
static void plain_sorts(dd_test* t)
{
	static const vx_sort_case plain[] = {
		{DD_STR("introsort"), VX_ISA_NONE, introsort_case, NULL},
		{DD_STR("heapsort"), VX_ISA_NONE, heapsort_case, NULL},
		{DD_STR("radix"), VX_ISA_NONE, vx_sort_radix, NULL},
		{DD_STR("bitonic"), VX_ISA_NONE, vx_sort_bitonic, NULL},
		{DD_STR("k-way merge"), VX_ISA_NONE, vx_sort_kmerge, NULL},
		{DD_STR("merge twin"), VX_ISA_NONE, vx_sort_merge_scalar, NULL},
	};
	const vx_sort_cases list = {plain, sizeof plain / sizeof plain[0]};
	check_sorts(t, list);
}

/* Every sort contestant in every group this build has: the harness's sort table, the SIMD sorts and their twins
   among them. */
static void contestants_match(dd_test* t)
{
	enum
	{
		VX_TEST_MAX_CONTESTANTS = 32
	};
	vx_sort_case found[VX_TEST_MAX_CONTESTANTS];
	size_t count = 0;
	const vx_contestants all = vx_contestants_all();
	for (size_t gi = 0; gi < VX_CONTESTANT_GROUPS; ++gi)
	{
		const vx_sort_contestants group = all.group[gi].sort;
		for (size_t c = 0; c < group.len; ++c)
		{
			if (!DD_EXPECT(t, count < VX_TEST_MAX_CONTESTANTS))
			{
				return;
			}
			found[count].name = group.p[c].name;
			found[count].isa = group.p[c].isa;
			found[count].sort = group.p[c].sort;
			found[count].twin = group.p[c].twin;
			++count;
		}
	}
	const vx_sort_cases list = {found, count};
	check_sorts(t, list);
}

static const dd_test_case cases[] = {
	{"plain_sorts", plain_sorts},
	{"contestants_match", contestants_match},
};

const dd_test_suite vx_sort_suite = {"sort", cases, sizeof cases / sizeof cases[0]};
