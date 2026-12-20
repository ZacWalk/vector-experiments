/* vx_suites.h: the test suites, one per file, which vx_tests_main.c hands to dd_test_main. */
#ifndef VX_SUITES_H
#define VX_SUITES_H

#include "dd_test.h"

extern const dd_test_suite vx_base_suite;     /* base_tests.c */
extern const dd_test_suite vx_harness_suite;  /* harness_tests.c */
extern const dd_test_suite vx_distance_suite; /* distance_tests.c */
extern const dd_test_suite vx_crc_suite;      /* crc_tests.c */
extern const dd_test_suite vx_sort_suite;     /* sort_tests.c */

#endif
