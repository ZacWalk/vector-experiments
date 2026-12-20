/* vx_console_stdio.c: the console behind vx_platform.h's vx_console_write, through the C library's streams. Fenced:
   dd's docs/c.md keeps <stdio.h> to snprintf and the trap elsewhere, and the harness's tables are its one output. CMake
   lists this file on every platform. */
#include "vx_platform.h"

#include <stdio.h>

void vx_console_write(vx_console stream, dd_string text)
{
	FILE* out = stdout;
	switch (stream)
	{
	case VX_CONSOLE_OUT: out = stdout; break;
	case VX_CONSOLE_ERR: out = stderr; break;
	}
	if (text.len != 0)
	{
		(void)fwrite(text.p, 1, text.len, out); /* a console that refuses output has nowhere to report it */
	}
	(void)fflush(out);
}
