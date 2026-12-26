#pragma once

#include <initializer_list>

#include "cpp4r/R.hpp"
#include "cpp4r/attribute_proxy.hpp"
#include "cpp4r/protect.hpp"
#include "cpp4r/r_string.hpp"
#include "cpp4r/r_vector.hpp"
#include "cpp4r/sexp.hpp"

namespace cpp4r {

template <>
inline SEXPTYPE r_vector<SEXP>::get_sexptype() {
  return VECSXP;
}

template <>
inline typename r_vector<SEXP>::underlying_type r_vector<SEXP>::get_elt(SEXP x,
                                                                        R_xlen_t i) {
  return VECTOR_ELT(x, i);
}

template <>
inline typename r_vector<SEXP>::underlying_type* r_vector<SEXP>::get_p(bool, SEXP) {
  return nullptr;
}

template <>
inline typename r_vector<SEXP>::underlying_type const* r_vector<SEXP>::get_const_p(
    bool is_altrep, SEXP data) {
  if (is_altrep) return nullptr;
#if defined(R_VERSION) && R_VERSION >= R_Version(4, 5, 0)
  return VECTOR_PTR_RO(data);
#else
  return nullptr;
#endif
}

template <>
inline SEXP r_vector<SEXP>::get_oob() {
  return R_NilValue;
}

template <>
inline R_xlen_t r_vector<SEXP>::get_region(SEXP x, R_xlen_t i, R_xlen_t n,
                                           typename r_vector::underlying_type* buf) {
  (void)x;
  (void)i;
  (void)n;
  (void)buf;
  cpp4r::stop("Unreachable!");
}

template <>
inline bool r_vector<SEXP>::const_iterator::use_buf(bool is_altrep) {
  (void)is_altrep;
  return false;
}

typedef r_vector<SEXP> list;

namespace writable {

template <>
inline void r_vector<SEXP>::set_elt(SEXP x, R_xlen_t i,
                                    typename r_vector::underlying_type value) {
  SET_VECTOR_ELT(x, i, value);
}

template <>
inline r_vector<SEXP>::r_vector(std::initializer_list<named_arg> il)
    : r_vector(unwind_protect([&] {
                 const R_xlen_t size = il.size();
                 SEXP data = PROTECT(Rf_allocVector(VECSXP, size));
                 SEXP names = PROTECT(Rf_allocVector(STRSXP, size));
                 R_xlen_t i = 0;
                 for (const auto& arg : il) {
                   SET_VECTOR_ELT(data, i, arg.value());
                   SET_STRING_ELT(names, i++, Rf_mkCharCE(arg.name(), CE_UTF8));
                 }
                 Rf_setAttrib(data, R_NamesSymbol, names);
                 UNPROTECT(2);
                 return data;
               }),
               fresh_allocation_tag{}) {}

template <>
inline void r_vector<SEXP>::push_back(const named_arg& value) {
  ensure_capacity();
  unwind_protect([&] {
    SEXP names = PROTECT(Rf_getAttrib(data_, R_NamesSymbol));
    SEXP name = PROTECT(Rf_mkCharCE(value.name(), CE_UTF8));
    const R_xlen_t size = Rf_xlength(names);

    // Names may be shared even when the list is not.
    if (size == capacity_ && !is_altrep_ && !ALTREP(names) && !MAYBE_SHARED(data_) &&
        !MAYBE_SHARED(names) && Rf_getAttrib(data_, R_DimSymbol) == R_NilValue) {
      SET_VECTOR_ELT(data_, length_, value.value());
      SET_STRING_ELT(names, length_, name);
    } else {
      SEXP copy = PROTECT(names == R_NilValue ? Rf_allocVector(STRSXP, capacity_)
                          : size == capacity_ ? Rf_shallow_duplicate(names)
                                              : resize_names(names, capacity_));
      SET_STRING_ELT(copy, length_, name);
      Rf_setAttrib(data_, R_NamesSymbol, copy);
      SET_VECTOR_ELT(data_, length_, value.value());
      UNPROTECT(1);
    }
    UNPROTECT(2);
  });
  ++length_;
}

template <>
template <typename U>
inline r_vector<SEXP>::proxy& r_vector<SEXP>::proxy::operator=(const U& rhs) {
  set(as_sexp(rhs));
  return *this;
}

typedef r_vector<SEXP> list;

}  // namespace writable

}  // namespace cpp4r
