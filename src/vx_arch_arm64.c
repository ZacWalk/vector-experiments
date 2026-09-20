/* vx_arch_arm64.c: what ARM64 adds to vx_platform.h and vx_contestants.h: NEON, which AArch64 always has, the CRC
   extension as the operating system reports it, the build's name, and the NEON and ARM CRC contestants. CMake lists
   this file on ARM64 alone. */
#include "vx_contestants.h"
#include "vx_platform.h"

#include <stdbool.h>

vx_cpu_features vx_cpu_detect(void)
{
	vx_cpu_features f = {false, false, false, false, false, false};
	f.neon = true; /* mandatory on AArch64 */
	f.arm_crc = vx_os_arm_crc32();
	return f;
}

dd_string vx_build_arch_name(void)
{
	return (dd_string)DD_STR("ARM64");
}

static const vx_distance_contestant arm64_distance[] = {
	{DD_STR("NEON"), VX_ISA_NEON, vx_distance_neon, vx_bench_distance_neon, vx_distance_scalar},
};

static const vx_crc_contestant arm64_crc[] = {
	{DD_STR("ARM"), VX_ISA_ARM_CRC, vx_crc32c_arm, vx_bench_crc32c_arm, vx_crc32c_table},
};

vx_contestant_group vx_contestants_arch(void)
{
	vx_contestant_group g = {
		{arm64_distance, sizeof arm64_distance / sizeof arm64_distance[0]},
		{arm64_crc, sizeof arm64_crc / sizeof arm64_crc[0]},
		{NULL, 0},
	};
	return g;
}
