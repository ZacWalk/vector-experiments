/* vx_platform_win.c: the Windows calls behind vx_platform.h. Fenced: the clock is QueryPerformanceCounter, the system's
   monotonic high-resolution counter; the host's architecture comes from IsWow64Process2 and the ARM CRC feature from
   IsProcessorFeaturePresent. CMake lists this file on Windows only. */
#include "vx_platform.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "vx_base.h"

static LARGE_INTEGER qpc_frequency; /* ticks per second, read once */

uint64_t vx_now_ns(void)
{
	LARGE_INTEGER now;
	if (qpc_frequency.QuadPart == 0)
	{
		VX_CHECK(QueryPerformanceFrequency(&qpc_frequency) != 0);
	}
	VX_CHECK(QueryPerformanceCounter(&now) != 0);
	const uint64_t ticks = (uint64_t)now.QuadPart;
	const uint64_t frequency = (uint64_t)qpc_frequency.QuadPart;
	/* Whole seconds first, so the product never overflows: the remainder is below one second's ticks. */
	return (ticks / frequency) * UINT64_C(1000000000) + (ticks % frequency) * UINT64_C(1000000000) / frequency;
}

dd_string vx_host_arch_name(dd_slice_u8 storage)
{
	(void)storage;
	USHORT process_machine = 0; /* the interface's type, converted at once */
	USHORT native_machine = 0;
	if (IsWow64Process2(GetCurrentProcess(), &process_machine, &native_machine) != 0)
	{
		const uint32_t machine = native_machine;
		switch (machine)
		{
		case IMAGE_FILE_MACHINE_I386: return (dd_string)DD_STR("x86");
		case IMAGE_FILE_MACHINE_AMD64: return (dd_string)DD_STR("x64");
		case IMAGE_FILE_MACHINE_ARMNT: return (dd_string)DD_STR("ARM");
		case IMAGE_FILE_MACHINE_ARM64: return (dd_string)DD_STR("ARM64");
		default: break;
		}
	}
	return vx_build_arch_name();
}

bool vx_os_arm_crc32(void)
{
#if defined(_M_ARM64)
	return IsProcessorFeaturePresent(PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE) != 0;
#else
	return false;
#endif
}
