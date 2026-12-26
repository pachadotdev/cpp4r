#pragma once

#include <string>  // for string, basic_string
#include <utility>

#include "cpp4r/R.hpp"            // for R_xlen_t, SEXP, SEXPREC, LONG_VECTOR_SUPPORT
#include "cpp4r/cpp_version.hpp"  // for CPP4R_HAS_CXX17
#include "cpp4r/list.hpp"         // for list

#if CPP4R_HAS_CXX17
#include <string_view>
#endif

namespace cpp4r {

namespace writable {
template <typename T>
class list_of;
}

template <typename T>
class list_of : public list {
  static writable::list finish(writable::list& data) {
    static_cast<void>(static_cast<SEXP>(data));
    return std::move(data);
  }

 public:
  list_of(const list& data) : list(data) {}

  template <typename U>
  list_of(writable::list_of<U>&& data) : list(finish(data)) {}

#ifdef LONG_VECTOR_SUPPORT
  T operator[](const int pos) const { return operator[](static_cast<R_xlen_t>(pos)); }
#endif

  T operator[](const R_xlen_t pos) const { return list::operator[](pos); }

  T operator[](const char* pos) const { return list::operator[](pos); }

  T operator[](const std::string& pos) const { return list::operator[](pos.c_str()); }

#if CPP4R_HAS_CXX17
  // C++17+: accept string_view directly, avoiding a temporary std::string
  T operator[](std::string_view pos) const { return list::operator[](r_string(pos)); }
#endif
};

namespace writable {
template <typename T>
class list_of : public writable::list {
 public:
  list_of(const list& data) : writable::list(data) {}
  list_of(R_xlen_t n) : writable::list(n) {}

  class proxy {
   private:
    writable::list::proxy data_;

   public:
    proxy(const writable::list::proxy& data) : data_(data) {}

    operator T() const { return static_cast<SEXP>(*this); }
    operator SEXP() const { return static_cast<SEXP>(data_); }
#ifdef LONG_VECTOR_SUPPORT
    typename T::reference operator[](int pos) { return static_cast<T>(data_)[pos]; }
#endif
    typename T::reference operator[](R_xlen_t pos) { return static_cast<T>(data_)[pos]; }
    typename T::reference operator[](const char* pos) {
      return static_cast<T>(data_)[pos];
    }
    typename T::reference operator[](const std::string& pos) {
      return static_cast<T>(data_)[pos];
    }
#if CPP4R_HAS_CXX17
    // C++17+: accept string_view directly, avoiding a temporary std::string
    typename T::reference operator[](std::string_view pos) {
      return static_cast<T>(data_)[r_string(pos)];
    }
#endif
    proxy& operator=(const T& rhs) {
      data_ = rhs;

      return *this;
    }
  };

#ifdef LONG_VECTOR_SUPPORT
  proxy operator[](int pos) {
    return {writable::list::operator[](static_cast<R_xlen_t>(pos))};
  }
#endif

  proxy operator[](R_xlen_t pos) { return writable::list::operator[](pos); }

  proxy operator[](const char* pos) { return {writable::list::operator[](pos)}; }

  proxy operator[](const std::string& pos) {
    return writable::list::operator[](pos.c_str());
  }
#if CPP4R_HAS_CXX17
  // C++17+: accept string_view directly, avoiding a temporary std::string
  proxy operator[](std::string_view pos) {
    return {writable::list::operator[](r_string(pos))};
  }
#endif
};
}  // namespace writable

}  // namespace cpp4r
