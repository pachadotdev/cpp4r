# Regression benchmarks

Run `make regression` from the repository root with a C++ toolchain and the
R packages `cpp11`, `Rcpp`, `data.table` and `ggplot2` installed. The runner
installs the checkout and the CRAN release of cpp4r into separate temporary libraries, then installs
`cpp4rbench` into each. Its `LinkingTo: cpp4r` uses the installed headers from
that library. `cpp4rbench` has no vendored headers and does not compile or
modify `cpp4rtest`. The other kernels come from `cpp11bench` and `Rcppbench`.

Each workload runs at a fixed object-size tier of **1 MB** by default
(1 MB = 1,000,000 bytes). All four implementations use the same `input_size`
(element count) and input values at each tier. `target_bytes` is the tier;
`estimated_object_bytes` is the footprint after rounding to a valid size, including
full matrix columns.

The `size_basis` column says what is sized: the main input for most workloads,
the expected output for vector/string builders and map conversions, the
pairlist nodes for pairlist conversion, and the dense equivalent for compact
ALTREP inputs. The protection benchmark performs one million protect/release
operations on a vector of the selected size. Object sizes are estimates,
not limits on actual peak process memory.

Before timing, every variant is checked against an independent R reference on
small inputs, twice, including string RNG state. This checks output and catches
input mutation for these fixtures; it is not a proof of equivalence for all inputs.
Unordered map results are compared without assuming an iteration order.

The implementations use the same inputs and produce the same results, but use
their own library idioms. In particular, Rcpp growth accumulates into
`std::vector` and converts to an R vector; cpp4r and cpp11 grow their writable
vectors directly. Conversion, allocation and trimming are included in the timed
work. The preallocated growth benchmark is a separate alternative. All string
builders obtain and restore R's RNG state once per call. Matrix sums use a local
accumulator. These are end-to-end comparisons of the chosen implementations, not
proof that a library is universally faster or that its API operations cost the same.

Each run writes one new `regression/benchmark-*.rds`. Filter `measurement`
to `timing` for 25 matched rounds per workload and size tier by default.
Each round times one batch from each implementation in sequence, never
concurrently. The runner keeps the four builds in separate R workers and
warms them up at the selected size before measuring. In every complete
four-round block, each variant takes each `variant_order` position once
and follows each other variant once within a round. The randomized schedule
is reproducible; `repetition` identifies matched rounds.

Each batch repeats complete calls for about one second, stopping
after one call if it already exceeds the target. `batch_seconds` and `batch_calls`
record the actual elapsed time and call count. `seconds` is their ratio
(elapsed seconds per call), so implementations that finish more calls are
still comparable. Input setup is outside the timer, except for the
fresh compact sequences used in the ALTREP cases. Filter to `memory` for one
trial per workload, size tier, and implementation by default. Timing, R allocation,
and RSS use separate workers; each timing worker holds its own input.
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

Set `CPP4R_REGRESSION_REPEATS=1` for a smoke test with no statistical power
(the default of 25 rounds takes about 37 minutes of timing per size tier,
plus builds, warm-up, and memory profiling).
`CPP4R_REGRESSION_TARGET_SECONDS` sets the elapsed-time target per batch
(default `1`); a shorter target is useful for smoke tests.
`CPP4R_REGRESSION_ORDER_SEED` changes the randomized schedule (default `2026`).
`CPP4R_REGRESSION_MIN_SLOWDOWN_PCT` changes the practical margin (default `5`).
To reapply a different margin without collecting new timings, run
`Rscript scripts/regression-inference.R input.rds output-prefix` with the new
setting.
`CPP4R_REGRESSION_MEMORY_RUNS` sets the number of memory trials.
`CPP4R_REGRESSION_CRAN` overrides the CRAN mirror.
`CPP4R_REGRESSION_TARGET_MB` overrides the comma-separated size tiers; for
example, `CPP4R_REGRESSION_TARGET_MB=0.01` is useful for a smoke test, not
performance conclusions. Small matrix tiers round up to one complete column.

## Bindings

If you change the C++ function signatures in the benchmark packages, regenerate
their checked-in bindings from the root:

```sh
Rscript -e 'cpp4r::register("cpp4rbench")'
Rscript -e 'cpp11::cpp_register("cpp11bench")'
Rscript -e 'Rcpp::compileAttributes("Rcppbench")'
```
