/* vx_contestants.h: the rows the harness times and the tests check, in three groups by where they come from. The
   portable group is plain C and in every build (vx_contestants.c); the compiler's group is what its extensions add
   (vx_distance_vext.c for GCC and Clang, vx_contestants_novext.c for MSVC); the architecture's group is its SIMD and
   hardware kernels (vx_arch_x86.c, vx_arch_arm64.c or vx_arch_other.c). CMake compiles one file of each kind, so no row
   is chosen by the preprocessor. Each SIMD row names its plain-C twin, the kernel the tests hold it to. */
#ifndef VX_CONTESTANTS_H
#define VX_CONTESTANTS_H

#include "dd.h"
#include "vx_crc32c.h"
#include "vx_distance.h"
#include "vx_platform.h"
#include "vx_sorting.h"

#include <stddef.h>

/* kernel is called once for the correctness check; bench is the timing loop, which has the same kernel compiled into
   it. twin is NULL for a row that is itself plain C. */
typedef struct vx_distance_contestant
{
	dd_string name;
	vx_isa isa;
	vx_distance_fn* kernel;
	vx_distance_bench_fn* bench;
	vx_distance_fn* twin;
} vx_distance_contestant;

typedef struct vx_distance_contestants
{
	const vx_distance_contestant* p;
	size_t len;
} vx_distance_contestants;

typedef struct vx_crc_contestant
{
	dd_string name;
	vx_isa isa;
	vx_crc_fn* kernel;
	vx_crc_bench_fn* bench;
	vx_crc_fn* twin;
} vx_crc_contestant;

typedef struct vx_crc_contestants
{
	const vx_crc_contestant* p;
	size_t len;
} vx_crc_contestants;

/* Where a sort's row goes in its table: the groups list them by origin, and the table keeps the order it always had. */
typedef enum vx_sort_row
{
	VX_SORT_ROW_QSORT,
	VX_SORT_ROW_RADIX,
	VX_SORT_ROW_BITONIC,
	VX_SORT_ROW_BITONIC_AVX2,
	VX_SORT_ROW_KMERGE,
	VX_SORT_ROW_MERGE_AVX2
} vx_sort_row;

typedef struct vx_sort_contestant
{
	dd_string name;
	vx_sort_row row;
	vx_isa isa;
	vx_sort_fn* sort;
	vx_sort_bench_fn* bench;
	vx_sort_fn* twin;
} vx_sort_contestant;

typedef struct vx_sort_contestants
{
	const vx_sort_contestant* p;
	size_t len;
} vx_sort_contestants;

/* One group's rows, in its static tables. An empty list has p NULL. */
typedef struct vx_contestant_group
{
	vx_distance_contestants distance;
	vx_crc_contestants crc;
	vx_sort_contestants sort;
} vx_contestant_group;

vx_contestant_group vx_contestants_portable(void);
vx_contestant_group vx_contestants_compiler(void);
vx_contestant_group vx_contestants_arch(void);

enum
{
	VX_CONTESTANT_GROUPS = 3
};

/* The three groups, portable first, then the compiler's, then the architecture's: the order of the distance and CRC
   tables. */
typedef struct vx_contestants
{
	vx_contestant_group group[VX_CONTESTANT_GROUPS];
} vx_contestants;

vx_contestants vx_contestants_all(void);

#endif
