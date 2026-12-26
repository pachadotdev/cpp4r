// Helper functions for list_of and complex operations

#pragma once

#include <cpp4r.hpp>

using namespace cpp4r;

/* roxygen
@title Create List of Doubles
@description Test suite
@export
*/
[[cpp4r::register]] list_of<doubles> list_of_doubles_() {
  writable::list_of<writable::doubles> result(3);

  writable::doubles v1({1.0, 2.0});
  writable::doubles v2({3.0, 4.0, 5.0});
  writable::doubles v3({6.0});

  result[0] = v1;
  result[1] = v2;
  result[2] = v3;

  return result;
}

/* roxygen
@title Create List of Integers
@description Test suite
@export
*/
[[cpp4r::register]] list_of<integers> list_of_integers_() {
  writable::list_of<writable::integers> result(2);

  writable::integers v1({1, 2, 3});
  writable::integers v2({4, 5});

  result[0] = v1;
  result[1] = v2;

  return result;
}

/* roxygen
@title Create List of Strings
@description Test suite
@export
*/
[[cpp4r::register]] list_of<strings> list_of_strings_() {
  writable::list_of<writable::strings> result(2);

  result[0] = writable::strings_from_utf8({"hello", "world"});
  result[1] = writable::strings_from_utf8({"foo", "bar", "baz"});

  return result;
}

[[cpp4r::register]] list list_of_move_trim_() {
  writable::list_of<writable::strings> src(3);
  src[0] = writable::strings_from_utf8({"first"});
  src.names() = {"a", "b", "c"};
  src.pop_back();
  src.pop_back();
  list_of<strings> dst(std::move(src));
  src.push_back("new"_nm = 2L);
  return writable::list({dst.data(), static_cast<SEXP>(src)});
}

/* roxygen
@title Create Named List
@description Test suite
@export
*/
[[cpp4r::register]] writable::list list_of_named_() {
  using namespace cpp4r::literals;

  writable::doubles v1({1.0, 2.0});
  writable::doubles v2({3.0, 4.0});

  return writable::list({"a"_nm = static_cast<SEXP>(v1), "b"_nm = static_cast<SEXP>(v2)});
}

/* roxygen
@title Create Complex Numbers on 'C++' Side (typed in, r_complex out)
@description Test suite
@param real vector of real parts
@param imag vector of imaginary parts
@export
*/
[[cpp4r::register]]
writable::complexes make_complex_(doubles real, doubles imag) {
  R_xlen_t n = real.size();
  if (imag.size() != n) throw std::length_error("Complex parts must have equal lengths");
  writable::complexes result(n);

  for (R_xlen_t i = 0; i < n; ++i) {
    result[i] = Rcomplex{real[i], imag[i]};
  }

  return result;
}

/* roxygen
@title Extract Real Part of Complex Numbers on 'C++' Side (typed in, r_complex out)
@description Test suite
@param x vector of complex numbers
@export
*/
[[cpp4r::register]] writable::doubles complex_real_(complexes x) {
  writable::doubles result(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    result[i] = complex_value_at(x, i).r;
  }
  return result;
}

/* roxygen
@title Extract Imaginary Part of Complex Numbers on 'C++' Side (typed in, r_complex out)
@description Test suite
@param x vector of complex numbers
@export
*/
[[cpp4r::register]] writable::doubles complex_imag_(complexes x) {
  writable::doubles result(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    result[i] = complex_value_at(x, i).i;
  }
  return result;
}

/* roxygen
@title Compute Modulus of Complex Numbers on 'C++' Side (typed in, r_complex out)
@description Test suite
@param x vector of complex numbers
@export
*/
[[cpp4r::register]] writable::doubles complex_modulus_(complexes x) {
  writable::doubles result(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    const Rcomplex z = complex_value_at(x, i);
    result[i] = std::sqrt(z.r * z.r + z.i * z.i);
  }
  return result;
}

static writable::complexes complex_add_scalar(const complexes& x, const complexes& y) {
  R_xlen_t n = x.size();
  writable::complexes result(n);
  for (R_xlen_t i = 0; i < n; ++i) {
    result[i] = r_complex(x[i].real() + y[i].real(), x[i].imag() + y[i].imag());
  }
  return result;
}

/* roxygen
@title Add Complex Vectors on 'C++' Side (typed in, complexes out)
@description Test suite
@param x vector of complex numbers
@param y vector of complex numbers
@export
*/
[[cpp4r::register]]
writable::complexes complex_add_(complexes x, complexes y) {
  R_xlen_t n = x.size();
  if (y.size() != n) throw std::length_error("Complex vectors must have equal lengths");
  if (x.is_altrep() || y.is_altrep()) return complex_add_scalar(x, y);
  writable::complexes result(n);

  for (R_xlen_t i = 0; i < n; ++i) {
    const Rcomplex a = complex_value_at(x, i), b = complex_value_at(y, i);
    // Keep the scalar path for NA/NaN payload propagation.
    if (!std::isfinite(a.r) || !std::isfinite(a.i) || !std::isfinite(b.r) ||
        !std::isfinite(b.i)) {
      return complex_add_scalar(x, y);
    }
    result[i] = Rcomplex{a.r + b.r, a.i + b.i};
  }

  return result;
}

[[cpp4r::register]] std::complex<double> complex_value_at_(complexes x, R_xlen_t i) {
  const Rcomplex z = complex_value_at(x, i);
  return {z.r, z.i};
}
