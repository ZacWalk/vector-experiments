/* distance_tests.c: the distance kernels. The scalar kernel is held to the definition, and every other contestant to
   its plain-C twin, on the generator's pairs and on the edge cases. A kernel the CPU lacks is skipped, and the skip is
   noted. */
#include "vx_suites.h"

#include "vx_base.h"
#include "vx_contestants.h"
#include "vx_random.h"

#include <stdio.h>
#include <string.h>

enum
{
	VX_TEST_PAIRS = 512
};

/* The pairs every case runs on: random from the seed, then the edge cases - identical vectors, and the largest
   difference in every byte - in the first two. */
typedef struct vx_distance_pairs
{
	dd_arena arena;
	vx_vector64* a;
	vx_vector64* b;
} vx_distance_pairs;

static vx_vector64 random_vector(vx_mt19937* g)
{
	vx_vector64 v;
	for (size_t i = 0; i < VX_VECTOR_BYTES; ++i)
	{
		v.h[i] = (uint8_t)vx_mt19937_next(g);
	}
	return v;
}

static bool pairs_make(dd_test* t, vx_distance_pairs* pairs)
{
	dd_arena_init_growable(&pairs->arena, t->alloc, 0);
	pairs->a = dd_arena_array(&pairs->arena, VX_TEST_PAIRS, sizeof(vx_vector64), VX_VECTOR_BYTES);
	pairs->b = dd_arena_array(&pairs->arena, VX_TEST_PAIRS, sizeof(vx_vector64), VX_VECTOR_BYTES);
	if (!DD_EXPECT(t, !pairs->arena.failed))
	{
		dd_arena_free(&pairs->arena);
		return false;
	}

	vx_mt19937 g;
	vx_mt19937_seed(&g, 0xD157u);
	for (size_t i = 0; i < VX_TEST_PAIRS; ++i)
	{
		pairs->a[i] = random_vector(&g);
		pairs->b[i] = random_vector(&g);
	}
	pairs->b[0] = pairs->a[0];
	memset(pairs->a[1].h, 0x00, VX_VECTOR_BYTES);
	memset(pairs->b[1].h, 0xFF, VX_VECTOR_BYTES);
	return true;
}

/* The definition itself: the sum over the bytes of the absolute difference. */
static uint64_t distance_definition(const vx_vector64* a, const vx_vector64* b)
{
	uint64_t sum = 0;
	for (size_t i = 0; i < VX_VECTOR_BYTES; ++i)
	{
		const uint32_t x = a->h[i];
		const uint32_t y = b->h[i];
		sum += x > y ? x - y : y - x;
	}
	return sum;
}

static void edges(dd_test* t)
{
	vx_distance_pairs pairs;
	if (!pairs_make(t, &pairs))
	{
		return;
	}
	DD_EXPECT_EQ_U64(t, 0, vx_distance_scalar(&pairs.a[0], &pairs.b[0]));
	DD_EXPECT_EQ_U64(t, VX_VECTOR_BYTES * 255, vx_distance_scalar(&pairs.a[1], &pairs.b[1]));
	dd_arena_free(&pairs.arena);
}

static void scalar_definition(dd_test* t)
{
	vx_distance_pairs pairs;
	if (!pairs_make(t, &pairs))
	{
		return;
	}
	size_t mismatches = 0;
	for (size_t i = 0; i < VX_TEST_PAIRS; ++i)
	{
		if (vx_distance_scalar(&pairs.a[i], &pairs.b[i]) != distance_definition(&pairs.a[i], &pairs.b[i]))
		{
			++mismatches;
		}
	}
	DD_EXPECT_EQ_U64(t, 0, mismatches);
	dd_arena_free(&pairs.arena);
}

/* Every contestant with a twin, in every group this build has, agrees with it on every pair. */
static void contestants_match_twin(dd_test* t)
{
	vx_distance_pairs pairs;
	if (!pairs_make(t, &pairs))
	{
		return;
	}
	const vx_cpu_features cpu = vx_cpu_detect();
	const vx_contestants all = vx_contestants_all();
	for (size_t gi = 0; gi < VX_CONTESTANT_GROUPS; ++gi)
	{
		const vx_distance_contestants list = all.group[gi].distance;
		for (size_t c = 0; c < list.len; ++c)
		{
			const vx_distance_contestant* k = &list.p[c];
			char what[96];
			if (k->twin == NULL)
			{
				continue;
			}
			if (!vx_cpu_has(&cpu, k->isa))
			{
				(void)snprintf(what, sizeof what, "skipped %.*s: this CPU does not have it", (int)k->name.len,
				               (const char*)k->name.p);
				dd_test_note(t, what);
				continue;
			}
			size_t mismatches = 0;
			for (size_t i = 0; i < VX_TEST_PAIRS; ++i)
			{
				if (k->kernel(&pairs.a[i], &pairs.b[i]) != k->twin(&pairs.a[i], &pairs.b[i]))
				{
					++mismatches;
				}
			}
			if (!DD_EXPECT_EQ_U64(t, 0, mismatches))
			{
				(void)snprintf(what, sizeof what, "%.*s disagrees with its twin", (int)k->name.len,
				               (const char*)k->name.p);
				dd_test_note(t, what);
			}
		}
	}
	dd_arena_free(&pairs.arena);
}

static const dd_test_case cases[] = {
	{"edges", edges},
	{"scalar_definition", scalar_definition},
	{"contestants_match_twin", contestants_match_twin},
};

const dd_test_suite vx_distance_suite = {"distance", cases, sizeof cases / sizeof cases[0]};
