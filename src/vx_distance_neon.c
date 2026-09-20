/* vx_distance_neon.c: the AArch64 NEON kernel: per-byte absolute differences widened into 16-bit lane sums, then
   reduced. Fenced for its intrinsics; CMake builds it on ARM64 alone, where NEON is the baseline. The file holds the
   timing loop too, so the kernel inlines into it. */
#include "vx_distance.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <arm_neon.h>

uint64_t vx_distance_neon(const vx_vector64* a, const vx_vector64* b)
{
	/* Largest 16-bit lane after all four chunks: 4 * 2 * 255 = 2040. */
	const uint16x8_t s0 = vpaddlq_u8(vabdq_u8(vld1q_u8(a->h + 0), vld1q_u8(b->h + 0)));
	const uint16x8_t s1 = vpaddlq_u8(vabdq_u8(vld1q_u8(a->h + 16), vld1q_u8(b->h + 16)));
	const uint16x8_t s2 = vpaddlq_u8(vabdq_u8(vld1q_u8(a->h + 32), vld1q_u8(b->h + 32)));
	const uint16x8_t s3 = vpaddlq_u8(vabdq_u8(vld1q_u8(a->h + 48), vld1q_u8(b->h + 48)));
	const uint16x8_t sum = vaddq_u16(vaddq_u16(s0, s1), vaddq_u16(s2, s3));
	return (uint64_t)vaddlvq_u16(sum);
}

static void neon_loop(const void* ctx, uint64_t ops)
{
	const vx_distance_inputs* in = ctx;
	const vx_vector64* a = in->a;
	const vx_vector64* b = in->b;
	uint64_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_distance_neon(a, b);
	}
	vx_keep_u64(sink);
}

double vx_bench_distance_neon(uint64_t budget_ns, const vx_distance_inputs* in)
{
	vx_distance_check_inputs(in);
	return vx_measure(budget_ns, neon_loop, in);
}
