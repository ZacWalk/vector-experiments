/* harness_tests.c: what the harness reads and draws - the budget from the command line, and the generator whose keys
   the sort experiment sorts. */
#include "vx_suites.h"

#include "vx_arch_x86.h"
#include "vx_measure.h"
#include "vx_random.h"

static void budget_parse(dd_test* t)
{
	uint64_t ms = 0;
	DD_EXPECT(t, vx_budget_ms_from_text(dd_string_cstr("  +1"), 10000, &ms));
	DD_EXPECT_EQ_U64(t, 1, ms);
	DD_EXPECT(t, vx_budget_ms_from_text(dd_string_cstr("10000"), 10000, &ms));
	DD_EXPECT_EQ_U64(t, 10000, ms);

	static const char* const invalid[] = {"0", "-5", "12x", "", "+", "10001", "18446744073709551616"};
	for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i)
	{
		DD_EXPECT(t, !vx_budget_ms_from_text(dd_string_cstr(invalid[i]), 10000, &ms));
		DD_EXPECT_EQ_U64(t, 10000, ms);
	}
}

static void avx512_dispatch(dd_test* t)
{
	const uint32_t full = UINT32_C(0xC0030000);
	DD_EXPECT(t, vx_x86_has_avx512(full, true, true));
	DD_EXPECT(t, !vx_x86_has_avx512(full, false, true));
	DD_EXPECT(t, !vx_x86_has_avx512(full, true, false));

	static const uint32_t bits[] = {16, 17, 30, 31};
	for (size_t i = 0; i < sizeof bits / sizeof bits[0]; ++i)
	{
		DD_EXPECT(t, !vx_x86_has_avx512(full & ~(UINT32_C(1) << bits[i]), true, true));
	}
}

/* The reference generator's check values: the first output from its default seed, 5489, and the 10000th; then the sort
   experiment's seed, whose first two outputs are the first keys it sorts. */
static void mt19937(dd_test* t)
{
	vx_mt19937 g;
	vx_mt19937_seed(&g, 5489u);
	DD_EXPECT_EQ_U64(t, 3499211612u, vx_mt19937_next(&g));

	vx_mt19937_seed(&g, 5489u);
	uint32_t tenthousandth = 0;
	for (size_t i = 0; i < 10000; ++i)
	{
		tenthousandth = vx_mt19937_next(&g);
	}
	DD_EXPECT_EQ_U64(t, 4123659995u, tenthousandth);

	vx_mt19937_seed(&g, 0xC0FFEEu);
	DD_EXPECT_EQ_U64(t, 2460620404u, vx_mt19937_next(&g));
	DD_EXPECT_EQ_U64(t, 2359581913u, vx_mt19937_next(&g));
}

static const dd_test_case cases[] = {
	{"budget_parse", budget_parse},
	{"avx512_dispatch", avx512_dispatch},
	{"mt19937", mt19937},
};

const dd_test_suite vx_harness_suite = {"harness", cases, sizeof cases / sizeof cases[0]};
