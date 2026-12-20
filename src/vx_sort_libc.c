/* vx_sort_libc.c: the baseline sort, the C library's qsort, and its timing loop. Fenced: dd's docs/c.md keeps
   <stdlib.h> to the application allocator, the trap and the tests, and qsort is the experiment's point of comparison,
   whatever its algorithm on this platform. CMake lists this file on every platform. */
#include "vx_sorting.h"

#include "vx_barrier.h"
#include "vx_base.h"
#include "vx_measure.h"

#include <stdlib.h>

static int compare_u32(const void* x, const void* y) /* int: qsort's interface */
{
	const uint32_t a = *(const uint32_t*)x;
	const uint32_t b = *(const uint32_t*)y;
	return (a > b) - (a < b);
}

void vx_sort_qsort(dd_slice_u32 a, dd_slice_u32 scratch)
{
	(void)scratch;
	if (a.len > 1)
	{
		qsort(a.p, a.len, sizeof(uint32_t), compare_u32);
	}
}

static void qsort_loop(const void* ctx, uint64_t ops)
{
	const vx_sort_inputs* in = ctx;
	const dd_view_u32 master = in->master;
	const dd_slice_u32 work = in->work;
	const dd_slice_u32 scratch = in->scratch;
	for (uint64_t i = 0; i < ops; ++i)
	{
		/* The copy that restores the unsorted input is charged to every contestant alike. */
		vx_slice_u32_copy(work, master);
		vx_clobber_memory();
		vx_sort_qsort(work, scratch);
		vx_keep_u64(work.p[0]);
	}
}

double vx_bench_sort_qsort(uint64_t budget_ns, const vx_sort_inputs* in)
{
	vx_sort_check_inputs(in);
	return vx_measure(budget_ns, qsort_loop, in);
}
