/* vx_random.c: the Mersenne Twister of vx_random.h: its seeding, the twist that regenerates its 624 words, and the
   tempering of each output. */
#include "vx_random.h"

enum
{
	VX_MT_SHIFT = 397
};

void vx_mt19937_seed(vx_mt19937* g, uint32_t seed)
{
	g->mt[0] = seed;
	for (size_t i = 1; i < VX_MT19937_WORDS; ++i)
	{
		g->mt[i] = UINT32_C(1812433253) * (g->mt[i - 1] ^ (g->mt[i - 1] >> 30)) + (uint32_t)i;
	}
	g->index = VX_MT19937_WORDS;
}

/* Regenerates all 624 words. Each word reads the ones after it, wrapping, which by then hold their new values, as the
   reference generator's three loops do. */
static void twist(vx_mt19937* g)
{
	for (size_t i = 0; i < VX_MT19937_WORDS; ++i)
	{
		const uint32_t y = (g->mt[i] & UINT32_C(0x80000000)) |
		                   (g->mt[(i + 1) % VX_MT19937_WORDS] & UINT32_C(0x7fffffff));
		g->mt[i] = g->mt[(i + VX_MT_SHIFT) % VX_MT19937_WORDS] ^ (y >> 1) ^ ((y & 1u) != 0 ? UINT32_C(0x9908b0df) : 0u);
	}
	g->index = 0;
}

uint32_t vx_mt19937_next(vx_mt19937* g)
{
	if (g->index >= VX_MT19937_WORDS)
	{
		twist(g);
	}
	uint32_t y = g->mt[g->index];
	++g->index;
	y ^= y >> 11;
	y ^= (y << 7) & UINT32_C(0x9d2c5680);
	y ^= (y << 15) & UINT32_C(0xefc60000);
	y ^= y >> 18;
	return y;
}
