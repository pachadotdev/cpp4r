#pragma once

#include <complex>
#include <stdexcept>

#include "cpp4r/R.hpp"
#include "cpp4r/as.hpp"
#include "cpp4r/protect.hpp"
#include "cpp4r/sexp.hpp"

namespace cpp4r {

namespace detail {
inline bool complex_is_na(Rcomplex x) noexcept { return R_IsNA(x.r) || R_IsNA(x.i); }

inline bool complex_equal(Rcomplex x, Rcomplex y) noexcept {
  return (x.r == y.r && x.i == y.i) || (complex_is_na(x) && complex_is_na(y));
}
}  // namespace detail

// A complex value. Stored as a plain `Rcomplex`, so reading, copying and arithmetic never
// allocate R objects; a scalar SEXP is only built when one is requested.
class r_complex {
 public:
  r_complex() noexcept : value_{0., 0.} {}

  // The first element of a complex vector, or NA for NULL and empty vectors.
  r_complex(SEXP data) : value_(from_sexp(data)) {}

  r_complex(double real, double imag) noexcept : value_{real, imag} {}

  r_complex(const std::complex<double>& data) noexcept
      : value_{data.real(), data.imag()} {}
  r_complex(const Rcomplex& data) noexcept : value_(data) {}

  // Copies carry only the value; each object builds its own SEXP on demand.
  r_complex(const r_complex& rhs) noexcept : value_(rhs.value_) {}
  r_complex& operator=(const r_complex& rhs) noexcept {
    set(rhs.value_);
    return *this;
  }

  // The returned SEXP stays protected for the lifetime of this object.
  operator SEXP() const {
    if (scalar_.data() == R_NilValue) scalar_ = safe[Rf_ScalarComplex](value_);
    return scalar_;
  }
  operator sexp() const { return static_cast<SEXP>(*this); }

  operator std::complex<double>() const noexcept { return {value_.r, value_.i}; }

  operator Rcomplex() const noexcept { return value_; }

  double real() const noexcept { return value_.r; }

  double imag() const noexcept { return value_.i; }

  bool is_na() const noexcept { return detail::complex_is_na(value_); }

  bool operator==(const r_complex& rhs) const noexcept {
    return detail::complex_equal(value_, rhs.value_);
  }

  bool operator!=(const r_complex& rhs) const noexcept { return !(*this == rhs); }

  r_complex& operator+=(const r_complex& rhs) noexcept {
    set(Rcomplex{value_.r + rhs.value_.r, value_.i + rhs.value_.i});
    return *this;
  }

  r_complex& operator-=(const r_complex& rhs) noexcept {
    set(Rcomplex{value_.r - rhs.value_.r, value_.i - rhs.value_.i});
    return *this;
  }

  r_complex& operator*=(const r_complex& rhs) noexcept {
    std::complex<double> lhs = *this;
    lhs *= static_cast<std::complex<double>>(rhs);
    set(Rcomplex{lhs.real(), lhs.imag()});
    return *this;
  }

  r_complex& operator/=(const r_complex& rhs) noexcept {
    std::complex<double> lhs = *this;
    lhs /= static_cast<std::complex<double>>(rhs);
    set(Rcomplex{lhs.real(), lhs.imag()});
    return *this;
  }

  friend r_complex operator+(r_complex lhs, const r_complex& rhs) { return lhs += rhs; }
  friend r_complex operator-(r_complex lhs, const r_complex& rhs) { return lhs -= rhs; }
  friend r_complex operator*(r_complex lhs, const r_complex& rhs) { return lhs *= rhs; }
  friend r_complex operator/(r_complex lhs, const r_complex& rhs) { return lhs /= rhs; }

 private:
  Rcomplex value_;
  // Lazily built by `operator SEXP()`; R_NilValue until then.
  mutable sexp scalar_;

  void set(Rcomplex value) noexcept {
    value_ = value;
    if (scalar_.data() != R_NilValue) scalar_ = sexp();
  }

  static Rcomplex from_sexp(SEXP data) {
    if (data == R_NilValue) return Rcomplex{NA_REAL, NA_REAL};
    if (detail::r_typeof(data) != CPLXSXP) {
      throw std::invalid_argument("Expected a complex vector.");
    }
    if (Rf_xlength(data) == 0) return Rcomplex{NA_REAL, NA_REAL};
    // ALTREP element access can allocate, so it needs unwind protection.
    return ALTREP(data) ? safe[COMPLEX_ELT](data, 0) : COMPLEX(data)[0];
  }
};

inline SEXP as_sexp(const r_complex& from) {
  return safe[Rf_ScalarComplex](static_cast<Rcomplex>(from));
}

inline SEXP as_sexp(std::initializer_list<r_complex> il) {
  SEXP data = PROTECT(safe[Rf_allocVector](CPLXSXP, il.size()));
  Rcomplex* out = COMPLEX(data);
  for (const auto& value : il) *out++ = static_cast<Rcomplex>(value);
  UNPROTECT(1);
  return data;
}

template <>
inline r_complex na() {
  return r_complex(NA_REAL, NA_REAL);
}

namespace traits {
template <>
struct get_underlying_type<r_complex> {
  using type = Rcomplex;
};
}  // namespace traits

}  // namespace cpp4r
