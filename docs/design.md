# Benchmark design

The harness compares implementations of distance, CRC-32C and sorting on fixed inputs. Everything runs on one
thread. `main` owns the inputs and sort buffers in one growable arena over `vx_heap()`. The distance vectors are
64-byte aligned for the x86 loads. Each sort reads the same 65,536 keys from a fixed MT19937 seed and uses separate
working, scratch and reference buffers.

## Dispatch and correctness

CMake selects the OS, compiler and architecture files independently. The contestant tables combine the portable
rows, optional compiler-vector rows and the architecture's rows. The harness calls `vx_cpu_has` before executing
any row, so building an ISA-specific kernel does not raise the CPU baseline for the executable. Before the first
distance row runs, it checks that both distance vectors are 64-byte aligned (`vx_distance_check_inputs`), so a
misaligned input stops the program rather than faulting in a SIMD load. The AVX-512 row requires AVX2, AVX-512F/BW/DQ/VL
and OS support for the ZMM register state.

Every supported row runs once against its expected answer before timing. Distance and CRC have fixed expected
values; sorting checks every key against the platform `qsort` result. The test suites also walk the contestant
tables and compare each supported SIMD kernel with its plain-C twin across additional inputs. Unsupported rows
are not executed.

## Timing

A row selects its measurement loop before timing. Each loop calls its kernel directly and uses `vx_clobber_memory`
on every iteration so input loads stay in the loop. Distance and CRC feed the accumulated value to `vx_keep_u64`
after each batch. Every sort pays for resetting the working copy from the original keys and feeds its first output
key to the sink after each iteration.

`vx_measure` reads the platform's monotonic nanosecond clock. It grows the operation count toward one fifth of the row's
budget, then reports the fastest of five batches at that count as time per operation. This measures repeated work on the
same inputs, not single-call latency or streaming throughput. The tests run the same calibration (`vx_measure_on_clock`)
on a scripted clock. The platform's clock, `vx_now_ns`, is the one part no test reads. Compare the rows of one run; see
[the analysis](analysis.md) for results and their interpretation.

## Where this lives

- `src/main.c`: `main`, `run_distance`, `run_crc`, `run_sorts` and `print_table`.
- `src/vx_contestants.c` and the compiler/architecture files selected in `CMakeLists.txt`: `vx_contestants_all`.
- `src/vx_platform.c` and `src/vx_arch_x86.h`: `vx_cpu_has` and `vx_x86_has_avx512`.
- `src/vx_measure.c`, `src/vx_measure.h`, the barrier headers and the kernel files: `vx_measure`,
  `vx_measure_on_clock`, `vx_keep_u64`, `vx_clobber_memory` and the `vx_bench_*` loops.
- `src/vx_sort_network.h`: the eight-lane network's stage tables, read by `src/vx_sorting.c` and `src/vx_sort_avx2.c`.
