/* base_tests.c: the base over dd.h - arenas fixed and growable, text cut to fit - and the build's name. */
#include "vx_suites.h"

#include "vx_base.h"
#include "vx_platform.h"

#include <string.h>

/* A fixed arena hands out aligned pieces of its block, refuses what does not fit, and gives space back on restore. */
static void arena_fixed(dd_test* t)
{
	uint8_t storage[256];
	dd_arena fixed;
	dd_arena_init(&fixed, dd_slice_u8_make(storage, sizeof storage));
	const dd_arena_mark mark = dd_arena_save(&fixed);
	const void* piece = dd_arena_alloc(&fixed, 10, 64);
	DD_EXPECT(t, piece != NULL && ((uintptr_t)piece & 63) == 0);
	DD_EXPECT(t, dd_arena_alloc(&fixed, 300, 1) == NULL && fixed.failed);
	dd_arena_restore(&fixed, mark);
	DD_EXPECT(t, !fixed.failed && dd_arena_alloc(&fixed, 200, 1) != NULL);
}

/* A growable arena takes a chunk of its own for an array larger than its chunk size, zeroed, and gives it back. */
static void arena_growable(dd_test* t)
{
	dd_arena grown;
	dd_arena_init_growable(&grown, t->alloc, 1024);
	const dd_slice_u32 keys = vx_arena_u32(&grown, 100000);
	DD_EXPECT(t, keys.p != NULL && keys.len == 100000 && keys.p[99999] == 0);
	dd_arena_free(&grown);
}

/* Text built into a storage is cut to fit, and stays terminated. */
static void text_cut(dd_test* t)
{
	uint8_t text_storage[4];
	vx_string_buf text = vx_string_buf_make(dd_slice_u8_make(text_storage, sizeof text_storage));
	vx_string_buf_add(&text, (dd_string)DD_STR("abcdef"));
	DD_EXPECT(t, text.truncated);
	DD_EXPECT(t, text_storage[3] == 0);
	DD_EXPECT_STR(t, "abc", vx_string_buf_text(&text));
	DD_EXPECT(t, memcmp(text_storage, "abc", 3) == 0);
}

/* The build names its architecture: the harness's first line says what it measured. */
static void arch_named(dd_test* t)
{
	DD_EXPECT(t, vx_build_arch_name().len != 0);
}

static const dd_test_case cases[] = {
	{"arena_fixed", arena_fixed},
	{"arena_growable", arena_growable},
	{"text_cut", text_cut},
	{"arch_named", arch_named},
};

const dd_test_suite vx_base_suite = {"base", cases, sizeof cases / sizeof cases[0]};
