/* vx_tests_main.c: the test program. Runs the suites the command line names (all when it names none), headless, on
   dd_test.h; every test takes its memory from its own tally. */
#include "vx_suites.h"

int main(int argc, char** argv)
{
	static const dd_test_suite* const suites[] = {
		&vx_base_suite, &vx_harness_suite, &vx_distance_suite, &vx_crc_suite, &vx_sort_suite,
	};
	return dd_test_main(argc, argv, suites, sizeof suites / sizeof suites[0]);
}

/* The crash handlers, which need the system's headers. */
#define DD_TEST_MAIN 1
#include "dd_test.h"
