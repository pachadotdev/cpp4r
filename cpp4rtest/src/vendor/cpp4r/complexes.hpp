#pragma once

#include <cmath>
#include <complex>
#include <initializer_list>

#include "cpp4r/R.hpp"
#include "cpp4r/as.hpp"
#include "cpp4r/protect.hpp"
#include "cpp4r/r_complex.hpp"
#include "cpp4r/r_vector.hpp"
#include "cpp4r/sexp.hpp"

#ifndef SET_COMPLEX_ELT
#define SET_COMPLEX_ELT(x, i, v) (COMPLEX(x)[i] = v)
#endif

namespace cpp4r {

template <>
inline SEXPTYPE r_vector<r_complex>::get_sexptype() {
  return CPLXSXP;
}

template <>
inline typename r_vector<r_complex>::underlying_type r_vector<r_complex>::get_elt(
    SEXP x, R_xlen_t i) {
  return COMPLEX_ELT(x, i);
}

template <>
inline typename r_vector<r_complex>::underlying_type* r_vector<r_complex>::get_p(
    bool is_altrep, SEXP data) {
  return is_altrep ? nullptr : COMPLEX(data);
}

template <>
inline typename r_vector<r_complex>::underlying_type const*
r_vector<r_complex>::get_const_p(bool is_altrep, SEXP data) {
  // No `COMPLEX_OR_NULL` exists in the R API; mirror the strings.hpp pattern.
  return is_altrep ? nullptr : COMPLEX(data);
}

template <>
inline R_xlen_t r_vector<r_complex>::get_region(SEXP x, R_xlen_t i, R_xlen_t n,
                                                typename r_vector::underlying_type* buf) {
  return COMPLEX_GET_REGION(x, i, n, buf);
}

template <>
inline bool r_vector<r_complex>::generic_const_iterator::use_buf(bool is_altrep) {
  return is_altrep;
}

typedef r_vector<r_complex> complexes;

// Read a complex element without allocating a scalar R object.
CPP4R_NODISCARD inline Rcomplex complex_value_at(const complexes& x, R_xlen_t i) {
  if (i < 0 || i >= x.size()) throw std::out_of_range("Complex index out of bounds");
  const Rcomplex* values = x.data_ptr();
  if (CPP4R_LIKELY(values != nullptr)) return values[i];
  return safe[COMPLEX_ELT](x.data(), i);
}

namespace writable {

template <>
inline void r_vector<r_complex>::set_elt(
    SEXP x, R_xlen_t i, typename cpp4r::r_vector<r_complex>::underlying_type value) {
  COMPLEX(x)[i] = value;
}

inline bool operator==(const r_vector<r_complex>::proxy& lhs, r_complex rhs) {
  return static_cast<r_complex>(lhs) == rhs;
}

inline bool operator!=(const r_vector<r_complex>::proxy& lhs, r_complex rhs) {
  return !(lhs == rhs);
}

typedef r_vector<r_complex> complexes;

}  // namespace writable

inline complexes as_complexes(SEXP x) {
  SEXPTYPE type = detail::r_typeof(x);
  if (type == CPLXSXP) return complexes(x);

  if (type == INTSXP) {
    R_xlen_t len = Rf_xlength(x);
    writable::complexes ret(len);
    Rcomplex* CPP4R_RESTRICT dst = COMPLEX(ret.data());
    auto convert = [dst](const int* src, R_xlen_t offset, R_xlen_t n) {
      for (R_xlen_t i = 0; i < n; ++i) {
        dst[offset + i] = src[i] == NA_INTEGER
                              ? Rcomplex{NA_REAL, NA_REAL}
                              : Rcomplex{static_cast<double>(src[i]), 0.0};
      }
    };
    detail::convert_regions(x, len, INTEGER_OR_NULL(x), INTEGER_GET_REGION, convert);
    return ret;
  }

  throw type_error(CPLXSXP, type);
}

class complex_vector {
 public:
  explicit complex_vector(SEXP x) : data_(COMPLEX(x)), size_(Rf_length(x)) {}
  std::complex<double> operator[](R_xlen_t i) const { return {data_[i].r, data_[i].i}; }
  size_t size() const { return size_; }

 private:
  Rcomplex* data_;
  size_t size_;
};

template <typename T>
inline std::complex<T>& operator+=(std::complex<T>& lhs, const cpp4r::r_complex& rhs) {
  const Rcomplex value = rhs;
  lhs.real(lhs.real() + value.r);
  lhs.imag(lhs.imag() + value.i);
  return lhs;
}

CPP4R_NODISCARD inline std::complex<double> sum_complex(const complexes& x) {
  const Rcomplex* values = x.data_ptr();
  if (values != nullptr && !x.is_altrep()) {
    double real = 0., imag = 0.;
    for (R_xlen_t i = 0; i < x.size(); ++i) {
      real += values[i].r;
      imag += values[i].i;
    }
    if (std::isfinite(real) && std::isfinite(imag)) return {real, imag};
  }

  // A non-finite accumulator needs the scalar path for NA/NaN payloads.
  std::complex<double> sum{0., 0.};
  for (const auto& value : x) sum += value;
  return sum;
}

template <>
inline bool operator==(const r_vector<r_complex>& lhs,
                       const r_vector<r_complex>& rhs) noexcept {
  if (lhs.size() != rhs.size()) return false;
  const Rcomplex* x = lhs.data_ptr();
  const Rcomplex* y = rhs.data_ptr();
  if (x == nullptr || y == nullptr) {
    return std::equal(lhs.begin(), lhs.end(), rhs.begin());
  }
  for (R_xlen_t i = 0; i < lhs.size(); ++i) {
    if (!detail::complex_equal(x[i], y[i])) return false;
  }
  return true;
}

template <>
inline bool operator!=(const r_vector<r_complex>& lhs,
                       const r_vector<r_complex>& rhs) noexcept {
  return !(lhs == rhs);
}

}  // namespace cpp4r
