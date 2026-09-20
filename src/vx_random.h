/* vx_random.h: the Mersenne Twister, MT19937, exactly as its authors' reference code (mt19937ar) defines it, seeding
   included. The sort experiment's keys are drawn from it with its seed, so they are the numbers the reference generator
   produces from that seed. */
#ifndef VX_RANDOM_H
#define VX_RANDOM_H

#include <stddef.h>
#include <stdint.h>

enum
{
	VX_MT19937_WORDS = 624
};

typedef struct vx_mt19937
{
	uint32_t mt[VX_MT19937_WORDS];
	size_t index; /* the next word of mt to temper; VX_MT19937_WORDS means the block must be regenerated */
} vx_mt19937;

void vx_mt19937_seed(vx_mt19937* g, uint32_t seed);
uint32_t vx_mt19937_next(vx_mt19937* g);

#endif
