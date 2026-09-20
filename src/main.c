/* main.c: the benchmark harness. Runs every contestant the build has and the CPU runs in the three experiments
   (distance, CRC-32C, sorting), checks each produces the correct answer, times it and prints Markdown tables contrasting
   the scalar baseline with the vector and hardware variants.

   An optional argument sets the measurement budget in milliseconds per row. Each row repeats its kernel in calibrated
   batches so the timer need not resolve individual operations. */
#include "vx_alloc.h"
#include "vx_base.h"
#include "vx_contestants.h"
#include "vx_measure.h"
#include "vx_platform.h"
#include "vx_random.h"

#include <stdio.h>

enum
{
	VX_DEFAULT_BUDGET_MS = 300,
	VX_MAX_BUDGET_MS = 10000,
	VX_SORT_N = 1 << 16,
	VX_MAX_ROWS = 8,
	VX_DISTANCE_EXPECTED = 1855,
	VX_LINE_BYTES = 256,
	VX_ARENA_CHUNK = 64 * 1024
};

static const uint32_t vx_crc_expected = UINT32_C(0x13F3111A); /* after the customary final complement */
static const double vx_ns_per_ms = 1000000.0;

/* One row of a table: a contestant's name, where it goes in its table, whether its answer was right, and its time per
   op. */
typedef struct vx_row
{
	dd_string name;
	size_t order;
	bool ok;
	double ns_per_op;
} vx_row;

typedef struct vx_row_list
{
	vx_row rows[VX_MAX_ROWS];
	size_t len;
} vx_row_list;

/* The application's state: one struct, static, holding what the run needs. Its buffers come from one arena, over the
   application's allocator. */
typedef struct vx_app
{
	vx_cpu_features cpu;
	vx_contestants contestants;
	dd_arena arena;
	vx_mt19937 rng;
	vx_row_list distance;
	vx_row_list crc;
	vx_row_list sort;
} vx_app;

static vx_app app;

/* A line snprintf formatted into a buffer of VX_LINE_BYTES, written to the stream; what did not fit is cut. */
static void emit_line(vx_console stream, const char* line, int written)
{
	if (written < 0)
	{
		return;
	}
	size_t len = (size_t)written;
	if (len >= VX_LINE_BYTES)
	{
		len = VX_LINE_BYTES - 1;
	}
	vx_console_write(stream, dd_string_make((const uint8_t*)line, len));
}

static void print_usage(vx_console stream)
{
	char line[VX_LINE_BYTES];
	emit_line(stream, line,
	          snprintf(line, sizeof line,
	                   "Usage: vector-experiments [budget-ms]\n"
	                   "       vector-experiments --help\n"
	                   "budget-ms: a whole number from 1 to %d (default %d) per row.\n",
	                   VX_MAX_BUDGET_MS, VX_DEFAULT_BUDGET_MS));
}

static void push_row(vx_row_list* list, dd_string name, size_t order, bool ok, double ns_per_op)
{
	VX_CHECK(list->len < VX_MAX_ROWS);
	vx_row* r = &list->rows[list->len];
	r->name = name;
	r->order = order;
	r->ok = ok;
	r->ns_per_op = ns_per_op;
	++list->len;
}

/* Puts the rows in table order. The groups list them by origin; a table keeps the order it always had. Stable. */
static void order_rows(vx_row_list* list)
{
	for (size_t i = 1; i < list->len; ++i)
	{
		const vx_row r = list->rows[i];
		size_t j = i;
		while (j > 0 && list->rows[j - 1].order > r.order)
		{
			list->rows[j] = list->rows[j - 1];
			--j;
		}
		list->rows[j] = r;
	}
}

/* One Markdown table per experiment. unit_ns scales raw nanoseconds into the unit that suits the kernel (ns for the
   tiny ones, ms for a whole sort); the speed-up column is relative to the first row, that experiment's baseline. */
static void print_table(const char* what, const char* unit, double unit_ns, const vx_row_list* list)
{
	if (list->len == 0)
	{
		return;
	}

	char line[VX_LINE_BYTES];
	const vx_row* first = &list->rows[0];
	const double base = first->ns_per_op;
	emit_line(VX_CONSOLE_OUT, line,
	          snprintf(line, sizeof line, "\n| %s | Result | %s | vs %.*s |\n", what, unit, (int)first->name.len,
	                   (const char*)first->name.p));
	emit_line(VX_CONSOLE_OUT, line, snprintf(line, sizeof line, "| --- | --- | ---: | ---: |\n"));
	for (size_t i = 0; i < list->len; ++i)
	{
		const vx_row* r = &list->rows[i];
		emit_line(VX_CONSOLE_OUT, line,
		          snprintf(line, sizeof line, "| %.*s | %s | %.2f | %.2fx |\n", (int)r->name.len,
		                   (const char*)r->name.p, r->ok ? "pass" : "fail", r->ns_per_op / unit_ns,
		                   r->ns_per_op > 0.0 ? base / r->ns_per_op : 0.0));
	}
}

static bool run_distance(const vx_distance_inputs* in, uint64_t budget_ns)
{
	/* Before any row runs: a misaligned vector would fault in a SIMD load, before a timing function could check it. */
	vx_distance_check_inputs(in);
	bool all_ok = true;
	for (size_t g = 0; g < VX_CONTESTANT_GROUPS; ++g)
	{
		const vx_distance_contestants list = app.contestants.group[g].distance;
		for (size_t t = 0; t < list.len; ++t)
		{
			const vx_distance_contestant* c = &list.p[t];
			if (!vx_cpu_has(&app.cpu, c->isa))
			{
				continue;
			}
			const bool ok = c->kernel(in->a, in->b) == VX_DISTANCE_EXPECTED;
			all_ok = all_ok && ok;
			push_row(&app.distance, c->name, app.distance.len, ok, c->bench(budget_ns, in));
		}
	}
	return all_ok;
}

static bool run_crc(dd_view_u8 data, uint64_t budget_ns)
{
	bool all_ok = true;
	for (size_t g = 0; g < VX_CONTESTANT_GROUPS; ++g)
	{
		const vx_crc_contestants list = app.contestants.group[g].crc;
		for (size_t t = 0; t < list.len; ++t)
		{
			const vx_crc_contestant* c = &list.p[t];
			if (!vx_cpu_has(&app.cpu, c->isa))
			{
				continue;
			}
			const bool ok = (uint32_t)~c->kernel(vx_crc32c_initial, data) == vx_crc_expected;
			all_ok = all_ok && ok;
			push_row(&app.crc, c->name, app.crc.len, ok, c->bench(budget_ns, data));
		}
	}
	return all_ok;
}

static bool run_sorts(const vx_sort_inputs* in, dd_view_u32 reference, uint64_t budget_ns)
{
	bool all_ok = true;
	for (size_t g = 0; g < VX_CONTESTANT_GROUPS; ++g)
	{
		const vx_sort_contestants list = app.contestants.group[g].sort;
		for (size_t t = 0; t < list.len; ++t)
		{
			const vx_sort_contestant* c = &list.p[t];
			if (!vx_cpu_has(&app.cpu, c->isa))
			{
				continue;
			}
			vx_slice_u32_copy(in->work, in->master);
			c->sort(in->work, in->scratch);
			const bool ok = vx_view_u32_equal(dd_slice_u32_view(in->work), reference);
			all_ok = all_ok && ok;
			push_row(&app.sort, c->name, (size_t)c->row, ok, c->bench(budget_ns, in));
		}
	}
	order_rows(&app.sort);
	return all_ok;
}

static int out_of_memory(void) /* int: main's result */
{
	vx_console_write(VX_CONSOLE_ERR, (dd_string)DD_STR("out of memory\n"));
	dd_arena_free(&app.arena);
	return 1;
}

int main(int argc, char** argv)
{
	uint64_t budget_ms = VX_DEFAULT_BUDGET_MS;
	if (argc > 2)
	{
		vx_console_write(VX_CONSOLE_ERR, (dd_string)DD_STR("Expected at most one argument.\n"));
		print_usage(VX_CONSOLE_ERR);
		return 2;
	}
	if (argc == 2)
	{
		const dd_string arg = dd_string_cstr(argv[1]);
		if (dd_string_eq(arg, (dd_string)DD_STR("--help")) || dd_string_eq(arg, (dd_string)DD_STR("-h")))
		{
			print_usage(VX_CONSOLE_OUT);
			return 0;
		}
		if (!vx_budget_ms_from_text(arg, VX_MAX_BUDGET_MS, &budget_ms))
		{
			vx_console_write(VX_CONSOLE_ERR, (dd_string)DD_STR("Invalid measurement budget.\n"));
			print_usage(VX_CONSOLE_ERR);
			return 2;
		}
	}
	const uint64_t budget_ns = budget_ms * UINT64_C(1000000);

	app.cpu = vx_cpu_detect();
	app.contestants = vx_contestants_all();
	vx_crc32c_init();
	dd_arena_init_growable(&app.arena, vx_heap(), VX_ARENA_CHUNK);
	vx_mt19937_seed(&app.rng, UINT32_C(0xC0FFEE));

	uint8_t host_storage[32];
	const dd_string host = vx_host_arch_name(dd_slice_u8_make(host_storage, sizeof host_storage));
	uint8_t line[128];
	vx_string_buf text = vx_string_buf_make(dd_slice_u8_make(line, sizeof line));
	vx_string_buf_add(&text, (dd_string)DD_STR("host="));
	vx_string_buf_add(&text, host);
	vx_string_buf_add(&text, (dd_string)DD_STR(" build="));
	vx_string_buf_add(&text, vx_build_arch_name());
	vx_string_buf_add(&text, (dd_string)DD_STR(" budget="));
	vx_string_buf_add_u64(&text, budget_ms);
	vx_string_buf_add(&text, (dd_string)DD_STR("ms per measurement\n"));
	vx_console_write(VX_CONSOLE_ERR, vx_string_buf_text(&text));

	bool all_passed = true;

	/* -- experiment 1: sum of absolute differences over two 64-byte vectors --- */
	vx_vector64* v1 = dd_arena_alloc(&app.arena, sizeof(vx_vector64), VX_VECTOR_BYTES);
	vx_vector64* v2 = dd_arena_alloc(&app.arena, sizeof(vx_vector64), VX_VECTOR_BYTES);
	if (v1 == NULL || v2 == NULL)
	{
		return out_of_memory();
	}
	*v1 = vx_make_hash((dd_string)DD_STR("bq0zgkfbNEhAzGQ2V2W0stbpqQyQ04zrF0TgxmVoJf9O5Wk65EghJBca378cCggd"));
	*v2 = vx_make_hash((dd_string)DD_STR("e0MiFoM5x53XfZrCCKuH1VovqgJatp2qTR6q9UZwHkhAszSnztPzTlhTHR2xiA41"));
	const vx_distance_inputs distance_in = {v1, v2};
	all_passed = run_distance(&distance_in, budget_ns) && all_passed;

	/* -- experiment 2: CRC-32C over a short buffer ---------------------------- */
	const dd_string crc_text = DD_STR("I believe in intuitions and inspirations. I sometimes feel that I am "
	                                  "right. I do not know that I am. -- Albert Einstein");
	const dd_view_u8 crc_data = dd_string_bytes(crc_text);
	all_passed = run_crc(crc_data, budget_ns) && all_passed;

	/* -- experiment 3: sorting 65,536 random 32-bit integers ------------------ */
	const dd_slice_u32 master = vx_arena_u32(&app.arena, VX_SORT_N);
	const dd_slice_u32 work = vx_arena_u32(&app.arena, VX_SORT_N);
	const dd_slice_u32 scratch = vx_arena_u32(&app.arena, VX_SORT_N);
	const dd_slice_u32 reference = vx_arena_u32(&app.arena, VX_SORT_N);
	if (app.arena.failed)
	{
		return out_of_memory();
	}
	for (size_t i = 0; i < master.len; ++i)
	{
		master.p[i] = vx_mt19937_next(&app.rng);
	}
	vx_slice_u32_copy(reference, dd_slice_u32_view(master));
	vx_sort_qsort(reference, scratch);
	const vx_sort_inputs sort_in = {dd_slice_u32_view(master), work, scratch};
	all_passed = run_sorts(&sort_in, dd_slice_u32_view(reference), budget_ns) && all_passed;

	char crc_title[48];
	(void)snprintf(crc_title, sizeof crc_title, "CRC-32C (%zu bytes)", crc_data.len);

	print_table("Distance (64 bytes)", "ns/call", 1.0, &app.distance);
	print_table(crc_title, "ns/call", 1.0, &app.crc);
	print_table("Sort (65,536 x uint32)", "ms/sort", vx_ns_per_ms, &app.sort);

	dd_arena_free(&app.arena);
	return all_passed ? 0 : 1;
}
