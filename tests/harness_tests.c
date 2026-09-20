/* harness_tests.c: what the harness reads and draws - the budget from the command line and the generator whose keys the
   sort experiment sorts - and the measurement's calibration, on a clock the test scripts. */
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

/* A clock the measurement tests script: a loop call advances it by the time the test gives that call, and the calls are
   kept for the test to read. */
enum
{
	VX_FAKE_CALLS = 64
};

typedef struct fake_clock
{
	uint64_t now_ns;
	size_t calls;
	uint64_t ops[VX_FAKE_CALLS];
	uint64_t elapsed_ns[VX_FAKE_CALLS];
} fake_clock;

static fake_clock fake;

static uint64_t fake_now(void)
{
	return fake.now_ns;
}

static void fake_call(uint64_t ops, uint64_t elapsed_ns)
{
	if (fake.calls < VX_FAKE_CALLS)
	{
		fake.ops[fake.calls] = ops;
		fake.elapsed_ns[fake.calls] = elapsed_ns;
	}
	++fake.calls;
	fake.now_ns += elapsed_ns;
}

/* Each op takes 10 to 14 ns, by the call's place in the run, so the batches differ. */
static void loop_varying(const void* ctx, uint64_t ops)
{
	(void)ctx;
	fake_call(ops, ops * (UINT64_C(10) + (uint64_t)(fake.calls % 5)));
}

/* The clock ticks once per call, however many ops the call runs. */
static void loop_quantised(const void* ctx, uint64_t ops)
{
	(void)ctx;
	fake_call(ops, UINT64_C(1));
}

static void loop_stopped(const void* ctx, uint64_t ops)
{
	(void)ctx;
	fake_call(ops, 0);
}

/* The result is the fastest of five batches: the calibration's last call and the four after it, at one count. */
static void measure_fastest_batch(dd_test* t)
{
	fake = (fake_clock){0};
	const double ns_per_op = vx_measure_on_clock(5000, loop_varying, NULL, fake_now);
	if (!DD_EXPECT(t, fake.calls >= 5 && fake.calls <= VX_FAKE_CALLS))
	{
		return;
	}
	const size_t first = fake.calls - 5;
	uint64_t fastest = UINT64_MAX;
	for (size_t i = first; i < fake.calls; ++i)
	{
		DD_EXPECT_EQ_U64(t, fake.ops[first], fake.ops[i]);
		const uint64_t per_op = fake.elapsed_ns[i] / fake.ops[i];
		if (per_op < fastest)
		{
			fastest = per_op;
		}
	}
	DD_EXPECT_NEAR(t, (double)fastest, ns_per_op, 0.0);
}

/* A quantised clock cannot grow the count more than 64x in one calibration step: the first step is capped at 64 ops,
   where the 1.1x estimate would ask for 1100. */
static void measure_quantised_clock(dd_test* t)
{
	fake = (fake_clock){0};
	(void)vx_measure_on_clock(5000, loop_quantised, NULL, fake_now);
	if (!DD_EXPECT(t, fake.calls >= 5 && fake.calls <= VX_FAKE_CALLS))
	{
		return;
	}
	DD_EXPECT_EQ_U64(t, 64, fake.ops[1]);
	for (size_t i = 1; i < fake.calls; ++i)
	{
		DD_EXPECT(t, fake.ops[i] <= UINT64_C(64) * fake.ops[i - 1]);
	}
}

/* A clock that never moves: the calibration doubles the count up to its cap of 2^40 ops, and the result is 0. */
static void measure_stopped_clock(dd_test* t)
{
	fake = (fake_clock){0};
	const double ns_per_op = vx_measure_on_clock(5000, loop_stopped, NULL, fake_now);
	if (!DD_EXPECT(t, fake.calls >= 1 && fake.calls <= VX_FAKE_CALLS))
	{
		return;
	}
	DD_EXPECT_EQ_U64(t, UINT64_C(1) << 40, fake.ops[fake.calls - 1]);
	DD_EXPECT_NEAR(t, 0.0, ns_per_op, 0.0);
}

static const dd_test_case cases[] = {
	{"budget_parse", budget_parse},
	{"avx512_dispatch", avx512_dispatch},
	{"mt19937", mt19937},
	{"measure_fastest_batch", measure_fastest_batch},
	{"measure_quantised_clock", measure_quantised_clock},
	{"measure_stopped_clock", measure_stopped_clock},
};

const dd_test_suite vx_harness_suite = {"harness", cases, sizeof cases / sizeof cases[0]};
