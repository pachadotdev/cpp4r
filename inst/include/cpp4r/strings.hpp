#pragma once

#include <initializer_list>
#include <string>
#include <vector>

#include "cpp4r/R.hpp"
#include "cpp4r/as.hpp"
#include "cpp4r/attribute_proxy.hpp"
#include "cpp4r/named_arg.hpp"
#include "cpp4r/protect.hpp"
#include "cpp4r/r_string.hpp"
#include "cpp4r/r_vector.hpp"
#include "cpp4r/sexp.hpp"

namespace cpp4r {

template <>
inline SEXPTYPE r_vector<r_string>::get_sexptype() {
  return STRSXP;
}

template <>
inline typename r_vector<r_string>::underlying_type r_vector<r_string>::get_elt(
    SEXP x, R_xlen_t i) {
  return STRING_ELT(x, i);
}

template <>
inline typename r_vector<r_string>::underlying_type* r_vector<r_string>::get_p(bool,
                                                                               SEXP) {
  return nullptr;
}

template <>
inline typename r_vector<r_string>::underlying_type const*
r_vector<r_string>::get_const_p(bool is_altrep, SEXP data) {
  return is_altrep ? nullptr : STRING_PTR_RO(data);
}

template <>
inline void r_vector<r_string>::get_region(SEXP x, R_xlen_t i, R_xlen_t n,
                                           typename r_vector::underlying_type* buf) {
  (void)x;
  (void)i;
  (void)n;
  (void)buf;
  cpp4r::stop("Unreachable!");
}

template <>
inline bool r_vector<r_string>::const_iterator::use_buf(bool is_altrep) {
  (void)is_altrep;
  return false;
}

typedef r_vector<r_string> strings;

namespace writable {

template <>
inline void r_vector<r_string>::set_elt(
    SEXP x, R_xlen_t i, typename r_vector<r_string>::underlying_type value) {
  SET_STRING_ELT(x, i, value);
}

template <>
template <typename U, typename std::enable_if<std::is_same<U, r_string>::value>::type*>
inline void r_vector<r_string>::push_back(const std::string& value) {
  ensure_capacity();
  set_elt(this->data_, this->length_,
          Rf_mkCharLenCE(value.c_str(), value.size(), CE_UTF8));
  ++this->length_;
}

#if CPP4R_HAS_CXX17
// C++17+: push_back from string_view avoids constructing a temporary std::string
template <>
template <typename U, typename std::enable_if<std::is_same<U, r_string>::value>::type*>
inline void r_vector<r_string>::push_back(std::string_view value) {
  ensure_capacity();
  set_elt(this->data_, this->length_,
          Rf_mkCharLenCE(value.data(), static_cast<int>(value.size()), CE_UTF8));
  ++this->length_;
}
#endif

inline bool operator==(const r_vector<r_string>::proxy& lhs, r_string rhs) {
  return static_cast<r_string>(lhs).operator==(static_cast<std::string>(rhs).c_str());
}

inline SEXP alloc_or_copy(const SEXP data) {
  switch (detail::r_typeof(data)) {
    case CHARSXP:
      return safe[Rf_ScalarString](data);
    case STRSXP:
      return safe[Rf_shallow_duplicate](data);
    default:
      throw type_error(STRSXP, detail::r_typeof(data));
  }
}

inline SEXP alloc_if_charsxp(const SEXP data) {
  switch (detail::r_typeof(data)) {
    case CHARSXP:
      return safe[Rf_ScalarString](data);
    case STRSXP:
      return data;
    default:
      throw type_error(STRSXP, detail::r_typeof(data));
  }
}

template <>
inline r_vector<r_string>::r_vector(const SEXP& data)
    : cpp4r::r_vector<r_string>(alloc_or_copy(data)), capacity_(this->length_) {}

template <>
inline r_vector<r_string>::r_vector(SEXP&& data)
    : cpp4r::r_vector<r_string>(alloc_if_charsxp(data)), capacity_(this->length_) {}

template <>
inline r_vector<r_string>::r_vector(std::initializer_list<r_string> il)
    : cpp4r::r_vector<r_string>(safe[Rf_allocVector](STRSXP, il.size())),
      capacity_(il.size()) {
  unwind_protect([&] {
    auto it = il.begin();
    for (R_xlen_t i = 0; i < this->capacity_; ++i, ++it) {
      typename r_vector<r_string>::underlying_type elt =
          static_cast<typename r_vector<r_string>::underlying_type>(*it);
      if (elt == NA_STRING) {
        set_elt(this->data_, i, elt);
      } else {
        set_elt(this->data_, i, Rf_mkCharCE(Rf_translateCharUTF8(elt), CE_UTF8));
      }
    }
  });
}

typedef r_vector<r_string> strings;

// Build a writable character vector directly from UTF-8 C strings.
CPP4R_NODISCARD inline strings strings_from_utf8(std::initializer_list<const char*> x) {
  for (const char* value : x) {
    if (value == nullptr) throw std::invalid_argument("Null UTF-8 string");
  }
  return strings(as_sexp(x));
}

// Assign a contiguous range with the same UTF-8 conversion as the string proxy.
inline void assign_utf8(strings& dst, R_xlen_t offset,
                        const std::vector<std::string>& values) {
  if (offset < 0 || offset > dst.size() ||
      values.size() > static_cast<size_t>(dst.size() - offset)) {
    throw std::out_of_range("UTF-8 assignment exceeds the string vector bounds");
  }
  if (values.empty()) return;

  const SEXP data = dst.data();
  const bool altrep = ALTREP(data);
  unwind_protect([&] {
    for (const auto& value : values) {
      SEXP ch = Rf_mkCharCE(value.c_str(), CE_UTF8);
      if (altrep) PROTECT(ch);
      SET_STRING_ELT(data, offset++, ch);
      if (altrep) UNPROTECT(1);
    }
  });
}

template <typename T>
inline void r_vector<T>::push_back(const named_arg& value) {
  push_back(value.value());
  unwind_protect([&] {
    SEXP name = PROTECT(Rf_mkCharCE(value.name(), CE_UTF8));
    SEXP names = PROTECT(Rf_getAttrib(data_, R_NamesSymbol));
    const R_xlen_t index = length_ - 1;
    const R_xlen_t size = Rf_xlength(names);

    // Names can be shared independently of the vector, e.g. after a shallow copy.
    if (size == capacity_ && !MAYBE_SHARED(data_) && !MAYBE_SHARED(names) &&
        !is_altrep_ && !ALTREP(names) && Rf_getAttrib(data_, R_DimSymbol) == R_NilValue) {
      SET_STRING_ELT(names, index, name);
    } else {
      SEXP copy = PROTECT(names == R_NilValue ? Rf_allocVector(STRSXP, capacity_)
                          : size == capacity_ ? Rf_shallow_duplicate(names)
                                              : resize_names(names, capacity_));
      SET_STRING_ELT(copy, index, name);
      Rf_setAttrib(data_, R_NamesSymbol, copy);
      UNPROTECT(1);
    }
    UNPROTECT(2);
  });
}

}  // namespace writable

}  // namespace cpp4r
