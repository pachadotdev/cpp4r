#pragma once

#include <cstring>           // for strcmp
#include <initializer_list>  // for initializer_list
#include <string>            // for string, basic_string

// C++17+: std::string_view for zero-cost attribute name passing
#if CPP4R_HAS_CXX17
#include <string_view>
#endif

#include "cpp4r/R.hpp"        // for R’s C interface (e.g., for SEXP)
#include "cpp4r/as.hpp"       // for as_sexp
#include "cpp4r/protect.hpp"  // for protect, safe, protect::function

namespace cpp4r {

class sexp;

namespace detail {

// R's preinstalled symbols for common attribute names, or nullptr for any other name.
inline SEXP attribute_symbol(const char* name) noexcept {
  switch (name[0]) {
    case 'n':
      if (std::strcmp(name, "names") == 0) return R_NamesSymbol;
      break;
    case 'c':
      if (std::strcmp(name, "class") == 0) return R_ClassSymbol;
      break;
    case 'd':
      if (std::strcmp(name, "dim") == 0) return R_DimSymbol;
      if (std::strcmp(name, "dimnames") == 0) return R_DimNamesSymbol;
      break;
    case 'r':
      if (std::strcmp(name, "row.names") == 0) return R_RowNamesSymbol;
      break;
    case 'l':
      if (std::strcmp(name, "levels") == 0) return R_LevelsSymbol;
      break;
    case 't':
      if (std::strcmp(name, "tsp") == 0) return R_TspSymbol;
      break;
  }
  return nullptr;
}

// Avoids an unwind context and a symbol table lookup for common attribute names.
inline SEXP install_attribute(const char* name) {
  const SEXP symbol = attribute_symbol(name);
  return symbol != nullptr ? symbol : safe[Rf_install](name);
}

}  // namespace detail

template <typename T>
class attribute_proxy {
 private:
  const T& parent_;
  SEXP symbol_;

 public:
  attribute_proxy(const T& parent, const char* index)
      : parent_(parent), symbol_(detail::install_attribute(index)) {}

  attribute_proxy(const T& parent, const std::string& index)
      : parent_(parent), symbol_(detail::install_attribute(index.c_str())) {}

#if CPP4R_HAS_CXX17
  // C++17+: accept string_view directly, avoiding a temporary std::string at call sites
  attribute_proxy(const T& parent, std::string_view index)
      : parent_(parent), symbol_(detail::install_attribute(std::string(index).c_str())) {}
#endif

  attribute_proxy(const T& parent, SEXP index) : parent_(parent), symbol_(index) {}

  // cpp4r objects are taken by value so writable vectors are still copied (the attribute
  // must not alias a vector the caller keeps writing to). Other values, such as standard
  // containers, are only read, so they are taken by reference to avoid copying them.
  template <typename C, enable_if_convertible_to_sexp<C, int> = 0>
  attribute_proxy& operator=(C rhs) {
    SEXP value = PROTECT(as_sexp(rhs));
    Rf_setAttrib(parent_.data(), symbol_, value);
    UNPROTECT(1);
    return *this;
  }

  template <typename C, disable_if_convertible_to_sexp<C, int> = 0>
  attribute_proxy& operator=(const C& rhs) {
    SEXP value = PROTECT(as_sexp(rhs));
    Rf_setAttrib(parent_.data(), symbol_, value);
    UNPROTECT(1);
    return *this;
  }

  template <typename C>
  attribute_proxy& operator=(std::initializer_list<C> rhs) {
    SEXP value = PROTECT(as_sexp(rhs));
    Rf_setAttrib(parent_.data(), symbol_, value);
    UNPROTECT(1);
    return *this;
  }

  operator SEXP() const { return safe[Rf_getAttrib](parent_.data(), symbol_); }
};

}  // namespace cpp4r
