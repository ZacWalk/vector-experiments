/* crc_tests.c: the CRC-32C kernels. The table is held to the check value and to a bit-at-a-time reference; every
   hardware contestant to the table, its twin. Inputs cover every length up to VX_TEST_CRC_MAX at four starting
   offsets, from a non-initial CRC, so every loop and every head and tail of each kernel runs. A kernel the CPU lacks is
   skipped, and the skip is noted. */
#include "vx_suites.h"

#include "vx_contestants.h"
#include "vx_random.h"

#include <stdio.h>

enum
{
	VX_TEST_CRC_MAX = 137,
	VX_TEST_CRC_OFFSETS = 4
};

/* Bit at a time, straight from the polynomial. */
static uint32_t reference_crc32c(uint32_t crc, dd_view_u8 data)
{
	for (size_t i = 0; i < data.len; ++i)
	{
		crc ^= data.p[i];
		for (size_t bit = 0; bit < 8; ++bit)
		{
			crc = (crc >> 1) ^ (UINT32_C(0x82F63B78) & (0u - (crc & 1u)));
		}
	}
	return crc;
}

typedef struct vx_crc_buffer
{
	uint8_t bytes[VX_TEST_CRC_MAX + 8];
} vx_crc_buffer;

static vx_crc_buffer crc_buffer(void)
{
	vx_crc_buffer buf;
	vx_mt19937 g;
	vx_mt19937_seed(&g, 0xC2Cu);
	for (size_t i = 0; i < sizeof buf.bytes; ++i)
	{
		buf.bytes[i] = (uint8_t)vx_mt19937_next(&g);
	}
	return buf;
}

/* The inputs on which fn and want disagree. */
static size_t crc_mismatches(vx_crc_fn* fn, vx_crc_fn* want, const vx_crc_buffer* buf)
{
	size_t bad = 0;
	vx_mt19937 g;
	vx_mt19937_seed(&g, 0xC2C0u);
	for (size_t off = 0; off < VX_TEST_CRC_OFFSETS; ++off)
	{
		for (size_t len = 0; len <= VX_TEST_CRC_MAX; ++len)
		{
			const uint32_t start = vx_mt19937_next(&g);
			const dd_view_u8 data = dd_view_u8_make(buf->bytes + off, len);
			if (fn(start, data) != want(start, data))
			{
				++bad;
			}
		}
	}
	return bad;
}

/* The standard check value: CRC-32C of "123456789" is 0xE3069283, after the final complement. */
static void check_value(dd_test* t)
{
	vx_crc32c_init();
	const uint32_t check = ~vx_crc32c_table(vx_crc32c_initial, dd_string_bytes((dd_string)DD_STR("123456789")));
	DD_EXPECT_EQ_U64(t, UINT32_C(0xE3069283), check);
}

static void table_reference(dd_test* t)
{
	vx_crc32c_init();
	const vx_crc_buffer buf = crc_buffer();
	DD_EXPECT_EQ_U64(t, 0, crc_mismatches(vx_crc32c_table, reference_crc32c, &buf));
}

/* Every contestant with a twin, in every group this build has, agrees with it on every input. */
static void contestants_match_twin(dd_test* t)
{
	vx_crc32c_init();
	const vx_crc_buffer buf = crc_buffer();
	const vx_cpu_features cpu = vx_cpu_detect();
	const vx_contestants all = vx_contestants_all();
	size_t checked = 0;
	for (size_t gi = 0; gi < VX_CONTESTANT_GROUPS; ++gi)
	{
		const vx_crc_contestants list = all.group[gi].crc;
		for (size_t c = 0; c < list.len; ++c)
		{
			const vx_crc_contestant* k = &list.p[c];
			char what[96];
			if (k->twin == NULL)
			{
				continue;
			}
			if (!vx_cpu_has(&cpu, k->isa))
			{
				(void)snprintf(what, sizeof what, "skipped %.*s CRC: this CPU does not have it", (int)k->name.len,
				               (const char*)k->name.p);
				dd_test_note(t, what);
				continue;
			}
			++checked;
			if (!DD_EXPECT_EQ_U64(t, 0, crc_mismatches(k->kernel, k->twin, &buf)))
			{
				(void)snprintf(what, sizeof what, "%.*s CRC disagrees with its twin", (int)k->name.len,
				               (const char*)k->name.p);
				dd_test_note(t, what);
			}
		}
	}
	if (checked == 0)
	{
		dd_test_skip(t, "no hardware CRC in this build or on this CPU");
	}
}

static const dd_test_case cases[] = {
	{"check_value", check_value},
	{"table_reference", table_reference},
	{"contestants_match_twin", contestants_match_twin},
};

const dd_test_suite vx_crc_suite = {"crc", cases, sizeof cases / sizeof cases[0]};
