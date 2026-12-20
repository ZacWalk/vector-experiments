/* barrier_gnu/vx_barrier.h: the barrier a timing loop runs each iteration, for GCC and Clang. Fenced: an empty asm with a
   memory clobber is their extension. CMake puts this folder on the include path for every compiler but MSVC, which
   takes barrier_msvc; the barrier must be inline in each loop, so it is a header, not a .c file. */
#ifndef VX_BARRIER_H
#define VX_BARRIER_H

/* No memory access may be moved across the barrier, so a loop-invariant load of the kernel's inputs cannot be hoisted
   out of the loop. The loop's own values stay in registers across it. */
static inline void vx_clobber_memory(void)
{
	__asm__ __volatile__("" : : : "memory");
}

#endif
