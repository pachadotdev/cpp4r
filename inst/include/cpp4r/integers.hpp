#pragma once

#include <climits>
#include <initializer_list>

#include "R_ext/Arith.h"
#include "cpp4r/R.hpp"
#include "cpp4r/as.hpp"
#include "cpp4r/cpp_version.hpp"
#include "cpp4r/protect.hpp"
#include "cpp4r/r_bool.hpp"
#include "cpp4r/r_vector.hpp"
#include "cpp4r/sexp.hpp"

namespace cpp4r {

template <>
inline SEXPTYPE r_vector<int>::get_sexptype() {
  return INTSXP;
}

template <>
inline typename r_vector<int>::underlying_type r_vector<int>::get_elt(SEXP x,
                                                                      R_xlen_t i) {
  return INTEGER_ELT(x, i);
}

template <>
inline typename r_vector<int>::underlying_type* r_vector<int>::get_p(bool is_altrep,
                                                                     SEXP data) {
  // cpp4r uses `const T*` as the const_iterator type for primitive vectors,
  // so we must always return a contiguous, materialized pointer here. ALTREP
  // is materialized by INTEGER(); the lazy fast path lives in `get_const_p`
  // and in the chunked GET_REGION code in `as_integers`.
  (void)is_altrep;
  return INTEGER(data);
}

template <>
inline typename r_vector<int>::underlying_type const* r_vector<int>::get_const_p(
    bool is_altrep, SEXP data) {
  (void)is_altrep;
  return INTEGER_OR_NULL(data);
}

template <>
inline R_xlen_t r_vector<int>::get_region(SEXP x, R_xlen_t i, R_xlen_t n,
                                          typename r_vector::underlying_type* buf) {
  return INTEGER_GET_REGION(x, i, n, buf);
}

template <>
inline bool r_vector<int>::generic_const_iterator::use_buf(bool is_altrep) {
  return is_altrep;
}

typedef r_vector<int> integers;

namespace writable {

template <>
inline void r_vector<int>::set_elt(SEXP x, R_xlen_t i,
                                   typename r_vector::underlying_type value) {
  SET_INTEGER_ELT(x, i, value);
}

typedef r_vector<int> integers;

}  // namespace writable

template <>
inline int na() {
  return NA_INTEGER;
}

typedef r_vector<double> doubles;
typedef r_vector<r_bool> logicals;

inline integers as_integers(SEXP x) {
  SEXPTYPE type = detail::r_typeof(x);
  if (type == INTSXP) return integers(x);

  if (type == REALSXP) {
    R_xlen_t len = Rf_xlength(x);
    writable::integers ret(len);
    int* CPP4R_RESTRICT dst = INTEGER(ret.data());
    auto convert = [dst](const double* src, R_xlen_t offset, R_xlen_t n) {
      for (R_xlen_t i = 0; i < n; ++i) {
        const double value = src[i];
        // Check before casting: INT_MIN is reserved for R's missing value.
        if (value >= -INT_MAX && value <= INT_MAX) {
          const int result = static_cast<int>(value);
          if (result == value) {
            dst[offset + i] = result;
            continue;
          }
        } else if (ISNA(value)) {
          dst[offset + i] = NA_INTEGER;
          continue;
        }
        throw std::runtime_error("All elements must be integer-like");
      }
    };
    detail::convert_regions(x, len, REAL_OR_NULL(x), REAL_GET_REGION, convert);
    return ret;
  }

  if (type == LGLSXP) {
    R_xlen_t len = Rf_xlength(x);
    writable::integers ret(len);
    int* CPP4R_RESTRICT dst = INTEGER(ret.data());
    // R logicals use int storage and the same NA sentinel as integers.
    for (R_xlen_t i = 0; i < len;) {
      const R_xlen_t n = LOGICAL_GET_REGION(x, i, len - i, dst + i);
      if (n <= 0) throw std::runtime_error("Could not read vector region");
      i += n;
    }
    return ret;
  }

  throw type_error(INTSXP, type);
}

}  // namespace cpp4r
