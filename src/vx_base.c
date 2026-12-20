/* vx_base.c: the trap VX_CHECK stops the program through: a broken invariant reported, then the program aborted. */
#include "vx_base.h"

#include <stdio.h>
#include <stdlib.h>

_Noreturn void vx_trap(const char* what, const char* file, int line)
{
	(void)fprintf(stderr, "vx: check failed: %s at %s:%d\n", what, file, line);
	(void)fflush(stderr);
	abort();
}
