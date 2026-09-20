# What the results show

The reference results, what each experiment shows, and a glossary. The [README](../README.md) says how to build and
run the benchmark; [design.md](design.md) describes dispatch, correctness checks and timing.

## Reference results

Release builds on a Ryzen 9 5900XT, the median of five runs. Lower times are better, and a ratio is the first row's
time over the row's, as the program prints it. These are examples: another machine, compiler or build gives other
times, and can give another order.

| Distance (64 bytes) | MSVC x64 (ns) | vs scalar | GCC 13 x64 (ns) | vs scalar |
| --- | ---: | ---: | ---: | ---: |
| scalar | 22.14 | 1.0× | 32.49 | 1.0× |
| autovec | 0.98 | 22.6× | 10.11 | 3.2× |
| vector-ext | - | - | 4.18 | 7.8× |
| SSE2 | 1.01 | 21.9× | 0.97 | 33.5× |
| AVX2 | 0.68 | 32.6× | 0.66 | 49.2× |

| CRC-32C (119 bytes) | MSVC x64 (ns) | vs table | GCC 13 x64 (ns) | vs table |
| --- | ---: | ---: | ---: | ---: |
| table | 74.86 | 1.0× | 65.97 | 1.0× |
| SSE4.2 | 6.00 | 12.5× | 6.14 | 10.7× |

| Sort (65,536 x uint32) | MSVC x64 (ms) | vs qsort | GCC 13 x64 (ms) | vs qsort |
| --- | ---: | ---: | ---: | ---: |
| qsort (C library) | 5.57 | 1.0× | 5.02 | 1.0× |
| radix (VMCRS) | 0.40 | 13.9× | 0.39 | 12.9× |
| bitonic (JIT-SN) | 10.11 | 0.55× | 7.68 | 0.65× |
| bitonic AVX2 (JIT-SN) | 1.59 | 3.5× | 0.60 | 8.4× |
| k-way merge (RP-KWM) | 3.91 | 1.4× | 3.36 | 1.5× |
| merge AVX2 (RP-KWM) | 0.81 | 6.9× | 0.77 | 6.5× |

## Distance and CRC-32C

- **`autovec` measures the vectoriser.** It is `vx_distance_scalar`'s loop with vectorisation left on, where the SIMD
  kernels name the SAD instruction outright (`_mm_sad_epu8`, `_mm256_sad_epu8`, `_mm512_sad_epu8`). With MSVC it
  matches the SSE2 row (0.98 against 1.01 ns); with GCC it takes about ten times as long (10.11 against 0.97 ns). A
  vectoriser widens a loop, but cannot be relied on to find the one instruction that makes the kernel fast: that is
  the case for explicit SIMD.
- **`vector-ext`** is 7.8× scalar on GCC, and about four times slower than SSE2 (4.18 against 0.97 ns). Vector
  extensions guarantee operators but no SAD, so `vx_distance_vext` builds the absolute difference from two subtractions
  and a compare mask, then adds the bytes in pairs into 16-bit lanes. MSVC has no vector extensions, so it builds no
  `vector-ext` row.
- **The CRC is a serial chain**: each step takes the CRC the step before returned, so the steps cannot overlap, and
  the fewer there are, the sooner it ends. The hardware CRCs take eight bytes a step on 64-bit targets
  (`_mm_crc32_u64`, `__crc32cd`), half the steps four bytes would take. SSE4.2 is 12.5× the table on MSVC and 10.7×
  on GCC.
- **Two shapes are kept for the compilers' sake**, and the code says why:
  - The absolute difference is taken in `int32_t`, not around the cast: a cast on the whole `?:` is pushed into its
    arms, which hides the abs from the vectoriser, and it then keeps 32-bit lanes.
  - `vx_crc32c_sse42` takes each bound from the length alone, so a loop that repeats the call can hoist it, and walks
    a pointer: an index would cost a copy and an indexed load per step.

## Sorting

- **Radix (VMCRS)** is the fastest, about 13× `qsort`: it makes no comparisons. Its four byte histograms do not depend
  on the keys' order, so one read pass builds all four, and four stable scatter passes sort the keys: five passes over
  the keys where a count and a scatter for each byte would take eight.
- **The bitonic network (JIT-SN)** does O(N log² N) compare-exchanges where a comparison sort does O(N log N), so in
  plain C it is about 0.6× `qsort`. Its compare-exchanges depend on N alone, never on the keys, so
  `vx_sort_bitonic_avx2` runs the same network eight lanes at a time, with `_mm256_min_epu32`, `_mm256_max_epu32`,
  lane permutes and blends: 3.5× `qsort` on MSVC and 8.4× on GCC, 6.4× and 12.8× the plain-C network.
- **The k-way merge (RP-KWM)** sorts 16 runs with `vx_sort_introsort`, as the C library has no sort the compiler can
  inline, then takes each output key from a scan of the 16 run heads, a serial chain of compares: 1.4× `qsort` on MSVC
  and 1.5× on GCC.
- **The AVX2 merge sort (RP-KWM)**, `vx_sort_merge_avx2`, sorts blocks of eight keys in a register, then merges runs
  two ways, bottom-up, eight keys a step through a bitonic merge of sixteen; `vx_sort_merge_scalar` is its plain-C
  twin. It does O(N log N) work, less than the network, and runs 6.9× `qsort` on MSVC and 6.5× on GCC: ahead of the
  AVX2 network on MSVC (0.81 against 1.59 ms), behind it on GCC (0.77 against 0.60 ms).

## The baseline is qsort

The sort table's baseline is the C library's `qsort`. Its algorithm is the C library's, so it can differ between
systems, and every ratio against it with it. It calls `compare_u32` through a function pointer for every comparison.
Every sort's time includes the copy that restores the input, `master` into `work`, the same for every row.

The timing loops call their kernels by name, never through a pointer, and each loop is in its kernel's file, so the
compiler can inline the kernel, and a call it keeps is direct. `qsort` is a call into the C library. GCC keeps a call
to `vx_distance_scalar`: the function-level attribute that keeps it scalar prevents inlining.

## Glossary

- **SIMD**: Single Instruction, Multiple Data - one instruction on several values packed in a wide register.
- **SAD**: the sum of absolute differences, the distance kernel. `_mm_sad_epu8` sums the absolute differences of 16
  byte lanes into two 64-bit totals; NEON's `vabdq_u8` takes the differences, which `vx_distance_neon` then widens and
  adds.
- **Auto-vectorisation**: the compiler turning a scalar loop into SIMD by itself; the `autovec` row measures it.
- **Vector extensions**: GCC's and Clang's `__attribute__((vector_size(N)))` types - explicit SIMD in portable source,
  with operators such as `a - b` on whole vectors, which the compiler lowers to SSE, AVX or NEON. MSVC has none.
- **SSE, SSE2**: Streaming SIMD Extensions, x86 SIMD on 128-bit XMM registers, sixteen 8-bit lanes. Every x64 CPU
  has SSE2.
- **SSE4.2**: the x86 set that holds the CRC-32C instruction, `_mm_crc32_*`.
- **AVX2**: Advanced Vector Extensions 2, integer SIMD on 256-bit YMM registers, twice SSE2's lanes.
- **AVX-512**: 512-bit ZMM registers and masked operations, in subsets such as F, BW, DQ and VL. A reduction such as
  `_mm512_reduce_add_epi64` expands into several instructions, and MSVC's may use DQ and VL beside the SAD's F and BW,
  so `vx_x86_has_avx512` asks for all four.
- **NEON**: Arm's SIMD on 128-bit registers, as `uint8x16_t` and the like; every AArch64 CPU has it.
- **CRC-32C**: the cyclic redundancy check with the Castagnoli polynomial. x86 (`_mm_crc32_*`) and AArch64
  (`__crc32c*`) have instructions for it.

## Where this lives

- **Timing**: `vx_measure` in [src/vx_measure.c](../src/vx_measure.c), whose calibration is `vx_measure_on_clock` in
  [src/vx_measure.h](../src/vx_measure.h); `vx_keep_u64` in [src/vx_measure.c](../src/vx_measure.c);
  `vx_clobber_memory` in [src/barrier_gnu/vx_barrier.h](../src/barrier_gnu/vx_barrier.h) and
  [src/barrier_msvc/vx_barrier.h](../src/barrier_msvc/vx_barrier.h).
- **The tables**: the inputs, the expected answers, `order_rows` and `print_table` in [src/main.c](../src/main.c).
- **The rows**: [src/vx_contestants.c](../src/vx_contestants.c), [src/vx_distance_vext.c](../src/vx_distance_vext.c),
  [src/vx_arch_x86.c](../src/vx_arch_x86.c) and [src/vx_arch_arm64.c](../src/vx_arch_arm64.c); `vx_cpu_has` in
  [src/vx_platform.c](../src/vx_platform.c), `vx_x86_has_avx512` in [src/vx_arch_x86.h](../src/vx_arch_x86.h).
- **Distance**: `vx_distance_scalar` in [src/vx_distance_scalar.c](../src/vx_distance_scalar.c),
  `vx_distance_autovec` in [src/vx_distance.c](../src/vx_distance.c), and the SIMD kernels in
  [src/vx_distance_sse2.c](../src/vx_distance_sse2.c), [src/vx_distance_avx2.c](../src/vx_distance_avx2.c),
  [src/vx_distance_avx512.c](../src/vx_distance_avx512.c) and [src/vx_distance_neon.c](../src/vx_distance_neon.c).
- **CRC-32C**: `vx_crc32c_table` in [src/vx_crc32c.c](../src/vx_crc32c.c), `vx_crc32c_sse42` in
  [src/vx_crc32c_sse42.c](../src/vx_crc32c_sse42.c), `vx_crc32c_arm` in [src/vx_crc32c_arm.c](../src/vx_crc32c_arm.c).
- **Sorts**: `vx_sort_qsort` and `compare_u32` in [src/vx_sort_libc.c](../src/vx_sort_libc.c); `vx_sort_radix`,
  `vx_sort_bitonic`, `vx_sort_kmerge`, `vx_sort_merge_scalar` and `vx_sort_introsort` in
  [src/vx_sorting.c](../src/vx_sorting.c); `vx_sort_bitonic_avx2` and `vx_sort_merge_avx2` in
  [src/vx_sort_avx2.c](../src/vx_sort_avx2.c), whose eight-lane networks read the tables in
  [src/vx_sort_network.h](../src/vx_sort_network.h).
- **The checks**: [tests/distance_tests.c](../tests/distance_tests.c), [tests/crc_tests.c](../tests/crc_tests.c) and
  [tests/sort_tests.c](../tests/sort_tests.c).
