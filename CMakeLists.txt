cmake_minimum_required(VERSION 3.21)

project(vector-experiments LANGUAGES C)

# compile_commands.json for the static analysers (.csa.psd1).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(VEXP_SANITIZE "Instrument the benchmark and tests with AddressSanitizer (and fatal UBSan on GCC)" OFF)
if(VEXP_SANITIZE)
  if(MSVC)
    string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    add_compile_options(/fsanitize=address)
    add_link_options(/INCREMENTAL:NO)
  elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
  else()
    message(FATAL_ERROR "VEXP_SANITIZE requires MSVC, GCC or Clang")
  endif()
endif()

if(MSVC)
  string(REGEX REPLACE "(^| )/Ob1( |$)" "\\1/Ob2\\2" CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}")
endif()

# dd's C settings, the same script in every repository: dd_c_target(target) on every first-party C target - C17
# with extensions off, UTF-8 sources, and dd's warnings as errors.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/dd-c.cmake")

# Default to an optimised build for single-config generators (Ninja, Makefiles).
get_property(_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT _is_multi_config AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

# ---------------------------------------------------------------------------
# The core: the kernels, the measurement and the platform layer. The harness and the tests link it.
# Fenced files - intrinsics, compiler extensions, OS and C-runtime calls - are chosen here by name, and only for the
# platforms that have them: no source selects its platform with #if, but for the few fenced files that name it.
# ---------------------------------------------------------------------------
set(VX_CORE_SOURCES
  src/vx_base.c
  src/vx_alloc.c
  src/vx_platform.c
  src/vx_measure.c
  src/vx_random.c
  src/vx_distance.c
  src/vx_distance_scalar.c
  src/vx_crc32c.c
  src/vx_sorting.c
  src/vx_sort_libc.c
  src/vx_contestants.c
  src/vx_console_stdio.c)

set(VX_CORE_HEADERS
  include/dd.h
  src/vx_base.h
  src/vx_alloc.h
  src/vx_platform.h
  src/vx_measure.h
  src/vx_random.h
  src/vx_distance.h
  src/vx_crc32c.h
  src/vx_sorting.h
  src/vx_sort_network.h
  src/vx_contestants.h)

if(WIN32)
  list(APPEND VX_CORE_SOURCES src/vx_platform_win.c)
else()
  list(APPEND VX_CORE_SOURCES src/vx_platform_posix.c)
endif()

# The compiler's group of contestants: GCC and Clang's vector extensions, or, for MSVC, which has none, an empty group.
if(MSVC)
  list(APPEND VX_CORE_SOURCES src/vx_contestants_novext.c)
  set(VX_BARRIER_DIR src/barrier_msvc)
else()
  list(APPEND VX_CORE_SOURCES src/vx_distance_vext.c)
  set(VX_BARRIER_DIR src/barrier_gnu)
endif()
list(APPEND VX_CORE_HEADERS ${VX_BARRIER_DIR}/vx_barrier.h)

# The architecture's group: its CPU detection, its build name and its SIMD kernels.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|x86|i[3-6]86)$")
  list(APPEND VX_CORE_HEADERS src/vx_arch_x86.h)
  list(APPEND VX_CORE_SOURCES
    src/vx_arch_x86.c
    src/vx_distance_sse2.c
    src/vx_distance_avx2.c
    src/vx_distance_avx512.c
    src/vx_crc32c_sse42.c
    src/vx_sort_avx2.c)
  # GCC and Clang compile each kernel's file for its instruction set; execution is still gated behind the CPU check.
  # MSVC compiles intrinsics without /arch, so its files keep the build's baseline.
  if(NOT MSVC)
    set_source_files_properties(src/vx_distance_sse2.c PROPERTIES COMPILE_OPTIONS "-msse2")
    set_source_files_properties(src/vx_crc32c_sse42.c PROPERTIES COMPILE_OPTIONS "-msse4.2")
    set_source_files_properties(src/vx_distance_avx2.c src/vx_sort_avx2.c PROPERTIES COMPILE_OPTIONS "-mavx2")
    set_source_files_properties(src/vx_distance_avx512.c PROPERTIES COMPILE_OPTIONS "-mavx512f;-mavx512bw")
  endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  list(APPEND VX_CORE_SOURCES
    src/vx_arch_arm64.c
    src/vx_distance_neon.c
    src/vx_crc32c_arm.c)
  # The optional CRC32 instructions, for the hardware CRC file alone; execution is still gated behind a runtime check.
  # Apple silicon has CRC32 in its baseline, so no flag is needed there.
  if(NOT MSVC AND NOT APPLE)
    set_source_files_properties(src/vx_crc32c_arm.c PROPERTIES COMPILE_OPTIONS "-march=armv8-a+crc")
  endif()
else()
  list(APPEND VX_CORE_SOURCES src/vx_arch_other.c)
endif()

# Release builds are compiled for speed (the workspace's rule): /O2 /Ob2 on MSVC, -O3 on GCC and Clang.
function(vx_apply_flags target)
  dd_c_target(${target})
  if(MSVC)
    target_compile_options(${target} PRIVATE
      $<$<CONFIG:Release>:/O2;/Ob2>
      $<$<CONFIG:RelWithDebInfo>:/O2;/Ob2>)
  else()
    target_compile_options(${target} PRIVATE
      $<$<CONFIG:Release>:-O3>
      $<$<CONFIG:RelWithDebInfo>:-O3>)
  endif()
endfunction()

add_library(vector_experiments_core STATIC ${VX_CORE_SOURCES} ${VX_CORE_HEADERS})
target_include_directories(vector_experiments_core PUBLIC src include PRIVATE ${VX_BARRIER_DIR})
vx_apply_flags(vector_experiments_core)

add_executable(vector-experiments src/main.c)
target_link_libraries(vector-experiments PRIVATE vector_experiments_core)
vx_apply_flags(vector-experiments)

# Convenience: `cmake --build . --target run`
add_custom_target(run
  COMMAND vector-experiments
  DEPENDS vector-experiments
  USES_TERMINAL)

include(CTest)
if(BUILD_TESTING)
  # One program on dd_test.h, run once per suite; every test is headless.
  add_executable(vector_experiments_tests
    tests/vx_tests_main.c
    tests/vx_suites.h
    tests/dd_test.h
    tests/base_tests.c
    tests/harness_tests.c
    tests/distance_tests.c
    tests/crc_tests.c
    tests/sort_tests.c)
  target_link_libraries(vector_experiments_tests PRIVATE vector_experiments_core)
  target_include_directories(vector_experiments_tests PRIVATE tests)
  vx_apply_flags(vector_experiments_tests)
  foreach(suite IN ITEMS base harness distance crc sort)
    add_test(NAME vector-experiments-${suite} COMMAND vector_experiments_tests "${suite}.*")
    set_tests_properties(vector-experiments-${suite} PROPERTIES TIMEOUT 60 LABELS "vector-experiments;headless")
  endforeach()

  add_test(NAME vector-experiments-cli
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:vector-experiments>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_tests.cmake")
  set_tests_properties(vector-experiments-cli PROPERTIES TIMEOUT 30 LABELS "vector-experiments;headless")

  # The vendored dd.h and dd_test.h are dd's own (cmake/dd-h.cmake).
  add_test(NAME dd-h COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${PROJECT_SOURCE_DIR}/cmake/dd-h.cmake)
  set_tests_properties(dd-h PROPERTIES LABELS "vector-experiments;headless")

  # dd's allocation-site test: the C runtime's allocator is called only from the application's allocator file, and
  # from dd_test.h's tally. A scan that finds no files still exits 0, so the output must report that it checked some.
  add_test(NAME alloc-sites
    COMMAND ${CMAKE_COMMAND} "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}" "-DDIRS=src;include;tests"
            "-DALLOWED=src/vx_alloc.c;tests/dd_test.h" -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/alloc-sites.cmake)
  set_tests_properties(alloc-sites PROPERTIES TIMEOUT 30 LABELS "vector-experiments;headless"
    PASS_REGULAR_EXPRESSION "alloc-sites: [1-9][0-9]* C files checked, none allocates outside the base")

  if(VEXP_SANITIZE)
    add_test(NAME vector_experiments_sanitized COMMAND vector-experiments 20)
    set_tests_properties(vector_experiments_sanitized PROPERTIES TIMEOUT 120 LABELS "vector-experiments;headless")
  endif()
endif()
