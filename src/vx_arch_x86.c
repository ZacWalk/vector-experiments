/* vx_arch_x86.c: what x86 adds to vx_platform.h and vx_contestants.h: the CPU's SIMD sets from CPUID and XGETBV, the
   build's name, and the SSE2, SSE4.2, AVX2 and AVX-512 contestants. Fenced: CPUID and XGETBV are compiler specific
   (<intrin.h> on MSVC and ddc, <cpuid.h> and inline assembly elsewhere), and the name is the compiler's target. CMake
   lists this file on x86, 32- and 64-bit, alone. */
#include "vx_arch_x86.h"
#include "vx_contestants.h"
#include "vx_platform.h"

#include <stdbool.h>
#include <stdint.h>

#if defined(_MSC_VER) || defined(__ddc__)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

static void cpuid_leaf(uint32_t leaf, uint32_t subleaf, uint32_t regs[4])
{
#if defined(_MSC_VER) || defined(__ddc__)
	int r[4]; /* the intrinsic's interface */
	__cpuidex(r, (int)leaf, (int)subleaf);
	regs[0] = (uint32_t)r[0];
	regs[1] = (uint32_t)r[1];
	regs[2] = (uint32_t)r[2];
	regs[3] = (uint32_t)r[3];
#else
	__cpuid_count(leaf, subleaf, regs[0], regs[1], regs[2], regs[3]);
#endif
}

/* XCR0: the register state the operating system saves and restores. */
static uint64_t xcr0(void)
{
#if defined(_MSC_VER) || defined(__ddc__)
	return (uint64_t)_xgetbv(0);
#else
	uint32_t lo = 0;
	uint32_t hi = 0;
	__asm__ __volatile__("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
	return ((uint64_t)hi << 32) | lo;
#endif
}

vx_cpu_features vx_cpu_detect(void)
{
	vx_cpu_features out = {false, false, false, false, false, false};
	uint32_t r[4] = {0, 0, 0, 0};
	cpuid_leaf(1, 0, r);
	out.sse2 = ((r[3] >> 26) & 1u) != 0;
	out.sse42 = ((r[2] >> 20) & 1u) != 0;
	const bool osxsave = ((r[2] >> 27) & 1u) != 0;
	const bool avx = ((r[2] >> 28) & 1u) != 0;

	bool ymm_enabled = false;
	bool zmm_enabled = false;
	if (osxsave)
	{
		const uint64_t state = xcr0();
		ymm_enabled = (state & 0x6u) == 0x6u;   /* XMM and YMM state saved by the OS */
		zmm_enabled = (state & 0xE6u) == 0xE6u; /* plus opmask, ZMM upper halves and the upper ZMM registers */
	}

	uint32_t max_leaf[4] = {0, 0, 0, 0};
	cpuid_leaf(0, 0, max_leaf);
	uint32_t r7[4] = {0, 0, 0, 0};
	if (max_leaf[0] >= 7)
	{
		cpuid_leaf(7, 0, r7);
	}

	const bool cpu_avx2 = ((r7[1] >> 5) & 1u) != 0;

	out.avx2 = avx && ymm_enabled && cpu_avx2;
	out.avx512 = vx_x86_has_avx512(r7[1], out.avx2, zmm_enabled);
	return out;
}

dd_string vx_build_arch_name(void)
{
#if defined(_M_X64) || defined(__x86_64__)
	return (dd_string)DD_STR("x64");
#else
	return (dd_string)DD_STR("x86");
#endif
}

static const vx_distance_contestant x86_distance[] = {
	{DD_STR("SSE2"), VX_ISA_SSE2, vx_distance_sse2, vx_bench_distance_sse2, vx_distance_scalar},
	{DD_STR("AVX2"), VX_ISA_AVX2, vx_distance_avx2, vx_bench_distance_avx2, vx_distance_scalar},
	{DD_STR("AVX512"), VX_ISA_AVX512, vx_distance_avx512, vx_bench_distance_avx512, vx_distance_scalar},
};

static const vx_crc_contestant x86_crc[] = {
	{DD_STR("SSE4.2"), VX_ISA_SSE42, vx_crc32c_sse42, vx_bench_crc32c_sse42, vx_crc32c_table},
};

static const vx_sort_contestant x86_sort[] = {
	{DD_STR("bitonic AVX2 (JIT-SN)"), VX_SORT_ROW_BITONIC_AVX2, VX_ISA_AVX2, vx_sort_bitonic_avx2,
     vx_bench_sort_bitonic_avx2, vx_sort_bitonic},
	{DD_STR("merge AVX2 (RP-KWM)"), VX_SORT_ROW_MERGE_AVX2, VX_ISA_AVX2, vx_sort_merge_avx2, vx_bench_sort_merge_avx2,
     vx_sort_merge_scalar},
};

vx_contestant_group vx_contestants_arch(void)
{
	vx_contestant_group g = {
		{x86_distance, sizeof x86_distance / sizeof x86_distance[0]},
		{x86_crc, sizeof x86_crc / sizeof x86_crc[0]},
		{x86_sort, sizeof x86_sort / sizeof x86_sort[0]},
	};
	return g;
}
