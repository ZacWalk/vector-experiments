/* vx_arch_x86.h: whether the AVX-512 kernel may run, from the CPUID leaf 7 EBX bits, AVX2 and the operating system's
   saving of the ZMM state. A pure function, so the tests check it on any machine; vx_arch_x86.c calls it. */
#ifndef VX_ARCH_X86_H
#define VX_ARCH_X86_H

#include <stdbool.h>
#include <stdint.h>

static inline bool vx_x86_has_avx512(uint32_t leaf7_ebx, bool avx2, bool zmm_enabled)
{
	const uint32_t avx512f = UINT32_C(1) << 16;
	const uint32_t avx512dq = UINT32_C(1) << 17;
	const uint32_t avx512bw = UINT32_C(1) << 30;
	const uint32_t avx512vl = UINT32_C(1) << 31;
	/* MSVC's reduction can use an EVEX 256-bit extract (DQ and VL) in addition to the SAD's F and BW. */
	const uint32_t required = avx512f | avx512dq | avx512bw | avx512vl;
	return avx2 && zmm_enabled && (leaf7_ebx & required) == required;
}

#endif
