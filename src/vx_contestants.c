/* vx_contestants.c: the portable contestant group, plain C and in every build, and the three groups together. */
#include "vx_contestants.h"

static const vx_distance_contestant portable_distance[] = {
	{DD_STR("scalar"), VX_ISA_NONE, vx_distance_scalar, vx_bench_distance_scalar, NULL},
	{DD_STR("autovec"), VX_ISA_NONE, vx_distance_autovec, vx_bench_distance_autovec, vx_distance_scalar},
};

static const vx_crc_contestant portable_crc[] = {
	{DD_STR("table"), VX_ISA_NONE, vx_crc32c_table, vx_bench_crc32c_table, NULL},
};

/* The baseline is the C library's qsort, whatever its algorithm on this platform. */
static const vx_sort_contestant portable_sort[] = {
	{DD_STR("qsort (C library)"), VX_SORT_ROW_QSORT, VX_ISA_NONE, vx_sort_qsort, vx_bench_sort_qsort, NULL},
	{DD_STR("radix (VMCRS)"), VX_SORT_ROW_RADIX, VX_ISA_NONE, vx_sort_radix, vx_bench_sort_radix, NULL},
	{DD_STR("bitonic (JIT-SN)"), VX_SORT_ROW_BITONIC, VX_ISA_NONE, vx_sort_bitonic, vx_bench_sort_bitonic, NULL},
	{DD_STR("k-way merge (RP-KWM)"), VX_SORT_ROW_KMERGE, VX_ISA_NONE, vx_sort_kmerge, vx_bench_sort_kmerge, NULL},
};

vx_contestant_group vx_contestants_portable(void)
{
	vx_contestant_group g = {
		{portable_distance, sizeof portable_distance / sizeof portable_distance[0]},
		{portable_crc, sizeof portable_crc / sizeof portable_crc[0]},
		{portable_sort, sizeof portable_sort / sizeof portable_sort[0]},
	};
	return g;
}

vx_contestants vx_contestants_all(void)
{
	vx_contestants all;
	all.group[0] = vx_contestants_portable();
	all.group[1] = vx_contestants_compiler();
	all.group[2] = vx_contestants_arch();
	return all;
}
