/* vx_distance.h: the sum of absolute differences between two 64-byte vectors, in the styles the benchmark compares. The
   kernels are in the .c files named for them, each with its own timing loop to allow inlining. The ones
   that use intrinsics or compiler extensions are fenced, and CMake compiles each SIMD file for its instruction set. */
#ifndef VX_DISTANCE_H
#define VX_DISTANCE_H

#include "dd.h"

#include <stdint.h>

enum
{
	VX_VECTOR_BYTES = 64
};

/* A 64-byte vector. Its alignment comes from the arena that holds it (the SIMD loads need 32 or 64 bytes): allocate with
   dd_arena_alloc(a, sizeof(vx_vector64), VX_VECTOR_BYTES). The _Alignas(16) is what the compiler may assume without the
   arena's help, and it lets the auto-vectoriser use aligned loads. */
typedef struct vx_vector64
{
	_Alignas(16) uint8_t h[VX_VECTOR_BYTES];
} vx_vector64;
_Static_assert(sizeof(vx_vector64) == VX_VECTOR_BYTES, "a vector is exactly its bytes");

/* The two vectors a timing loop measures, pointed to by the caller. */
typedef struct vx_distance_inputs
{
	const vx_vector64* a;
	const vx_vector64* b;
} vx_distance_inputs;

/* A kernel, and the timing loop that has it compiled in: nanoseconds per call over the inputs. */
typedef uint64_t vx_distance_fn(const vx_vector64* a, const vx_vector64* b);
typedef double vx_distance_bench_fn(uint64_t budget_ns, const vx_distance_inputs* in);

/* The 64 bytes of text as a vector; text must be 64 bytes long. */
vx_vector64 vx_make_hash(dd_string text);

/* Aborts unless both vectors are where the SIMD loads need them to be (64-byte aligned). The harness calls it before
   the first row runs on them, and each timing function calls it before its loop. */
void vx_distance_check_inputs(const vx_distance_inputs* in);

/* The kernels. Only the files a build compiles define theirs (CMakeLists.txt), and only vx_contestants_*.c and
   vx_arch_*.c name them. */
vx_distance_fn vx_distance_scalar;  /* fenced: no auto-vectorisation; the plain-C definition the tests hold all to */
vx_distance_fn vx_distance_autovec; /* the scalar loop, auto-vectorised */
vx_distance_fn vx_distance_vext;    /* fenced: GCC and Clang only */
vx_distance_fn vx_distance_sse2;    /* fenced: x86 */
vx_distance_fn vx_distance_avx2;    /* fenced: x86 */
vx_distance_fn vx_distance_avx512;  /* fenced: x86 */
vx_distance_fn vx_distance_neon;    /* fenced: ARM64 */

vx_distance_bench_fn vx_bench_distance_scalar;
vx_distance_bench_fn vx_bench_distance_autovec;
vx_distance_bench_fn vx_bench_distance_vext;
vx_distance_bench_fn vx_bench_distance_sse2;
vx_distance_bench_fn vx_bench_distance_avx2;
vx_distance_bench_fn vx_bench_distance_avx512;
vx_distance_bench_fn vx_bench_distance_neon;

#endif
