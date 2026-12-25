# Regression benchmarks

Run `make regression` from the repository root. The runner builds `cpp4rtest`,
`cpp11test`, and `Rcpptest` into temporary libraries and runs the same
workloads with the same inputs. Complex number benchmarks run for cpp4r and 
Rcpp only.

`regression/results.csv` reports median seconds per workload, including
`cpp11_seconds` and `Rcpp_seconds`. The side-package timings are informational:
only current cpp4r versus the historical cpp4r baseline can fail the regression
check. Set `CPP4R_REGRESSION_REF` to compare against another Git revision, or
`CPP4R_REGRESSION_UPDATE=1` to save a new cpp4r baseline.

If you change the C++ function signatures, regenerate the checked-in bindings
from the root:

```sh
Rscript -e 'cpp11::cpp_register("cpp11test")'
Rscript -e 'Rcpp::compileAttributes("Rcpptest")'
```
