/* vx_sorting.h: the sorts the sort experiment compares. Each sorts uint32 keys in place, ascending. The baseline is the C
   library's qsort, fenced in vx_sort_libc.c. The three integer-sort architectures are in plain C here, and their AVX2
   kernels are fenced in vx_sort_avx2.c, each held to its plain-C twin. Each sort has a timing loop in the file that
   defines it, without indirect dispatch inside the loop. */
#ifndef VX_SORTING_H
#define VX_SORTING_H

#include "dd.h"

#include <stdint.h>

/* A sort of a in place. scratch holds at least as many keys as a, for the sorts that need it. */
typedef void vx_sort_fn(dd_slice_u32 a, dd_slice_u32 scratch);

/* What a sort's timing loop runs over: each op copies master into work, then sorts work. work and scratch are as long
   as master, which is not empty. */
typedef struct vx_sort_inputs
{
	dd_view_u32 master;
	dd_slice_u32 work;
	dd_slice_u32 scratch;
} vx_sort_inputs;

/* Nanoseconds per op of a sort over the inputs. */
typedef double vx_sort_bench_fn(uint64_t budget_ns, const vx_sort_inputs* in);

/* The baseline: the C library's qsort. Fenced. */
vx_sort_fn vx_sort_qsort;
/* VMCRS: byte-wise LSD radix sort. */
vx_sort_fn vx_sort_radix;
/* JIT-SN: a bitonic sorting network, scalar; the twin of vx_sort_bitonic_avx2. */
vx_sort_fn vx_sort_bitonic;
/* RP-KWM: K sorted runs, then a k-way merge that scans the run heads. */
vx_sort_fn vx_sort_kmerge;
/* JIT-SN, AVX2: the bitonic network above, comparing eight lanes at a time. Fenced. */
vx_sort_fn vx_sort_bitonic_avx2;
/* RP-KWM, AVX2: a bottom-up SIMD merge sort. Fenced. */
vx_sort_fn vx_sort_merge_avx2;
/* The plain-C twin of vx_sort_merge_avx2: the same algorithm, lane by lane. */
vx_sort_fn vx_sort_merge_scalar;

/* Introsort on keys: quicksort, heapsort past a depth limit, insertion sort for short runs. Used where a sort is needed
   and the C library has no inlinable one: k-way merge's runs, and the fallbacks. */
void vx_sort_introsort(dd_slice_u32 a);
/* Heapsort, the introsort's fallback at its depth limit. Exported so the tests reach it on any input. */
void vx_sort_heapsort(dd_slice_u32 a);

/* Aborts unless the inputs are what vx_sort_inputs says. Called once per measurement. */
void vx_sort_check_inputs(const vx_sort_inputs* in);

vx_sort_bench_fn vx_bench_sort_qsort;
vx_sort_bench_fn vx_bench_sort_radix;
vx_sort_bench_fn vx_bench_sort_bitonic;
vx_sort_bench_fn vx_bench_sort_kmerge;
vx_sort_bench_fn vx_bench_sort_bitonic_avx2;
vx_sort_bench_fn vx_bench_sort_merge_avx2;

#endif
