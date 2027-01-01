#!/bin/bash
#SBATCH --job-name=cpp4r-regression
#SBATCH --output=scripts/cpp4r-regression-%j.out
#SBATCH --error=scripts/cpp4r-regression-%j.err
#SBATCH --nodes=1
#SBATCH --ntasks=1

set -euo pipefail

# ---- Environment ----------------------------------------------------------

# 1. Activate Micromamba toolchain so gcc/g++/gfortran and OpenBLAS are available
#    when cpp4r compiles C++ code during the benchmark
export MAMBA_ROOT_PREFIX="${MAMBA_ROOT_PREFIX:-$HOME/micromamba}"
eval "$("$HOME/.local/bin/micromamba" shell hook -s bash)"
micromamba activate "$HOME/r-toolchain"

# 2. Put your custom R 4.6.2 installation first in PATH
export R_VERSION=4.6.2
export PATH="$HOME/R/${R_VERSION}/bin:$PATH"

# Verify R and compilers resolve properly in the job log (.out)
which R
R --version | head -1
which g++

# 3. Threading & library configuration
THREADS="${SLURM_CPUS_PER_TASK:-4}"
export R_LIBS_USER="${R_LIBS_USER:-$HOME/R/library}"
export OPENBLAS_NUM_THREADS="$THREADS"
export OMP_NUM_THREADS="$THREADS"
export MKL_NUM_THREADS="$THREADS"
export BLIS_NUM_THREADS="$THREADS"
export PKG_NCORES="$THREADS"

# Install repairs into the first user library, ahead of any inherited R_LIBS.
USER_LIB="${R_LIBS_USER%%:*}"
mkdir -p "$USER_LIB"
export R_LIBS="$USER_LIB${R_LIBS:+:$R_LIBS}"

Rscript --vanilla - <<'RSCRIPT'
lib <- strsplit(Sys.getenv("R_LIBS_USER"), .Platform$path.sep, fixed = TRUE)[[1L]][1L]
repo <- Sys.getenv("CPP4R_REGRESSION_CRAN", "https://cloud.r-project.org")
rscript <- file.path(R.home("bin"), "Rscript")

loadable <- function(package) {
  code <- 'if (!requireNamespace(commandArgs(TRUE)[1L], quietly = TRUE)) quit(status = 1L)'
  status <- suppressWarnings(system2(rscript, c("--vanilla", "-e", shQuote(code), shQuote(package)),
                                     stdout = FALSE, stderr = FALSE))
  identical(status, 0L)
}

checked <- character()
repair <- function(package) {
  if (package %in% checked || package == "R") return(invisible(NULL))
  checked <<- c(checked, package)
  if (loadable(package)) return(invisible(NULL))

  installed <- installed.packages()
  if (package %in% rownames(installed)) {
    dependencies <- tools::package_dependencies(
      package, db = installed, which = c("Depends", "Imports", "LinkingTo")
    )[[1L]]
    for (dependency in dependencies) repair(dependency)
  }
  if (!loadable(package)) {
    message("Installing ", package, " into ", lib)
    if (package == "cpp4r") {
      status <- system2(file.path(R.home("bin"), "R"),
                        c("CMD", "INSTALL", "-l", shQuote(lib), "."))
      if (status != 0L) stop("Failed to install cpp4r from the checkout")
    } else {
      install.packages(package, lib = lib, repos = repo, type = "source")
    }
    if (!loadable(package)) stop("Unable to load ", package, " after installation")
  }
}

for (package in c("cpp4r", "cpp11", "Rcpp", "data.table", "ggplot2")) repair(package)
RSCRIPT

# ---- Run Benchmark --------------------------------------------------------
make --no-print-directory regression
