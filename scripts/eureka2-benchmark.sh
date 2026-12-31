#!/bin/bash
#SBATCH --job-name=cpp4r-regression
#SBATCH --output=cpp4r-regression-%j.out
#SBATCH --error=cpp4r-regression-%j.err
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

# ---- Run Benchmark --------------------------------------------------------
make --no-print-directory regression
