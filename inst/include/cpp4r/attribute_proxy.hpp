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

inline bool attribute_matches(const char* name, const char* literal) noexcept {
  return std::strcmp(name, literal) == 0;
}

#if CPP4R_HAS_CXX17
inline bool attribute_matches(std::string_view name, const char* literal) noexcept {
  return name == literal;
}
#endif

// R's preinstalled symbols for common attribute names, or nullptr for any other name.
template <typename Name>
inline SEXP attribute_symbol(Name name) noexcept {
  switch (name[0]) {
    case 'n':
      if (attribute_matches(name, "names")) return R_NamesSymbol;
      break;
    case 'c':
      if (attribute_matches(name, "class")) return R_ClassSymbol;
      break;
    case 'd':
      if (attribute_matches(name, "dim")) return R_DimSymbol;
      if (attribute_matches(name, "dimnames")) return R_DimNamesSymbol;
      break;
    case 'r':
      if (attribute_matches(name, "row.names")) return R_RowNamesSymbol;
      break;
    case 'l':
      if (attribute_matches(name, "levels")) return R_LevelsSymbol;
      break;
    case 't':
      if (attribute_matches(name, "tsp")) return R_TspSymbol;
      break;
  }
  return nullptr;
}

// Avoids an unwind context and a symbol table lookup for common attribute names.
inline SEXP install_attribute(const char* name) {
  const SEXP symbol = attribute_symbol(name);
  return symbol != nullptr ? symbol : safe[Rf_install](name);
}

#if CPP4R_HAS_CXX17
inline SEXP install_attribute(std::string_view name) {
  const SEXP symbol = name.empty() ? nullptr : attribute_symbol(name);
  return symbol != nullptr ? symbol : safe[Rf_install](std::string(name).c_str());
}
#endif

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
      : parent_(parent), symbol_(detail::install_attribute(index)) {}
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
