#!/bin/bash

mkdir -p ~/.local/bin
curl -Ls https://github.com/mamba-org/micromamba-releases/releases/latest/download/micromamba-linux-64 -o ~/.local/bin/micromamba
chmod +x ~/.local/bin/micromamba
~/.local/bin/micromamba --version

~/.local/bin/micromamba create -y -p ~/r-toolchain -c conda-forge \
gfortran gcc gxx make pkg-config openblas lapack \
zlib bzip2 xz pcre2 curl readline libpng libjpeg-turbo cairo pango

eval "$(~/.local/bin/micromamba shell hook -s bash)"
micromamba activate ~/r-toolchain

export R_VERSION=4.6.2
mkdir -p ~/src && cd ~/src
curl -O https://cran.r-project.org/src/base/R-4/R-${R_VERSION}.tar.gz
tar -xzvf R-${R_VERSION}.tar.gz
cd R-${R_VERSION}

# Configure with your target prefix
./configure \
 --prefix="$HOME/R/${R_VERSION}" \
 --enable-R-shlib \
 --with-blas="-lopenblas" \
 --with-lapack \
 --with-x=no \
 CPPFLAGS="-I$CONDA_PREFIX/include" \
 LDFLAGS="-L$CONDA_PREFIX/lib -Wl,-rpath,$CONDA_PREFIX/lib"

make -j$(nproc)
make install

echo 'export PATH="$HOME/R/${R_VERSION}/bin:$PATH"' >> ~/.bashrc
source ~/.bashrc
which R
R --version | head -1
