# SIMD optimisation and performance

[![CI](https://github.com/ZacWalk/vector-experiments/actions/workflows/ci.yml/badge.svg)](https://github.com/ZacWalk/vector-experiments/actions/workflows/ci.yml)

A benchmark that contrasts a **scalar baseline with vectorised
implementations** of two kernels — sum of absolute differences over 64-byte
vectors (**distance**) and **CRC-32C** — to show what SIMD actually buys you,
plus `std::sort` against three integer-sort architectures. Cross-platform CMake;
builds with **MSVC, GCC and Clang** on **x86-64 and ARM64**.
[docs/analysis.md](docs/analysis.md) explains the results and has a glossary.

## Results

Nanoseconds per call on a Ryzen 9 5900XT (median of three runs; lower is
better). Numbers vary by CPU, compiler and run, but the ordering is stable.

| Distance (64 bytes) | MSVC x64 | vs scalar | GCC 13 x64 | vs scalar |
| ------------------- | -------: | --------: | ---------: | --------: |
| scalar     | 19.99 |  1.0× | 30.13 |  1.0× |
| autovec    |  0.95 | 20.9× |  9.58 |  3.1× |
| vector-ext |     — |    —  |  3.79 |  8.0× |
| SSE2       |  0.91 | 21.9× |  0.91 | 33.1× |
| AVX2       |  0.59 | 33.9× |  0.60 | 50.4× |

| CRC-32C (119 bytes) | MSVC x64 | vs table | GCC 13 x64 | vs table |
| ------------------- | -------: | -------: | ---------: | -------: |
| table  | 66.88 |  1.0× | 61.26 |  1.0× |
| SSE4.2 |  4.98 | 13.4× |  4.76 | 12.9× |

- **`scalar`** — plain byte loop, auto-vectorisation **disabled** (the baseline).
- **`autovec`** — the *same loop* with auto-vectorisation enabled.
- **`vector-ext`** — portable SIMD via GCC/Clang vector extensions; one source → SSE/AVX **and** NEON (absent on MSVC).
- **`SSE2` / `AVX2` / `AVX512` / `NEON`** — hand-written intrinsics, chosen at runtime per CPU.
- **crc32 `table` vs `SSE4.2` / `ARM`** — software table vs the hardware CRC instruction.

`AVX512` and `NEON` rows appear only on a capable CPU / architecture. ARM (NEON,
`vector-ext`, ARM-CRC) is built and run in CI on Linux-arm64 and macOS-arm64.

**The headline:** hand-written AVX2 does the 64-byte distance in **0.6 ns, ~34×
faster than the scalar loop** (~50× on GCC), and the hardware **CRC instruction
is ~13× faster** than a tuned slice-by-4 table. The two compilers emit the same
instructions on every hand-written row and agree to within 5% there — under 2%
on the distance rows, ~4.6% on CRC — but disagree wildly everywhere else
([why](docs/analysis.md#distance-and-crc-32c)).

## Sorting experiment

`std::sort` (the standard introsort — "quicksort") against three integer-sort
architectures, all sorting the same 65,536 random 32-bit integers. Their
headline tricks are AVX-512 instructions this test machine lacks — `vcompress`,
a runtime JIT, `gather` — so the scalar rows measure each design's algorithmic
core. Where **AVX2** can carry the idea there are vectorised variants:
`sort_bitonic_avx2` and a SIMD merge sort, `sort_merge_avx2`.

| Sort (65,536 × uint32) | MSVC x64 (ms) | vs std::sort | GCC 13 x64 (ms) | vs std::sort |
| ---------------------- | ------------: | -----------: | --------------: | -----------: |
| std::sort (quicksort)        | 2.74 | 1.0× | 2.43 | 1.0× |
| radix — VMCRS                | 0.50 | **5.5×** | 0.54 | **4.5×** |
| bitonic scalar — JIT-SN      | 5.15 | 0.5× | 5.13 | 0.5× |
| bitonic **AVX2** — JIT-SN    | 0.85 | **3.2×** | 0.75 | **3.2×** |
| k-way merge scalar — RP-KWM  | 3.20 | 0.9× | 2.86 | 0.9× |
| merge **AVX2** — RP-KWM      | 0.74 | **3.7×** | 0.75 | **3.2×** |

Three variants beat quicksort — radix, the vectorised bitonic network and the
SIMD merge sort — while only the two deliberately scalar baselines trail it
([why](docs/analysis.md#sorting)). Every run validates each sort against
`std::sort`.

## Build & run

Needs CMake and a C++20 compiler (MSVC, GCC or Clang); `dd.ps1` needs
PowerShell 7.4 or later and finds CMake by itself, including the copy bundled
with Visual Studio.

```pwsh
./dd.ps1 run                    # configure (Release), build, run
./dd.ps1 run '--' 50            # quick run (50 ms budget per row)
./dd.ps1 build                  # build both configurations
./dd.ps1 clean --yes            # wipe verified build dirs
```

The `--` is quoted because PowerShell drops a bare one before dd sees it.

Without dd:

```pwsh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/vector-experiments      # MSVC: ./build/Release/vector-experiments.exe
```

The program exits non-zero if any implementation produces a wrong answer. That
is the regression test: CI runs it with a 20 ms budget on every platform in its
matrix. `./dd.ps1 test` only checks that the project builds.

## How it is measured

Timing a four-instruction kernel is easy to get wrong, so the harness is
deliberate about three things:

- **Self-calibrating.** The only argument is a budget in milliseconds per row
  (default 300). The harness grows the batch size until one batch takes at
  least a fifth of that budget, so results never depend on the clock's
  resolution or the machine's speed, then times five such batches (the
  calibrating one included) and keeps the **fastest** — interference only ever
  adds time, so the minimum is closest to the kernel alone.
- **The kernel is inlined into the timing loop.** GCC and Clang will not inline
  a function carrying a higher `target(...)` attribute into a caller without
  one, and GCC appends a `vzeroupper` to every AVX function; measured through
  that call, the AVX2 kernel came out *slower* than SSE2 — the dispatch, not the
  arithmetic. So each timing loop carries its kernel's own ISA target.
- **The accumulator stays in a register**, made observable once after the loop.
  Forcing it to memory each iteration adds a store-forwarding stall longer than
  any of these kernels, flattening every row to the same number.

## Implementation

In [`src/`](src/), `distance.hpp`, `crc32c.hpp` and `sorting.hpp` hold the
implementations, `main.cpp` is the harness, and `platform.hpp` has the
arch/compiler macros, timing and CPU detection. [AGENTS.md](AGENTS.md) has the
rules for changing the code, including how one baseline binary dispatches to
higher-ISA paths.

## License

[MIT](LICENSE)
