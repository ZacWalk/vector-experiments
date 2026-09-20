/* vx_platform_posix.c: the POSIX calls behind vx_platform.h, for Linux and macOS. Fenced: the clock is CLOCK_MONOTONIC,
   the host's architecture comes from uname, and the ARM CRC feature from getauxval on Linux and sysctl on macOS. CMake
   lists this file wherever the build is not Windows. The feature-test macro comes before every include, the file's own
   header included, as POSIX requires. */
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#else
#define _POSIX_C_SOURCE 200809L
#endif

#include "vx_platform.h"

#include "vx_base.h"

#include <stdint.h>
#include <sys/utsname.h>
#include <time.h>

#if defined(__linux__)
#include <sys/auxv.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif

uint64_t vx_now_ns(void)
{
	struct timespec ts;
	VX_CHECK(clock_gettime(CLOCK_MONOTONIC, &ts) == 0);
	return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

dd_string vx_host_arch_name(dd_slice_u8 storage)
{
	struct utsname u;
	if (uname(&u) != 0)
	{
		return vx_build_arch_name();
	}
	vx_string_buf text = vx_string_buf_make(storage);
	vx_string_buf_add(&text, dd_string_cstr(u.machine));
	return vx_string_buf_text(&text);
}

bool vx_os_arm_crc32(void)
{
#if (defined(__aarch64__) || defined(__arm64__)) && defined(__APPLE__)
	int value = 0; /* the interface's types, converted at once */
	size_t size = sizeof value;
	if (sysctlbyname("hw.optional.armv8_crc32", &value, &size, NULL, 0) != 0)
	{
		return false;
	}
	return value != 0;
#elif defined(__aarch64__) && defined(__linux__)
	/* HWCAP_CRC32, from <asm/hwcap.h>, which older C libraries lack. */
	static const uint64_t hwcap_crc32 = UINT64_C(1) << 7;
	const uint64_t hwcap = (uint64_t)getauxval(AT_HWCAP);
	return (hwcap & hwcap_crc32) != 0;
#else
	return false;
#endif
}
