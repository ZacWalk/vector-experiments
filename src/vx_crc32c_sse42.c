/* vx_crc32c_sse42.c: the x86 hardware CRC-32C, _mm_crc32_*. Fenced for its intrinsics; CMake builds it on x86 alone,
   compiled for SSE4.2, so the kernel inlines into its timing loop, which the file holds too. The chain is strictly
   serial, so the 64-bit step (eight bytes a time) halves the number of steps; it exists on x64 only. Its twin is
   vx_crc32c_table. */
#include "vx_crc32c.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <stddef.h>
#include <string.h>

#include <nmmintrin.h>

uint32_t vx_crc32c_sse42(uint32_t crc, dd_view_u8 data)
{
	if (data.len == 0)
	{
		return crc; /* an empty view's pointer may be null, and no arithmetic is done on it */
	}
	/* Each bound depends on the length alone, so a loop that repeats the call can hoist it. The loops walk a pointer: an
	   index would cost a copy and an indexed load per step. */
	const uint8_t* p = data.p;
	const uint8_t* const end = data.p + data.len;
#if defined(_M_X64) || defined(__x86_64__)
	const uint8_t* const words_end = data.p + (data.len & ~(size_t)7);
	uint64_t crc64 = crc;
	for (; p != words_end; p += sizeof(uint64_t))
	{
		uint64_t word;
		memcpy(&word, p, sizeof word);
		crc64 = _mm_crc32_u64(crc64, word);
	}
	crc = (uint32_t)crc64;

	/* After the 8-byte loop, bit 2 of the length says whether one 4-byte step is left. */
	if ((data.len & 4) != 0)
	{
		uint32_t word;
		memcpy(&word, p, sizeof word);
		crc = _mm_crc32_u32(crc, word);
		p += sizeof(uint32_t);
	}
#else
	const uint8_t* const words_end = data.p + (data.len & ~(size_t)3);
	for (; p != words_end; p += sizeof(uint32_t))
	{
		uint32_t word;
		memcpy(&word, p, sizeof word);
		crc = _mm_crc32_u32(crc, word);
	}
#endif

	for (; p < end; ++p)
	{
		crc = _mm_crc32_u8(crc, *p);
	}
	return crc;
}

static void sse42_loop(const void* ctx, uint64_t ops)
{
	const dd_view_u8 data = *(const dd_view_u8*)ctx;
	uint32_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_crc32c_sse42(vx_crc32c_initial, data);
	}
	vx_keep_u64(sink);
}

double vx_bench_crc32c_sse42(uint64_t budget_ns, dd_view_u8 data)
{
	return vx_measure(budget_ns, sse42_loop, &data);
}
