#pragma once

#include <cstring>
#include <string>
#include <type_traits>

// C++17+: std::string_view for zero-cost string argument passing
#if CPP4R_HAS_CXX17
#include <string_view>
#endif

#include "R_ext/Memory.h"
#include "cpp4r/R.hpp"
#include "cpp4r/as.hpp"
#include "cpp4r/protect.hpp"
#include "cpp4r/sexp.hpp"

namespace cpp4r {

class r_string {
 public:
  r_string() = default;
  r_string(SEXP data) noexcept : data_(data) {}
  r_string(const char* data) : data_(safe[Rf_mkCharCE](data, CE_UTF8)) {}
  r_string(const std::string& data)
      : data_(safe[Rf_mkCharLenCE](data.c_str(), data.size(), CE_UTF8)) {}

#if CPP4R_HAS_CXX17
  // C++17+: construct directly from a string_view, avoiding a temporary std::string
  r_string(std::string_view data)
      : data_(safe[Rf_mkCharLenCE](data.data(), static_cast<int>(data.size()), CE_UTF8)) {
  }
#endif

  CPP4R_ALWAYS_INLINE operator SEXP() const noexcept { return data_; }
  CPP4R_ALWAYS_INLINE operator sexp() const noexcept { return data_; }

  operator std::string() const {
    if (const char* utf8 = detail::utf8_char_or_null(data_)) {
      return std::string(utf8, static_cast<size_t>(Rf_xlength(data_)));
    }
    // `Rf_xlength(CHARSXP)` returns the byte length of the original string,
    // not the (possibly different) UTF-8 length, so don't `reserve` based on
    // it -- `assign` performs a single allocation sized correctly. The
    // `vmaxget`/`vmaxset` pair is required because `Rf_translateCharUTF8`
    // can use R's transient storage when re-encoding non-UTF-8 inputs.
    std::string res;
    void* vmax = vmaxget();
    unwind_protect([&] { res.assign(Rf_translateCharUTF8(data_)); });
    vmaxset(vmax);
    return res;
  }

  bool operator==(const r_string& rhs) const noexcept {
    return data_.data() == rhs.data_.data();
  }
  bool operator==(const SEXP rhs) const noexcept { return data_.data() == rhs; }
  bool operator==(const char* rhs) const {
    if (const char* utf8 = detail::utf8_char_or_null(data_)) {
      return std::strcmp(utf8, rhs) == 0;
    }
    return static_cast<std::string>(*this) == rhs;
  }
  bool operator==(const std::string& rhs) const {
    if (const char* utf8 = detail::utf8_char_or_null(data_)) return rhs == utf8;
    return static_cast<std::string>(*this) == rhs;
  }

#if CPP4R_HAS_CXX17
  // C++17+: compare against a string_view without allocating a temporary std::string
  bool operator==(std::string_view rhs) const {
    if (const char* utf8 = detail::utf8_char_or_null(data_)) {
      return std::string_view(utf8, static_cast<size_t>(Rf_xlength(data_))) == rhs;
    }
    return static_cast<std::string>(*this) == rhs;
  }
#endif

  CPP4R_NODISCARD R_xlen_t size() const noexcept { return Rf_xlength(data_); }

 private:
  sexp data_ = R_NilValue;
};

inline SEXP as_sexp(std::initializer_list<r_string> il) {
  const R_xlen_t size = il.size();
  return unwind_protect([&] {
    SEXP data = PROTECT(Rf_allocVector(STRSXP, size));
    auto it = il.begin();
    for (R_xlen_t i = 0; i < size; ++i, ++it) {
      SET_STRING_ELT(data, i, detail::utf8_charsxp(*it));
    }
    UNPROTECT(1);
    return data;
  });
}

template <typename T, typename R = void>
using enable_if_r_string = enable_if_t<std::is_same<T, cpp4r::r_string>::value, R>;

template <typename T>
enable_if_r_string<T, SEXP> as_sexp(const T& from) {
  const SEXP str = from;
  return unwind_protect([&] {
    SEXP res = PROTECT(Rf_allocVector(STRSXP, 1));
    SET_STRING_ELT(res, 0, detail::utf8_charsxp(str));
    UNPROTECT(1);
    return res;
  });
}

template <>
inline r_string na() {
  return NA_STRING;
}

namespace traits {
template <>
struct get_underlying_type<r_string> {
  using type = SEXP;
};
}  // namespace traits

}  // namespace cpp4r
