/* vx_alloc.h: the application's allocator (dd's docs/c.md, "Applications in C"): the program's one door to the heap.
   Every arena the harness makes is growable over it; the tests use their own tally instead. */
#ifndef VX_ALLOC_H
#define VX_ALLOC_H

#include "dd.h"

/* An allocator over the C runtime's malloc and free, static, valid for the whole run. */
const dd_allocator* vx_heap(void);

#endif
