# SIMD optimisation and performance

[![CI](https://github.com/ZacWalk/vector-experiments/actions/workflows/ci.yml/badge.svg)](https://github.com/ZacWalk/vector-experiments/actions/workflows/ci.yml)

A standalone C17 benchmark for three experiments:

- **64-byte distance** (sum of absolute differences): scalar, compiler
  auto-vectorisation, GCC/Clang vector extensions, and explicit SIMD.
- **CRC-32C**: a slice-by-4 software table versus x86 SSE4.2 and Arm CRC
  instructions.
- **Sorting**: `qsort`, radix, bitonic and k-way merge on the same 65,536
  pseudo-random `uint32_t` keys, plus AVX2 bitonic and two-way merge variants.

The benchmark only runs kernels supported by the build, CPU and operating
system. The `AVX512` row requires AVX2 and AVX-512F, BW, DQ and VL. The
[CI matrix](.github/workflows/ci.yml) covers Windows x64 (MSVC), Linux x64
(GCC and Clang), Linux ARM64 (GCC), and macOS ARM64 (Apple Clang).

## Build and run

The wrappers need CMake 3.21+, Ninja and a C17 compiler. The Windows wrapper
uses MSVC and supports Windows PowerShell 5.1 and PowerShell 7+.

**Windows:**

```powershell
.\dd.ps1 run 50
.\dd.ps1 test
```

**Linux, WSL and macOS:**

```sh
./dd run 50
./dd test
```

`run` builds Release and prints Markdown tables. The optional budget is 1 to
10,000 ms per row (default 300); `run --help` shows usage, and invalid or
extra arguments are rejected. The program checks every available contestant and
returns a non-zero exit code if an answer is wrong.

`test` runs the headless CTest suite in Debug and Release. `asan` adds a
sanitizer build with a short benchmark run (ASan on MSVC and Clang; ASan and
fatal UBSan on GCC). CI runs the full suite and a 20 ms benchmark on every
release runner, with unavailable ISA cases noted in the test log.

Presets keep Windows, Linux/WSL and macOS outputs in `build/Windows`,
`build/Linux` and `build/Darwin`. Each wrapper's `clean` only removes its own
preset directories.

Without a wrapper, configure and build with CMake directly. Use separate
build directories for each OS if sharing a checkout:

```sh
cmake -S . -B build-manual -DCMAKE_BUILD_TYPE=Release
cmake --build build-manual --config Release --target run
```

## Results

On a Ryzen 9 5900XT, the reference runs measured AVX2 distance at about
**0.7 ns per operation**, hardware CRC-32C at about **11–13×** the software
table's speed, and radix sort at about **13–14×** `qsort`'s speed. Rankings
and ratios depend on the hardware, compiler and workload. See the
[full tables and analysis](docs/analysis.md#reference-results).

See the [benchmark design](docs/design.md) for what is timed and how answers
are checked, and [AGENTS.md](AGENTS.md) for contributor guidance.

## License

[MIT](LICENSE)
