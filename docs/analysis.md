# What the results show

Why the [README's results](../README.md#results) come out as they do, and a
glossary.

## Distance and CRC-32C

- **MSVC finds `autovec`; GCC does not.** `autovec` is the `scalar` source with
  auto-vectorisation left enabled. MSVC's auto-vectoriser emits four `psadbw`
  instructions, the same ones the hand-written SSE2 kernel uses, and lands
  within 5% of it, for free. GCC at `-O3` transliterates the loop instead:
  unpack bytes to words to dwords (`punpcklbw`/`punpckldq`), compare, subtract,
  `pmaxsw`, accumulate — hundreds of instructions where one would do, and 10×
  slower than the intrinsics. That is the case for explicit SIMD:
  auto-vectorisation will widen a loop, but you cannot rely on it to
  *recognise* the specialised instruction that makes the kernel fast.
- **`vector-ext`** (8×) is much better than nothing but still 4× off the
  intrinsics, for the same reason: there is no portable way to spell "sum of
  absolute differences".
- **How you feed a hardware instruction matters.** The CRC chain is strictly
  serial — every step depends on the previous result — so the cost is the
  number of steps times the instruction's latency, and nothing overlaps.
  Consuming 8 bytes per step (`_mm_crc32_u64`) instead of 4 therefore nearly
  doubles throughput: the same kernel measures 13.4× on x86-64 but only 6.0× in
  a 32-bit build, where only the 4-byte form exists.

## Sorting

- **Radix (VMCRS)** is the fastest by a wide margin (~5×): no comparisons,
  byte-wise counting. The four byte histograms don't depend on element order,
  so one read pass builds them all, then four stable scatter passes finish the
  sort, touching memory 5 times instead of the naive 8. What's left is the
  random scatter, which an AVX-512 `vcompress` partition would attack.
- **Bitonic network (JIT-SN)**: *scalar*, it is ~2× slower than quicksort — a
  sorting network does O(N log²N) compare-exchanges against quicksort's
  O(N log N). But it is pure branchless min/max, so on **AVX2**
  `sort_bitonic_avx2` runs eight compare-exchanges per instruction
  (`vpminud`/`vpmaxud` + lane permutes) and flips to **3.2× faster** than
  quicksort, a ~6× jump over the scalar network.
- **K-way merge (RP-KWM)**: the *scalar* k-way merge is ~0.9×; the serial "scan
  K heads for the minimum" dominates. The SIMD answer is `sort_merge_avx2`, a
  bottom-up **vectorised merge sort**: an 8-wide in-register block sort, then a
  bitonic 2-way merge that moves 8 elements per step. Being O(N log N), it does
  less work than the bitonic network and is the fastest comparison sort here at
  **3.2–3.7×**. (The AVX-512 design's K-way register reduction is the `gather`
  variant of the same merge idea.)

## Glossary

- **SIMD** — *Single Instruction, Multiple Data*: one instruction applied to several data elements packed into a wide register.
- **SAD** — *Sum of Absolute Differences*: the distance kernel; `_mm_sad_epu8` / `vabdq_u8` compute it directly in hardware.
- **Auto-vectorisation** — the compiler turning a scalar loop into SIMD by itself at `-O2`/`-O3`. Free but limited: it rarely synthesises specialised instructions like SAD or CRC.
- **Vector extensions** — GCC/Clang `__attribute__((vector_size(N)))` types: portable, explicit SIMD. Write `a - b` on whole vectors and the compiler emits SSE/AVX or NEON. Not supported by MSVC.
- **SSE / SSE2** — *Streaming SIMD Extensions*: x86 SIMD on 128-bit XMM registers (sixteen 8-bit lanes). SSE2 is baseline on all x64 CPUs.
- **AVX2** — *Advanced Vector Extensions 2*: 256-bit YMM registers, doubling integer SIMD throughput over SSE.
- **AVX-512** — 512-bit ZMM registers plus richer mask and reduction instructions (e.g. `_mm512_reduce_add_epi64`).
- **NEON** — Arm's SIMD instruction set on 128-bit Q-registers (e.g. `uint8x16_t`). Mandatory on AArch64; roughly ARM's SSE2.
- **CRC32C** — Cyclic Redundancy Check with the Castagnoli (iSCSI) polynomial. x86 (`_mm_crc32_*`) and ARM64 (`__crc32c*`) both have hardware instructions for it.
