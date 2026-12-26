# Regression benchmarks

Run `make regression` from the repository root with a C++ toolchain and the
R packages `cpp11` and `Rcpp` installed. The runner downloads the CRAN release
of cpp4r into a temporary library, then builds the same benchmark kernels
against its headers and the checkout's `inst/include`. The cpp11 and Rcpp
kernels come from the local `cpp11test` and `Rcpptest` harnesses. Builds do not
change the vendored headers or installed packages.

For each scalable four-way workload, the runner adjusts the input size to
target approximately 0.1, 0.2, 0.3, 0.4, and 0.5 seconds **per call** on current
cpp4r. It uses the same size and seeded input for all four implementations at
each target. `calibration_seconds` is the current cpp4r pilot time; fast
kernels may fall short at the size limit. `input_size` counts matrix elements
for matrix workloads. Fixed-size helpers and workloads with no four-way
equivalent are not included.

Each run writes one new `regression/benchmark-*.csv`. Filter `measurement`
to `timing` for the 100 individual elapsed times (`seconds`) per workload,
target, and implementation. Input setup is outside the timer, except for the
fresh compact sequences used in the ALTREP cases. Filter to `memory` for one
trial per workload, target, and implementation by default. Timing, R allocation,
and RSS use separate workers. No summaries, plots, or pass/fail thresholds are
produced. `baseline.csv` and `results.csv` are historical artifacts that the
runner no longer reads or writes.

| Memory column | Meaning |
| --- | --- |
| `r_alloc_bytes` | Sum of sized `Rprofmem()` allocation records |
| `r_new_pages` | Unsized small-object page events, not included in `r_alloc_bytes` |
| `rss_before_bytes` | Resident process size after input setup and garbage collection |
| `rss_peak_bytes` | Resident high-water mark during the call |
| `rss_increase_bytes` | Peak minus the prepared worker's resident size |
| `rss_held_bytes` | Resident size with the result still held |
| `rss_after_gc_bytes` | Resident size after dropping the result and collecting garbage |

Allocation profiling does not count independent C++ allocations. RSS includes
native memory but a zero increase can mean reuse of resident pages. RSS
requires Linux with access to `/proc/self/status` and permission to reset
`/proc/self/clear_refs`; allocation profiling requires R memory profiling
support. Unavailable counters are `NA`.

The defaults can take hours. For a capped smoke run, use
`CPP4R_REGRESSION_REPEATS=2 CPP4R_REGRESSION_MAX_SIZE=2500 make regression`.
`CPP4R_REGRESSION_MEMORY_RUNS` sets the number of memory trials.
`CPP4R_REGRESSION_MAX_SIZE` overrides the default per-workload size limits;
raising it can require substantially more RAM.
`CPP4R_REGRESSION_CRAN` overrides the CRAN mirror.

## Bindings

If you change the C++ function signatures in the test packages, regenerate
their checked-in bindings from the root:

```sh
Rscript -e 'tinydev::pkg_register("cpp4rtest"); tinydev::pkg_document("cpp4rtest")'
Rscript -e 'cpp11::cpp_register("cpp11test")'
Rscript -e 'Rcpp::compileAttributes("Rcpptest")'
```
