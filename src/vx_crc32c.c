/* vx_crc32c.c: the slice-by-4 table CRC-32C, the plain-C twin both hardware kernels are held to: its tables, filled
   once by vx_crc32c_init, the kernel and its timing loop. */
#include "vx_crc32c.h"

#include "vx_barrier.h"
#include "vx_measure.h"

#include <stddef.h>
#include <string.h>

/* The CRC-32C polynomial in reversed bit order. */
static const uint32_t crc32c_polynomial = UINT32_C(0x82f63b78);

/* Slice-by-4: table[k][b] is the CRC of byte b followed by k zero bytes. Filled by vx_crc32c_init. */
static uint32_t crc_table[4][256];

void vx_crc32c_init(void)
{
	for (uint32_t i = 0; i <= 0xFF; ++i)
	{
		uint32_t x = i;
		for (uint32_t j = 0; j < 8; ++j)
		{
			x = (x >> 1) ^ (crc32c_polynomial & (~(x & 1u) + 1u));
		}
		crc_table[0][i] = x;
	}

	for (uint32_t i = 0; i <= 0xFF; ++i)
	{
		uint32_t c = crc_table[0][i];
		for (uint32_t j = 1; j < 4; ++j)
		{
			c = crc_table[0][c & 0xFF] ^ (c >> 8);
			crc_table[j][i] = c;
		}
	}
}

static inline uint32_t table_crc(uint32_t crc, dd_view_u8 data)
{
	size_t i = 0;
	while (i < data.len && ((uintptr_t)(data.p + i) & 3u) != 0)
	{
		crc = crc_table[0][(crc ^ data.p[i]) & 0xFF] ^ (crc >> 8);
		++i;
	}

	while (i + sizeof(uint32_t) <= data.len)
	{
		uint32_t word;
		memcpy(&word, data.p + i, sizeof word);
		crc ^= word;
		crc = crc_table[3][crc & 0xFF] ^ crc_table[2][(crc >> 8) & 0xFF] ^ crc_table[1][(crc >> 16) & 0xFF] ^
		      crc_table[0][(crc >> 24) & 0xFF];
		i += sizeof(uint32_t);
	}

	for (; i < data.len; ++i)
	{
		crc = crc_table[0][(crc ^ data.p[i]) & 0xFF] ^ (crc >> 8);
	}
	return crc;
}

uint32_t vx_crc32c_table(uint32_t crc, dd_view_u8 data)
{
	return table_crc(crc, data);
}

static void table_loop(const void* ctx, uint64_t ops)
{
	const dd_view_u8 data = *(const dd_view_u8*)ctx;
	uint32_t sink = 0;
	for (uint64_t i = 0; i < ops; ++i)
	{
		vx_clobber_memory();
		sink += table_crc(vx_crc32c_initial, data);
	}
	vx_keep_u64(sink);
}

double vx_bench_crc32c_table(uint64_t budget_ns, dd_view_u8 data)
{
	return vx_measure(budget_ns, table_loop, &data);
}
