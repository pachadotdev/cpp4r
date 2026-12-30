#!/bin/bash
#SBATCH --job-name=cpp4r-regression
#SBATCH --output=cpp4r-regression-%j.out
#SBATCH --error=cpp4r-regression-%j.err
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem=32G
#SBATCH --time=48:00:00
# Benchmark results are written under regression/ by the Makefile target.
set -euo pipefail

# ---- Environment ----------------------------------------------------------
# if ! type module >/dev/null 2>&1; then
#   for init in /etc/profile.d/modules.sh /etc/profile.d/lmod.sh /usr/share/lmod/lmod/init/bash; do
#     [ -f "$init" ] && . "$init" && break
#   done
# fi
# if type module >/dev/null 2>&1; then
#   module load GCC/13.3.0
#   module load R/4.4.2
# fi
THREADS="${SLURM_CPUS_PER_TASK:-${OMP_NUM_THREADS:-8}}"
export R_LIBS_USER="${R_LIBS_USER:-$HOME/R/library}"
export OPENBLAS_NUM_THREADS="$THREADS" OMP_NUM_THREADS="$THREADS" MKL_NUM_THREADS="$THREADS"
export BLIS_NUM_THREADS="$THREADS" PKG_NCORES="$THREADS"

make --no-print-directory regression
