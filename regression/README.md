# Regression benchmarks

Run `make regression` from the repository root with a C++ toolchain and the
R packages `cpp11`, `Rcpp`, `data.table` and `ggplot2` installed. The runner
installs the checkout and the CRAN release of cpp4r into separate temporary libraries, then installs
`cpp4rbench` into each. Its `LinkingTo: cpp4r` uses the installed headers from
that library. `cpp4rbench` has no vendored headers and does not compile or
modify `cpp4rtest`. The other kernels come from `cpp11bench` and `Rcppbench`.

Each workload runs at three fixed object-size tiers: **100, 200, and 300 MB**
(1 MB = 1,000,000 bytes).
No timing calibration is needed. All four implementations use the same `input_size`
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
to `timing` for the 100 individual elapsed times (`seconds`) per workload,
size tier, and implementation by default. Input setup is outside the timer, except for the
fresh compact sequences used in the ALTREP cases. Filter to `memory` for one
trial per workload, size tier, and implementation by default. Timing, R allocation,
and RSS use separate workers. The RDS metadata records R, platform, compiler
configuration, source checksums and the order seed. The four variants run in a
reproducibly shuffled order per workload (`variant_order`); their repetitions
remain grouped, not interleaved, so machine load, thermal drift, garbage
collection and run order can still affect comparisons. Run multiple independent
experiments before drawing conclusions.

The inference script also writes boxplots, memory summaries and pairwise median
tests. Repetitions within one process are not independent experiments; the
p-values are exploratory, not proof of a performance difference. Measurements
from runs using different benchmark kernels are not directly comparable.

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

Set `CPP4R_REGRESSION_REPEATS=1` for a quicker run (the default is 100).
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
