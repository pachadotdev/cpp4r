# Regression benchmarks

Run `make regression` from the repository root with a C++ toolchain and the
R packages `cpp11`, `Rcpp`, `data.table` and `ggplot2` installed. The runner
installs the checkout and the CRAN release of cpp4r into separate temporary libraries, then installs
`cpp4rbench` into each. Its `LinkingTo: cpp4r` uses the installed headers from
that library. `cpp4rbench` has no vendored headers and does not compile or
modify `cpp4rtest`. The other kernels come from `cpp11bench` and `Rcppbench`.

Each workload is calibrated to aim for **0.25 seconds per call on the checkout**
by default. The runner starts with up to one million elements and warms up all
four implementations at each candidate size. Each pilot runs one balanced
four-round block in the same interleaved order as the start of the fixed test.
Only the checkout's median guides sizing, with a tolerance of 5% and at most
20 candidate sizes. Matrices use complete columns. The selected size stays
fixed for all four implementations; comparator times need not match the goal.
Progress reports pilot times, the fixed element count, estimated object size,
each variant's elapsed time in each round, and the final checkout median.

Estimated object size is capped at **256 MB** by default to avoid enormous
inputs for fast kernels. The runner explicitly reports if calibration cannot
reach the goal. This cap is not a peak-memory limit: four workers hold inputs,
and outputs, temporaries and native allocations need additional memory.
`input_size` records the selected count. `estimated_object_bytes` records the
estimated footprint; `target_bytes` retains the same value for report compatibility.

The `size_basis` column says what is sized: the main input for most workloads,
the expected output for vector/string builders and map conversions, the
pairlist nodes for pairlist conversion, and the dense equivalent for compact
ALTREP inputs. For protection, `input_size` counts protect/release operations
on a one-element vector, so increasing it actually increases the work.
Object sizes are estimates,
not limits on actual peak process memory.

Before timing, every variant is checked against an independent R reference on
small inputs, twice, including string RNG state. This checks output and catches
input mutation for these fixtures; it is not a proof of equivalence for all inputs.
Unordered map results are compared without assuming an iteration order.

The implementations use the same inputs and produce the same results, but use
their own library idioms. For double growth, Rcpp accumulates into `std::vector`
and converts to an R vector; cpp4r and cpp11 grow their writable vectors directly.
For string growth, all three grow an R character vector geometrically. The Rcpp
kernel manages capacity explicitly because `CharacterVector::push_back()`
reallocates and copies on each append. Conversion, allocation and trimming are
included in the timed work. The preallocated double and string benchmarks are
separate alternatives. All string builders obtain and restore R's RNG state once
per call. Matrix sums use a local accumulator. These are end-to-end comparisons
of the chosen implementations, not proof that a library is universally faster
or that its API operations cost the same.

`sum_double_altrep_regions` separately measures cpp4r's opt-in region API on
fresh compact double sequences. Older cpp4r releases without that API fall back
to ordinary vector iteration; cpp11 and Rcpp use their existing iterator kernels.
Thus this comparison uses different APIs and does not replace
`sum_double_altrep`, which measures ordinary iteration for every library.

Each run writes one new `regression/benchmark-*.rds`. Filter `measurement`
to `timing` for five matched rounds per workload by default.
Each round times one complete call from each implementation in sequence, never
concurrently. The runner keeps the four builds in separate R workers and
warms them up at the selected size before measuring. In every complete
four-round block, each variant takes each `variant_order` position once
and follows each other variant once within a round. The randomized schedule
is reproducible; `repetition` identifies matched rounds.

`seconds` is the actual elapsed time of one call; there are no repeated-call
batches or divisions by a call count. Older results used a time goal per batch,
not per call, and their CSV per-call times could be much smaller than that goal.
Input setup is outside the timer, except for the fresh compact sequences used
in the ALTREP cases. Filter to `memory` for one trial per workload, size tier,
and implementation by default. Timing, R allocation, and RSS use separate workers;
each timing worker holds its own input.
The RDS metadata records R, platform, compiler configuration and flag
overrides, timing design and target, source checksums and the order seed.

The inference script writes boxplots, memory summaries and `*-median-tests.csv`.
For each comparator, `slowdown_pct` is the median of the within-round
timing ratios (checkout divided by comparator), expressed as a percent
change. `losing = TRUE` requires a one-sided sign test to find that the
checkout is consistently slower by more than the practical margin (5% by
default), at a Holm-adjusted p-value of at most 0.05 across the whole
report. `FALSE` means there was insufficient evidence, not that performance
is equivalent. Rounds in one run can still be correlated, so treat the
p-values as a screening tool. For older RDS files with grouped timings, the
script still reports descriptive medians but leaves paired results and
`losing` blank.

Run on a quiet machine and repeat a flagged result in a fresh run with a
different order seed before attributing it to a header change. Balanced rounds
reduce drift but do not eliminate garbage collection, machine load, or
differences in generated code layout. With GCC, cross-check suspected layout
effects by rebuilding both variants with
`PKG_CXXFLAGS="-falign-functions=64 -falign-loops=64 -falign-jumps=64" make regression`
and comparing against the normal build. Measurements from different benchmark
kernels are not directly comparable.

| Memory column        | Meaning                                                           |
| -------------------- | ----------------------------------------------------------------- |
| `r_alloc_bytes`      | Sum of sized `Rprofmem()` allocation records                      |
| `r_new_pages`        | Unsized small-object page events, not included in `r_alloc_bytes` |
| `rss_before_bytes`   | Resident process size after input setup and garbage collection    |
| `rss_peak_bytes`     | Resident high-water mark during the call                          |
| `rss_increase_bytes` | Peak minus the prepared worker's resident size                    |
| `rss_held_bytes`     | Resident size with the result still held                          |
| `rss_after_gc_bytes` | Resident size after dropping the result and collecting garbage    |

Allocation profiling does not count independent C++ allocations. RSS includes
native memory but a zero increase can mean reuse of resident pages. RSS
requires Linux with access to `/proc/self/status` and permission to reset
`/proc/self/clear_refs`; allocation profiling requires R memory profiling
support. Unavailable counters are `NA`.

Settings:
* `CPP4R_REGRESSION_<BENCHMARK>` controls an individual benchmark. Use its
  uppercase name from `scripts/regression.R`; `0` skips validation, calibration,
  timing, and memory profiling, and `1` (or leaving it unset) enables it. At
  least one benchmark must be enabled. For example:

  ```sh
  CPP4R_REGRESSION_GROW_DOUBLE_PREALLOCATED=0 CPP4R_REGRESSION_GROW_DOUBLE=0 \
    make regression-eureka2
  ```

* `CPP4R_REGRESSION_REPEATS` to run a benchmark with statistical power (default 100)
* `CPP4R_REGRESSION_TARGET_SECONDS` sets the checkout's calibration goal per call (default 0.25)
* `CPP4R_REGRESSION_ORDER_SEED` changes the randomized schedule (default 2026).
* `CPP4R_REGRESSION_MIN_SLOWDOWN_PCT` changes the practical margin (default 5).
* `CPP4R_REGRESSION_MEMORY_RUNS` sets the number of memory trials (default 1).
* `CPP4R_REGRESSION_CRAN` overrides the CRAN mirror (default https://cloud.r-project.org).
* `CPP4R_REGRESSION_MAX_MB` caps estimated object size (default 4000).
