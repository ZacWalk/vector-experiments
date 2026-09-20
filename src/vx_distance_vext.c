/* vx_distance_vext.c: the portable SIMD kernel, written with GCC and Clang vector extensions, which lower it to SSE, AVX
   or NEON from the one source, and the compiler's contestant group that lists it. Fenced: vector_size is a compiler
   extension, and MSVC has none, so CMake builds this file for GCC and Clang and vx_contestants_novext.c for MSVC. The
   file holds the timing loop too. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_contestants.h"
#include "vx_measure.h"

#include <stddef.h>
#include <string.h>

typedef uint8_t vx_u8x16 __attribute__((vector_size(16)));
typedef uint16_t vx_u16x8 __attribute__((vector_size(16)));

enum
{
	VX_VEXT_LANES = 16,
	VX_VEXT_CHUNKS = VX_VECTOR_BYTES / VX_VEXT_LANES
};

uint64_t vx_distance_vext(const vx_vector64* a, const vx_vector64* b)
{
	const vx_u16x8 low_bytes = {0x00FF, 0x00FF, 0x00FF, 0x00FF, 0x00FF, 0x00FF, 0x00FF, 0x00FF};
	vx_u16x8 acc = {0, 0, 0, 0, 0, 0, 0, 0};

	for (size_t chunk = 0; chunk < VX_VEXT_CHUNKS; ++chunk)
	{
		vx_u8x16 va;
		vx_u8x16 vb;
		memcpy(&va, a->h + chunk * VX_VEXT_LANES, VX_VEXT_LANES);
		memcpy(&vb, b->h + chunk * VX_VEXT_LANES, VX_VEXT_LANES);

		/* Per-byte absolute difference of unsigned lanes, using only operators the vector extensions guarantee: a > b
		   yields a 0x00/0xFF mask. */
		const vx_u8x16 ab = va - vb;
		const vx_u8x16 ba = vb - va;
		const vx_u8x16 mask = (vx_u8x16)(va > vb);
		const vx_u8x16 diff = (ab & mask) | (ba & ~mask);

		/* Widen and accumulate: reinterpret 16 bytes as 8 x u16, then add the low and high byte of each pair. The most a
		   lane holds after four chunks is 4 * 510, below 2^16. */
		const vx_u16x8 pairs = (vx_u16x8)diff;
		acc += (pairs & low_bytes) + (pairs >> 8);
	}

	uint64_t sum = 0;
	for (size_t i = 0; i < 8; ++i)
	{
		sum += acc[i];
	}
	return sum;
}

static void vext_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_vext(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_vext(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, vext_loop, in);
}

static const vx_distance_contestant compiler_distance[] = {
	{DD_STR("vector-ext"), VX_ISA_NONE, vx_distance_vext, vx_bench_distance_vext, vx_distance_scalar},
};

vx_contestant_group vx_contestants_compiler(void)
{
	vx_contestant_group g = {
		{compiler_distance, sizeof compiler_distance / sizeof compiler_distance[0]},
		{NULL, 0},
		{NULL, 0},
	};
	return g;
}
