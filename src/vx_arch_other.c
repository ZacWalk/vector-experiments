/* vx_arch_other.c: an architecture the benchmark has no SIMD kernels for: no features, no contestants of its own, and
   the build's name. Fenced: the name is the compiler's target. CMake lists this file wherever the architecture is
   neither x86 nor ARM64. */
#include "vx_contestants.h"
#include "vx_platform.h"

#include <stdbool.h>

vx_cpu_features vx_cpu_detect(void)
{
	vx_cpu_features f = {false, false, false, false, false, false};
	return f;
}

dd_string vx_build_arch_name(void)
{
#if defined(__arm__) || defined(_M_ARM)
	return (dd_string)DD_STR("ARM");
#else
	return (dd_string)DD_STR("unknown");
#endif
}

vx_contestant_group vx_contestants_arch(void)
{
	vx_contestant_group g = {{NULL, 0}, {NULL, 0}, {NULL, 0}};
	return g;
}
