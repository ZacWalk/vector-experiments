/* vx_contestants_novext.c: the compiler's contestant group for a compiler without vector extensions (MSVC): empty. CMake
   builds it in place of vx_distance_vext.c. */
#include "vx_contestants.h"

vx_contestant_group vx_contestants_compiler(void)
{
	vx_contestant_group g = {{NULL, 0}, {NULL, 0}, {NULL, 0}};
	return g;
}
