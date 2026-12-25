#pragma once

#include <complex>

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

class r_complex {
 public:
  r_complex() : r_complex(0, 0) {}

  r_complex(SEXP data) : data_(data) {
    if (data_ == R_NilValue) {
      data_ = PROTECT(Rf_allocVector(CPLXSXP, 0));
      UNPROTECT(1);
    }
  }

  r_complex(double real, double imag) : r_complex(Rcomplex{real, imag}) {}

  r_complex(const std::complex<double>& data) : r_complex(data.real(), data.imag()) {}
  r_complex(const Rcomplex& data) : data_(safe[Rf_ScalarComplex](data)) {}

  operator SEXP() const noexcept { return data_; }
  operator sexp() const noexcept { return data_; }

  operator std::complex<double>() const noexcept {
    const Rcomplex value = *this;
    return {value.r, value.i};
  }

  operator Rcomplex() const noexcept {
    return Rf_xlength(data_) == 0 ? Rcomplex{NA_REAL, NA_REAL} : COMPLEX_ELT(data_, 0);
  }

  double real() const noexcept { return static_cast<Rcomplex>(*this).r; }

  double imag() const noexcept { return static_cast<Rcomplex>(*this).i; }

  bool is_na() const noexcept { return detail::complex_is_na(*this); }

  bool operator==(const r_complex& rhs) const noexcept {
    return detail::complex_equal(*this, rhs);
  }

  bool operator!=(const r_complex& rhs) const noexcept { return !(*this == rhs); }

  r_complex& operator+=(const r_complex& rhs) {
    const Rcomplex a = *this, b = rhs;
    *this = r_complex(a.r + b.r, a.i + b.i);
    return *this;
  }

  r_complex& operator-=(const r_complex& rhs) {
    const Rcomplex a = *this, b = rhs;
    *this = r_complex(a.r - b.r, a.i - b.i);
    return *this;
  }

  r_complex& operator*=(const r_complex& rhs) {
    std::complex<double> lhs = *this;
    lhs *= static_cast<std::complex<double>>(rhs);
    *this = r_complex(lhs.real(), lhs.imag());
    return *this;
  }

  r_complex& operator/=(const r_complex& rhs) {
    std::complex<double> lhs = *this;
    lhs /= static_cast<std::complex<double>>(rhs);
    *this = r_complex(lhs.real(), lhs.imag());
    return *this;
  }

  friend r_complex operator+(r_complex lhs, const r_complex& rhs) { return lhs += rhs; }
  friend r_complex operator-(r_complex lhs, const r_complex& rhs) { return lhs -= rhs; }
  friend r_complex operator*(r_complex lhs, const r_complex& rhs) { return lhs *= rhs; }
  friend r_complex operator/(r_complex lhs, const r_complex& rhs) { return lhs /= rhs; }

 private:
  sexp data_ = R_NilValue;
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
