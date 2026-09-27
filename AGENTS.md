# vector-experiments

A standalone C17 microbenchmark that times plain-C, auto-vectorised and hand-written SIMD kernels side by side - the
distance between two 64-byte vectors, CRC-32C, and sorting 65,536 keys - under MSVC, GCC and Clang, on Windows, Linux
and macOS, x64 and ARM64. It is built on dd's vendored `dd.h` and `dd_test.h` alone, and its names carry `vx_`. The
workspace's shared rules are in [dd's docs](../dd/README.md); this file holds what is particular to vector-experiments.

## Commands

Run from the repository root: `.\dd.ps1 <command>` in PowerShell on Windows, `./dd <command>` on Linux and macOS.

| Task | Command |
| --- | --- |
| Build Debug and Release | `.\dd.ps1 build` (`debug` or `release` for one) |
| Test, headless | `.\dd.ps1 test-debug` (`test-release`, `test` for both); arguments after it go to `ctest` |
| One test | `build\Windows\debug\vector_experiments_tests.exe "sort.plain_sorts"`, a `suite.case` pattern; `--list` |
| One suite | `.\dd.ps1 test-debug -R vector-experiments-sort` (or `-base`, `-harness`, `-distance`, `-crc`, `-cli`) |
| Sanitizers | `.\dd.ps1 asan`: the tests and a 20 ms benchmark run under ASan, with UBSan as well on GCC |
| Format | `.\dd.ps1 fmt`, with `clang-format` on `PATH` |
| Run the benchmark | `.\dd.ps1 run [budget-ms]`: Release, 1 to 10000 ms a row, 300 by default; `run --help` |
| Import MSVC into this shell | `.\dd.ps1 env`, on Windows; the other commands import it themselves |
| Remove this OS's builds | `.\dd.ps1 clean` |
| Static analysis | `pwsh ..\tools\analyze.ps1 -Project vector-experiments` (`-Tidy` for clang-tidy) |

## Layout

- `src/main.c` is the harness: inputs, expected answers, tables and exit codes. `src/vx_measure.c` times a loop with
  `vx_measure_on_clock` (`src/vx_measure.h`), the calibration the tests also run on a clock they script.
- `src/vx_contestants.h` types the rows, in three groups whose files CMake chooses: the portable group
  (`vx_contestants.c`), the compiler's (`vx_distance_vext.c` with GCC and Clang, the empty `vx_contestants_novext.c`
  with MSVC) and the architecture's (`vx_arch_x86.c`, `vx_arch_arm64.c` or `vx_arch_other.c`).
- Each kernel file - `src/vx_distance*.c`, `src/vx_crc32c*.c`, `src/vx_sort*.c` - holds its kernels, their static
  timing loops and their `vx_bench_*` functions. A suffix names what the file fences: `_sse2`, `_avx2`, `_avx512`,
  `_sse42`, `_neon`, `_arm`, `_vext`, `_scalar` (its compiler directives) and `_libc` (`qsort`).
- `src/vx_sort_network.h` holds the eight-lane sorting network's stage tables. The sort twin (`vx_sorting.c`) and its
  AVX2 kernel (`vx_sort_avx2.c`) both read them, so the two cannot drift apart.
- `src/barrier_gnu/` and `src/barrier_msvc/` each define `vx_clobber_memory`; CMake puts one on the include path.
- `src/vx_platform_win.c` and `src/vx_platform_posix.c` hold the operating system's calls, the clock among them, and
  `src/vx_console_stdio.c` the console; each `vx_arch_*.c` detects the CPU and names the build's architecture.
  `src/vx_alloc.c` is the one file that calls `malloc` and `free`.
- `tests/` is one program, `vector_experiments_tests`, a suite per `*_tests.c`; `tests/cli_tests.cmake` runs the CLI.
- `include/dd.h`, `tests/dd_test.h`, `cmake/dd-c.cmake` and `cmake/dd-h.cmake` are dd's vendored copies;
  `cmake/alloc-sites.cmake` is this repository's own. `cmake/dd-dependencies.json`, the workspace's pin file, is
  empty: the benchmark has no dependencies ([build.md](../dd/docs/build.md#dependencies)).

## Rules

- **A kernel is a row** in its group's static table: name, `vx_isa`, kernel, `vx_bench_*` and twin, and for a sort the
  `vx_sort_row` that places it in its table. `main.c` holds at most `VX_MAX_ROWS` (8) rows a table. The tests find
  the rows through `vx_contestants_all`, so a new row with a twin needs no new test.
- **A SIMD row names a plain-C twin** the tests hold it to on every input they make: `vx_distance_scalar` (for
  `autovec` and `vector-ext` too), `vx_crc32c_table`, `vx_sort_bitonic` or `vx_sort_merge_scalar`. Every sort is held
  to `qsort` as well ([c.md](../dd/docs/c.md#the-operating-system-and-fenced-files)).
- **An ISA's kernels are in a file of their own**, compiled with a per-file flag in `CMakeLists.txt` where the
  compiler needs one (MSVC compiles intrinsics without one), and run only where `vx_cpu_has` passes. Never raise the
  whole build's baseline, or put portable code in an ISA's file.
- **CMake chooses the files** by OS, compiler and architecture; only a fenced file tests a platform macro
  ([c.md](../dd/docs/c.md#the-preprocessor)).
- **Keep the kernel shapes and timing loop rules** in [the design](docs/design.md) and
  [analysis](docs/analysis.md#distance-and-crc-32c); otherwise the comparison changes.
- **Exit codes**: 0 when every row passes, 1 for a wrong answer (its row reads `fail`) or no memory, 2 for bad
  arguments. The tables and `--help` go to stdout; the host line and every error to stderr. `tests/cli_tests.cmake`
  checks the command line.
- **Keep the distance buffers aligned**: `vx_distance_check_inputs` checks 64-byte alignment for the x86 loads, and
  `run_distance` calls it before the first row runs; `vx_vector64` itself stays `_Alignas(16)`.
- **Tests**: a row the CPU lacks is a `dd_test_note`, and a test with nothing to run a `dd_test_skip`
  ([testing.md](../dd/docs/testing.md#the-runner)); memory comes from `t->alloc`
  ([testing.md](../dd/docs/testing.md#allocation)).

## Boundaries

- **Always:** add a SIMD kernel with its row and its plain-C twin, and run the suite that walks it.
- **Ask first:** before changing the inputs, the expected answers or `vx_measure`; the command line, the tables or the
  exit codes, which CI and `tests/cli_tests.cmake` read; the CI matrix; adding a dependency; changing dd.h
  ([dd-h.md](../dd/docs/dd-h.md#changing-it)).
- **Never:** edit `include/dd.h`, `tests/dd_test.h`, `cmake/dd-c.cmake` or `cmake/dd-h.cmake` here; change dd's
  master and copy it out ([dd's README](../dd/README.md)).
- **Never:** test a platform, compiler or ISA macro in a shared file; put the code in a fenced file CMake chooses.
- **Never:** call a kernel through a pointer inside a timing loop; write the loop in the kernel's file.
- **Never:** read a time from another machine, build or run as a result; compare the rows of one run.

## Before finishing

1. Build: `.\dd.ps1 build`. Warnings are errors.
2. Test what the change touches: `.\dd.ps1 test-debug -R vector-experiments-<suite>`; then `.\dd.ps1 test`.
3. Format: `.\dd.ps1 fmt`.
4. Run the benchmark, which `test` does not: `.\dd.ps1 run 20` exits 0 with every row `pass`. Then `.\dd.ps1 asan`.
   When a time moves, read the timing loop's disassembly before blaming the kernel.
5. Report the commands run, what failed, and the platforms not checked; CI makes one Release build
   on Windows x64 (MSVC), Linux x64 (GCC) and macOS ARM64. Linux ARM64, Clang on Linux and `./dd asan` are run by hand.

## Documents

| Read | When |
| --- | --- |
| [docs/design.md](docs/design.md) | before changing inputs, dispatch, correctness checks or timing loops |
| [docs/analysis.md](docs/analysis.md) | before reading results or changing a kernel's shape |
| [README.md](README.md) | for the experiments and how to build and run them |
| [../dd/docs/c.md](../dd/docs/c.md) | before writing C: names, fenced files, SIMD twins, checks |
| [../dd/docs/memory.md](../dd/docs/memory.md) | before allocating |
| [../dd/docs/testing.md](../dd/docs/testing.md) | before writing a test |
| [../dd/docs/build.md](../dd/docs/build.md) | for the wrappers, the flags, formatting and analysis |
| [../dd/docs/dd-h.md](../dd/docs/dd-h.md) | before changing dd.h |
