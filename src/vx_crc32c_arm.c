/* vx_crc32c_arm.c: the AArch64 hardware CRC-32C, __crc32cd, __crc32cw and __crc32cb. Fenced for its intrinsics; CMake
   builds it on ARM64 alone, compiled with the CRC extension where the compiler needs telling (GCC and Clang off Apple).
   Nothing here runs unless the operating system reports the instructions. As on x86, the 64-bit step halves the number
   of steps in the serial chain. The file holds the timing loop too. Its twin is vx_crc32c_table. */
#include "vx_crc32c.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <stddef.h>
#include <string.h>

#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#else
#error "vx_crc32c_arm.c needs the ARM CRC extension: CMake compiles it with -march=armv8-a+crc"
#endif

uint32_t vx_crc32c_arm(uint32_t crc, dd_view_u8 data)
{
	size_t i = 0;
	while (i + sizeof(uint64_t) <= data.len)
	{
		uint64_t word;
		memcpy(&word, data.p + i, sizeof word);
		crc = __crc32cd(crc, word);
		i += sizeof(uint64_t);
	}

	while (i + sizeof(uint32_t) <= data.len)
	{
		uint32_t word;
		memcpy(&word, data.p + i, sizeof word);
		crc = __crc32cw(crc, word);
		i += sizeof(uint32_t);
	}

	for (; i < data.len; ++i)
	{
		crc = __crc32cb(crc, data.p[i]);
	}
	return crc;
}

static void arm_loop(const void* ctx, uint64_t ops)
{
	const dd_view_u8 data = *(const dd_view_u8*)ctx;
	uint32_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += vx_crc32c_arm(vx_crc32c_initial, data);
	}
	vx_keep_u64(sink);
}

double vx_bench_crc32c_arm(uint64_t budget_ns, dd_view_u8 data)
{
	return vx_measure(budget_ns, arm_loop, &data);
}
