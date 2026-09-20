/* barrier_msvc/vx_barrier.h: the barrier a timing loop runs each iteration, for MSVC. Fenced: _ReadWriteBarrier is
   MSVC's. CMake puts this folder on the include path for MSVC builds, and barrier_gnu for every other compiler; the
   barrier must be inline in each loop, so it is a header, not a .c file. */
#ifndef VX_BARRIER_H
#define VX_BARRIER_H

#include <intrin.h>

/* No memory access may be moved across the barrier, so a loop-invariant load of the kernel's inputs cannot be hoisted
   out of the loop. The loop's own values stay in registers across it. */
static inline void vx_clobber_memory(void)
{
	_ReadWriteBarrier();
}

#endif
