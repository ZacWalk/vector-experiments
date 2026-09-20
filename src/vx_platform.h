/* vx_platform.h: what the benchmark asks of the machine it runs on - the SIMD sets its CPU has, its architecture's name,
   a monotonic clock and the console. Each is fenced in the file CMake chooses for the build: the CPU probe and the
   build's name in vx_arch_x86.c, vx_arch_arm64.c or vx_arch_other.c; the operating system's calls in vx_platform_win.c
   or vx_platform_posix.c; the console in vx_console_stdio.c. */
#ifndef VX_PLATFORM_H
#define VX_PLATFORM_H

#include "dd.h"

#include <stdbool.h>
#include <stdint.h>

/* The instruction sets the benchmark's contestants need. */
typedef enum vx_isa
{
	VX_ISA_NONE,
	VX_ISA_SSE2,
	VX_ISA_SSE42,
	VX_ISA_AVX2,
	VX_ISA_AVX512, /* AVX2 and AVX-512 F, BW, DQ and VL */
	VX_ISA_NEON,
	VX_ISA_ARM_CRC
} vx_isa;

typedef struct vx_cpu_features
{
	bool sse2;
	bool sse42;
	bool avx2;
	bool avx512;
	bool neon;
	bool arm_crc;
} vx_cpu_features;

/* The features this CPU and operating system run. In the architecture's file. */
vx_cpu_features vx_cpu_detect(void);
bool vx_cpu_has(const vx_cpu_features* cpu, vx_isa isa);

/* The architecture this build targets, as static text. In the architecture's file. */
dd_string vx_build_arch_name(void);
/* The host's architecture as the operating system names it, written into storage, or the build's when it says none.
   The text lives as long as storage. */
dd_string vx_host_arch_name(dd_slice_u8 storage);

/* Nanoseconds on a monotonic clock. */
uint64_t vx_now_ns(void);

/* Whether the operating system reports the ARM CRC32 instructions. False on every other architecture. */
bool vx_os_arm_crc32(void);

/* Where the harness writes: its tables (a wrong answer is a row that reads fail) and --help to the output; the host
   line and its errors - bad arguments, no memory - to the errors. */
typedef enum vx_console
{
	VX_CONSOLE_OUT,
	VX_CONSOLE_ERR
} vx_console;

/* Writes text, as it is, to the stream. */
void vx_console_write(vx_console stream, dd_string text);

#endif
