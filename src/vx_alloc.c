/* vx_alloc.c: the application's allocator over malloc and free, the only file that calls them (alloc-sites). */
#include "vx_alloc.h"

#include <stdlib.h>

/* malloc aligns for any object, which is at least the 8 bytes dd_allocator promises. */
static void* heap_alloc(void* ctx, size_t size)
{
	(void)ctx;
	return malloc(size != 0 ? size : 1);
}

static void heap_free(void* ctx, void* p, size_t size)
{
	(void)ctx;
	(void)size;
	free(p);
}

static const dd_allocator heap = {heap_alloc, heap_free, NULL};

const dd_allocator* vx_heap(void)
{
	return &heap;
}
