# Performance tracking

Use [`extras/benchmarks/compare.py`](../extras/benchmarks/compare.py) for local
A/B measurements of library changes. It is not run or compiled in CI.

Run it inside a Linux, macOS, or Windows compiler environment with Python
3.6+, Git, CMake 3.18.2+ and Ninja. For container runs, mount the repository
and an installed Omnirefl package into the container. For linked worktrees,
mount their Git common directory too, at its original absolute path. The package
supplies the fixed instrumentation binary; the compared sources supply the
library headers.

```sh
python3 extras/benchmarks/compare.py \
  --baseline v0.0.8 --current WORKTREE \
  --package /opt/omnirefl --compiler c++ --std 20 \
  --output artifacts/performance/gcc-20 --repetitions 3
```

`--baseline` and `--current` accept Git refs or source directories. Refs and
`WORKTREE` are copied without changing the checkout. `WORKTREE` includes tracked
and untracked files except ignored files. Directory inputs are used directly;
keep them unchanged while measuring.

The default workload compiles public JSON reads and writes for flat records
with 20 and 160 integral fields. To include wider records, pass
`--cmake-arg="-DOMNI_PERF_WIDTHS=20;80;160;320"` and select their targets.
Use `--targets flat_80_read flat_160_read` to select particular targets.
`--flags` applies identical compiler options to both sides. Wide tuples with
some compiler/library combinations need higher template depth or process stack
limits; apply those equally and record the chosen flags.
A failed baseline stops the comparison. `--build-type Debug` measures
assert-enabled code too.

Each side uses the same workload, compiler, standard, flags and dependencies.
A warm-up precedes the measured repetitions; A/B order alternates. One compiler
process runs at a time so peak memory remains attributable to that target.
Only object outputs are removed between samples; generated metadata remains.
The compiler launcher measures backend wall time, excluding reflection,
linking and configuration. Linux and macOS report peak resident memory. Windows
reports peak committed memory for a job containing the compiler and its child
processes, including GCC's `cc1plus`; a small Python worker is included in that
job to attach it before the compiler starts. The metric is recorded in every
sample and summary. Compare memory within the same platform and metric.
Object-file bytes measure object size, not final executable size or runtime
performance.

The output contains `environment.json`, raw invocation records under `raw/`,
configuration/build logs and `summary.md`. The summary reports medians and the
coefficient of variation (CV) of elapsed time. Check CV and individual samples
before treating a small difference as an improvement. Reuse the same container
image and avoid competing builds when comparing runs.

`--project` selects another fixed CMake workload with one translation unit per
measured target. Its targets must use `OMNI_PERF_SOURCE_DIR` for the compared
library sources; see the standalone
[`record_shape_compile_cost` project](../extras/benchmarks/record_shape_compile_cost/CMakeLists.txt).
Repeat `--cmake-arg=-DNAME=value` for dependency-source overrides or other shared
configuration. Tool-generator changes need a separate comparison with separately
built packages; this script deliberately fixes the tool binary.

On Windows, run from the compiler's developer environment, or put the selected
MinGW toolchain on `PATH`. For MSVC use `--compiler cl`; for clang-cl use
`--compiler clang-cl`; for MinGW use `--compiler g++` or `clang++`. For example,
in a Developer Command Prompt:

```bat
python extras/benchmarks/compare.py --baseline BASE --current HEAD ^
  --package C:/omnirefl --compiler cl --std 20 ^
  --output artifacts/performance/msvc-20 --repetitions 3
```

Both `.o` and `.obj` outputs are rebuilt between samples. Windows measurements
use the standard-library Windows job API, so no monitoring package is needed.
Run inside disposable containers when testing older compilers; the script does
not start containers or change the machine's compiler environment.

## Protobuf compilation scaling

The experimental Protobuf example has an independent
[`compile_cost` workload](../extras/examples/protobuf/benchmarks/compile_cost/CMakeLists.txt).
It does not change the JSON workload. It generates flat records of increasing
width and nested records with four integer fields and one child per level.
Read, write, and schema rendering compile in separate translation units. Google
Protobuf is not involved in these measurements.

Use the generic measurement driver with this project explicitly selected:

```sh
python3 extras/benchmarks/compare.py \
  --project extras/examples/protobuf/benchmarks/compile_cost \
  --baseline BASE --current WORKTREE --package /opt/omnirefl \
  --compiler c++ --std 20 --repetitions 3 \
  --targets flat_20_read flat_40_read flat_80_read flat_160_read \
            deep_4_read deep_8_read deep_16_read deep_32_read \
  --output artifacts/performance/protobuf-gcc
```

Use the corresponding `_write` and `_schema` targets to measure those paths.
`OMNI_PROTOBUF_PERF_WIDTHS` and `OMNI_PROTOBUF_PERF_DEPTHS` configure the generated
sizes through `--cmake-arg`. Repeat with each compiler and its own result
directory. The same timing and platform-specific peak-memory measurements
apply; reflection generation remains outside backend timings. Keep raw samples
and inspect growth across sizes as well as A/B changes. This project is never
added to ordinary example builds or CI.
