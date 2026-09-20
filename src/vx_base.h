/* vx_base.h: what every vector-experiments file uses beyond dd.h (dd's docs/c.md, "A library's base"): stopping on a
   broken invariant, the checked accessors over dd.h's u32 views and slices, an arena's array of keys, and text built
   into a caller's storage. The trap is in vx_base.c; the allocator the arenas take chunks from is vx_alloc.c's. */
#ifndef VX_BASE_H
#define VX_BASE_H

#include "dd.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* A broken invariant: a bug, never malformed input. Reports what failed and where, then aborts. */
_Noreturn void vx_trap(const char* what, const char* file, int line);

#define VX_CHECK(condition) ((condition) ? (void)0 : vx_trap(#condition, __FILE__, __LINE__))

/* [off, off + len) of s. */
static inline dd_slice_u32 vx_slice_u32_sub(dd_slice_u32 s, size_t off, size_t len)
{
	VX_CHECK(off <= s.len && len <= s.len - off);
	return dd_slice_u32_make(s.p != NULL ? s.p + off : NULL, len);
}

/* Copies all of src to the start of dst, which must be large enough. They may overlap. */
static inline void vx_slice_u32_copy(dd_slice_u32 dst, dd_view_u32 src)
{
	size_t bytes = 0;
	VX_CHECK(src.len <= dst.len);
	VX_CHECK(dd_mul_size(src.len, sizeof(uint32_t), &bytes));
	if (bytes != 0)
	{
		memmove(dst.p, src.p, bytes);
	}
}

static inline bool vx_view_u32_equal(dd_view_u32 a, dd_view_u32 b)
{
	if (a.len != b.len)
	{
		return false;
	}
	for (size_t i = 0; i < a.len; ++i)
	{
		if (a.p[i] != b.p[i])
		{
			return false;
		}
	}
	return true;
}

/* An arena's array of count keys, zeroed; empty, with the arena's failed set, when refused. It lives as long as the
   arena's memory. */
static inline dd_slice_u32 vx_arena_u32(dd_arena* a, size_t count)
{
	uint32_t* const p = (uint32_t*)dd_arena_array(a, count, sizeof(uint32_t), _Alignof(uint32_t));
	return dd_slice_u32_make(p, p != NULL ? count : 0);
}

/* Text built into a caller's storage. What does not fit is cut, and `truncated` says so. p[len] is always 0, so the
   text can be handed to the system as it is. */
typedef struct vx_string_buf
{
	uint8_t* p;
	size_t len;
	size_t cap; /* the most text it holds: the storage's size less the terminator */
	bool truncated;
} vx_string_buf;

static inline vx_string_buf vx_string_buf_make(dd_slice_u8 storage)
{
	vx_string_buf b;
	b.p = storage.len != 0 ? storage.p : NULL; /* no room even for the terminator: nothing is ever written */
	b.len = 0;
	b.cap = storage.len != 0 ? storage.len - 1 : 0;
	b.truncated = false;
	if (b.p != NULL)
	{
		b.p[0] = 0;
	}
	return b;
}

static inline void vx_string_buf_add(vx_string_buf* b, dd_string s)
{
	size_t take = s.len;
	if (take > b->cap - b->len)
	{
		take = b->cap - b->len;
		b->truncated = true;
	}
	if (take != 0)
	{
		memcpy(b->p + b->len, s.p, take);
	}
	b->len += take;
	if (b->p != NULL)
	{
		b->p[b->len] = 0;
	}
}

static inline void vx_string_buf_add_u64(vx_string_buf* b, uint64_t value)
{
	uint8_t digits[20];
	size_t n = 0;
	do
	{
		digits[sizeof digits - 1 - n] = (uint8_t)('0' + value % 10);
		value /= 10;
		++n;
	} while (value != 0);
	vx_string_buf_add(b, dd_string_make(digits + sizeof digits - n, n));
}

/* The text so far; it lives as long as the storage and changes with the next add. */
static inline dd_string vx_string_buf_text(const vx_string_buf* b)
{
	return dd_string_make(b->p, b->len);
}

#endif
