/* vx_platform.c: the part of vx_platform.h that is the same everywhere. */
#include "vx_platform.h"

bool vx_cpu_has(const vx_cpu_features* cpu, vx_isa isa)
{
	switch (isa)
	{
	case VX_ISA_NONE: return true;
	case VX_ISA_SSE2: return cpu->sse2;
	case VX_ISA_SSE42: return cpu->sse42;
	case VX_ISA_AVX2: return cpu->avx2;
	case VX_ISA_AVX512: return cpu->avx512;
	case VX_ISA_NEON: return cpu->neon;
	case VX_ISA_ARM_CRC: return cpu->arm_crc;
	}
	return false;
}
