/* vx_sort_network.h: the eight-lane sorting networks of the merge sorts, as tables. The plain-C twin (vx_sorting.c)
   and the AVX2 kernel (vx_sort_avx2.c) apply the same stages, so both read these. A stage compares lane r with lane
   partner[r]; lane r keeps the smaller key where its keep mask is all ones, and the larger where it is zero. sort8
   applies six stages in order. merge16 applies the last three of them to each half of a bitonic sixteen, after its
   second register is reversed. */
#ifndef VX_SORT_NETWORK_H
#define VX_SORT_NETWORK_H

#include <stdint.h>

/* The partners of the stages at distance 1, 2 and 4, and the reversal that makes two ascending runs bitonic. */
static const uint32_t vx_net8_partner1[8] = {1, 0, 3, 2, 5, 4, 7, 6};
static const uint32_t vx_net8_partner2[8] = {2, 3, 0, 1, 6, 7, 4, 5};
static const uint32_t vx_net8_partner4[8] = {4, 5, 6, 7, 0, 1, 2, 3};
static const uint32_t vx_net8_reverse[8] = {7, 6, 5, 4, 3, 2, 1, 0};

/* The keep masks of sort8's six stages, in order. Its last three stages, with keep4, keep5 and keep6, are merge16's. */
static const uint32_t vx_net8_keep1[8] = {UINT32_MAX, 0, 0, UINT32_MAX, UINT32_MAX, 0, 0, UINT32_MAX};
static const uint32_t vx_net8_keep2[8] = {UINT32_MAX, UINT32_MAX, 0, 0, 0, 0, UINT32_MAX, UINT32_MAX};
static const uint32_t vx_net8_keep3[8] = {UINT32_MAX, 0, UINT32_MAX, 0, 0, UINT32_MAX, 0, UINT32_MAX};
static const uint32_t vx_net8_keep4[8] = {UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, 0, 0, 0, 0};
static const uint32_t vx_net8_keep5[8] = {UINT32_MAX, UINT32_MAX, 0, 0, UINT32_MAX, UINT32_MAX, 0, 0};
static const uint32_t vx_net8_keep6[8] = {UINT32_MAX, 0, UINT32_MAX, 0, UINT32_MAX, 0, UINT32_MAX, 0};

#endif
