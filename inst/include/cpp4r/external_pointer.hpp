#pragma once

#include <cstddef>      // for nullptr_t, NULL
#include <memory>       // for bad_weak_ptr
#include <type_traits>  // for add_lvalue_reference
#include <utility>      // for move

#include "cpp4r/R.hpp"         // for SEXP, SEXPREC, R_NilValue
#include "cpp4r/protect.hpp"   // for protect, safe, protect::function
#include "cpp4r/r_bool.hpp"    // for r_bool
#include "cpp4r/r_vector.hpp"  // for type_error
#include "cpp4r/sexp.hpp"      // for sexp

namespace cpp4r {

template <typename T>
void default_deleter(T* obj) {
  delete obj;
}

template <typename T, void Deleter(T*) = default_deleter<T>>
class external_pointer {
 private:
  sexp data_ = R_NilValue;

  static SEXP valid_type(SEXP data) {
    // Pacha: Allow nullable external_pointer (#312)
    if (data == R_NilValue) {
      return data;
    }
    if (detail::r_typeof(data) != EXTPTRSXP) {
      throw type_error(EXTPTRSXP, detail::r_typeof(data));
    }

    return data;
  }

  static void r_deleter(SEXP p) {
    if (detail::r_typeof(p) != EXTPTRSXP) return;

    T* ptr = static_cast<T*>(R_ExternalPtrAddr(p));

    if (ptr == nullptr) {
      return;
    }

    R_ClearExternalPtr(p);

    Deleter(ptr);
  }

  // One unwind context for the allocation and the finalizer registration (which
  // allocates a weak reference and so can also fail).
  static SEXP make(T* p, bool use_deleter, bool finalize_on_exit) {
    return unwind_protect([&] {
      SEXP out = PROTECT(R_MakeExternalPtr((void*)p, R_NilValue, R_NilValue));
      if (use_deleter) {
        R_RegisterCFinalizerEx(out, r_deleter, finalize_on_exit ? TRUE : FALSE);
      }
      UNPROTECT(1);
      return out;
    });
  }

 public:
  using pointer = T*;

  external_pointer() noexcept {}
  external_pointer(std::nullptr_t) noexcept {}

  external_pointer(SEXP data) : data_(valid_type(data)) {}

  external_pointer(pointer p, bool use_deleter = true, bool finalize_on_exit = true)
      : data_(make(p, use_deleter, finalize_on_exit)) {}

  // R's duplicate() returns external pointers unchanged, so copies share the handle.
  external_pointer(const external_pointer& rhs) : data_(rhs.data_) {}

  // Moves transfer the protected handle: no allocation, and the finalizer stays attached.
  external_pointer(external_pointer&& rhs) noexcept : data_(std::move(rhs.data_)) {}

  external_pointer& operator=(external_pointer&& rhs) noexcept {
    if (this != &rhs) {
      sexp old(std::move(data_));
      data_ = std::move(rhs.data_);
      // Like reset(): eagerly delete the previous pointee unless it is the same object.
      if (old.data() != data_.data()) r_deleter(old);
    }
    return *this;
  }

  external_pointer& operator=(std::nullptr_t) noexcept {
    reset();
    return *this;
  }

  operator SEXP() const noexcept { return data_; }

  pointer get() const noexcept {
    pointer addr = static_cast<T*>(R_ExternalPtrAddr(data_));
    if (addr == nullptr) {
      return nullptr;
    }
    return addr;
  }

  typename std::add_lvalue_reference<T>::type operator*() {
    pointer addr = get();
    if (addr == nullptr) {
      throw std::bad_weak_ptr();
    }
    return *get();
  }

  pointer operator->() const {
    pointer addr = get();
    if (addr == nullptr) {
      throw std::bad_weak_ptr();
    }
    return get();
  }

  pointer release() noexcept {
    if (get() == nullptr) {
      return nullptr;
    }
    pointer ptr = get();
    R_ClearExternalPtr(data_);

    return ptr;
  }

  void reset(pointer ptr = pointer()) {
    SEXP old_data = data_;
    data_ = safe[R_MakeExternalPtr]((void*)ptr, R_NilValue, R_NilValue);
    r_deleter(old_data);
  }

  void swap(external_pointer& other) noexcept {
    SEXP tmp = other.data_;
    other.data_ = data_;
    data_ = tmp;
  }

  // Pacha: Support nullable external_pointer (#312)
  operator bool() const noexcept { return data_ != R_NilValue; }
};

template <class T, void Deleter(T*)>
void swap(external_pointer<T, Deleter>& lhs, external_pointer<T, Deleter>& rhs) noexcept {
  lhs.swap(rhs);
}

template <class T, void Deleter(T*)>
bool operator==(const external_pointer<T, Deleter>& x,
                const external_pointer<T, Deleter>& y) {
  return x.data_ == y.data_;
}

template <class T, void Deleter(T*)>
bool operator!=(const external_pointer<T, Deleter>& x,
                const external_pointer<T, Deleter>& y) {
  return x.data_ != y.data_;
}

template <class T, void Deleter(T*)>
bool operator<(const external_pointer<T, Deleter>& x,
               const external_pointer<T, Deleter>& y) {
  return x.data_ < y.data_;
}

template <class T, void Deleter(T*)>
bool operator<=(const external_pointer<T, Deleter>& x,
                const external_pointer<T, Deleter>& y) {
  return x.data_ <= y.data_;
}

template <class T, void Deleter(T*)>
bool operator>(const external_pointer<T, Deleter>& x,
               const external_pointer<T, Deleter>& y) {
  return x.data_ > y.data_;
}

template <class T, void Deleter(T*)>
bool operator>=(const external_pointer<T, Deleter>& x,
                const external_pointer<T, Deleter>& y) {
  return x.data_ >= y.data_;
}

}  // namespace cpp4r
