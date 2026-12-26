#pragma once

#include <stddef.h>  // for size_t

#include <initializer_list>  // for initializer_list

#include "cpp4r/R.hpp"     // for SEXP, SEXPREC, literals
#include "cpp4r/as.hpp"    // for as_sexp
#include "cpp4r/sexp.hpp"  // for sexp

namespace cpp4r {
class named_arg {
 public:
  explicit named_arg(const char* name) : name_(name), value_(R_NilValue) {}

  // cpp4r objects are taken by value so writable vectors are still copied (an element
  // must not alias a vector the caller keeps writing to). Other values, such as standard
  // containers, are only read, so they are taken by reference to avoid copying them.
  template <typename T, enable_if_convertible_to_sexp<T, int> = 0>
  explicit named_arg(const char* name, T value) : name_(name), value_(as_sexp(value)) {}

  template <typename T, disable_if_convertible_to_sexp<T, int> = 0>
  explicit named_arg(const char* name, const T& value)
      : name_(name), value_(as_sexp(value)) {}

  named_arg& operator=(std::initializer_list<int> il) {
    value_ = as_sexp(il);
    return *this;
  }

  template <typename T, enable_if_convertible_to_sexp<T, int> = 0>
  named_arg& operator=(T rhs) {
    value_ = as_sexp(rhs);
    return *this;
  }

  template <typename T, disable_if_convertible_to_sexp<T, int> = 0>
  named_arg& operator=(const T& rhs) {
    value_ = as_sexp(rhs);
    return *this;
  }

  template <typename T>
  named_arg& operator=(std::initializer_list<T> rhs) {
    value_ = as_sexp(rhs);
    return *this;
  }

  const char* name() const noexcept { return name_; }
  SEXP value() const noexcept { return value_; }

 private:
  const char* name_;
  sexp value_;
};

namespace literals {

inline named_arg operator""_nm(const char* name, std::size_t) { return named_arg(name); }

}  // namespace literals

using namespace literals;

}  // namespace cpp4r
