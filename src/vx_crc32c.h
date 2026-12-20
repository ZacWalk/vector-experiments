/* vx_crc32c.h: CRC-32C (the Castagnoli, iSCSI polynomial) in three styles: a slice-by-4 table, the x86 SSE4.2 instruction
   and the AArch64 CRC instruction. The table is the plain-C twin of both hardware kernels, which are fenced in their own
   files, each with its timing loop. */
#ifndef VX_CRC32C_H
#define VX_CRC32C_H

#include "dd.h"

#include <stdint.h>

/* The customary initial value; the caller complements the result, as the harness does. */
static const uint32_t vx_crc32c_initial = UINT32_C(0xFFFFFFFF);

/* A kernel: crc carried on over data. And the timing loop that has it compiled in: nanoseconds per call over data,
   from vx_crc32c_initial. */
typedef uint32_t vx_crc_fn(uint32_t crc, dd_view_u8 data);
typedef double vx_crc_bench_fn(uint64_t budget_ns, dd_view_u8 data);

/* Fills the table the slice-by-4 kernel reads. Call once before the first vx_crc32c_table. */
void vx_crc32c_init(void);

vx_crc_fn vx_crc32c_table; /* the scalar baseline */
vx_crc_fn vx_crc32c_sse42; /* fenced: x86 */
vx_crc_fn vx_crc32c_arm;   /* fenced: ARM64 */

vx_crc_bench_fn vx_bench_crc32c_table;
vx_crc_bench_fn vx_bench_crc32c_sse42;
vx_crc_bench_fn vx_bench_crc32c_arm;

#endif
