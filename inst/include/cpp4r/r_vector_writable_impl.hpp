#pragma once

#include <limits>

#include "cpp4r/r_vector_fwd.hpp"

namespace cpp4r {
namespace writable {

template <typename T>
inline r_vector<T>::r_vector(const SEXP& data)
    : cpp4r::r_vector<T>(safe[Rf_shallow_duplicate](data)), capacity_(length_) {}

template <typename T>
inline r_vector<T>::r_vector(SEXP&& data)
    : cpp4r::r_vector<T>(data), capacity_(length_) {}

template <typename T>
inline r_vector<T>::r_vector(const SEXP& data, bool is_altrep)
    : cpp4r::r_vector<T>(safe[Rf_shallow_duplicate](data), is_altrep),
      capacity_(length_) {}

template <typename T>
inline r_vector<T>::r_vector(SEXP&& data, bool is_altrep)
    : cpp4r::r_vector<T>(data, is_altrep), capacity_(length_) {}

// Fast-path constructor for freshly allocated data
// Optimized for performance-critical paths like matrix allocation
// Preconditions:
//   - data was just allocated by Rf_allocVector/Rf_allocMatrix
//   - data is NOT ALTREP (fresh allocations never are)
//   - data is owned (no duplicate needed)
template <typename T>
CPP4R_ALWAYS_INLINE r_vector<T>::r_vector(SEXP data, fresh_allocation_tag)
    : r_vector(data, fresh_allocation_tag{}, Rf_xlength(data)) {}

template <typename T>
CPP4R_ALWAYS_INLINE r_vector<T>::r_vector(SEXP data, fresh_allocation_tag, R_xlen_t size)
    : cpp4r::r_vector<T>(), capacity_(size) {
  // Direct initialization bypassing parent constructor overhead
  data_ = data;
  protect_ = detail::store::insert(data);
  is_altrep_ = false;  // Fresh allocations are never ALTREP
  data_p_ = get_p(false, data);
  length_ = capacity_;
}

template <typename T>
inline r_vector<T>::r_vector(const r_vector& rhs) : cpp4r::r_vector<T>() {
  // We don't want to just pass through to the read-only constructor because we'd
  // have to convert to `SEXP` first, which could truncate, and then we'd still have
  // to shallow duplicate after that to really ensure we have a duplicate, which can
  // result in too many copies (#369).
  //
  // Instead we take control of setting all fields to try and only duplicate 1 time.
  // If there is extra capacity in the `rhs`, that is also copied over. Resist the urge
  // to try and trim the extra capacity during the duplication. We really do want to do a
  // shallow duplicate to ensure that ALL attributes are copied over, including `dim` and
  // `dimnames`, which would be lost if we instead used `reserve_data()` to do a combined
  // duplicate + possible truncate. This is important for the `matrix` class.
  data_ = safe[Rf_shallow_duplicate](rhs.data_);
  protect_ = detail::store::insert(data_);
  is_altrep_ = ALTREP(data_);
  data_p_ = (data_ == R_NilValue) ? nullptr : get_p(is_altrep_, data_);
  length_ = rhs.length_;
  capacity_ = rhs.capacity_;
}

template <typename T>
inline r_vector<T>::r_vector(r_vector&& rhs) noexcept
    // Move the base subobject directly: converting a writable vector truncates it.
    : cpp4r::r_vector<T>(static_cast<cpp4r::r_vector<T>&&>(rhs)),
      capacity_(rhs.capacity_) {
  rhs.capacity_ = 0;
}

template <typename T>
inline r_vector<T>::r_vector(const cpp4r::r_vector<T>& rhs)
    : cpp4r::r_vector<T>(safe[Rf_shallow_duplicate](rhs.data_)), capacity_(rhs.length_) {}

template <typename T>
inline r_vector<T>::r_vector(std::initializer_list<T> il)
    : cpp4r::r_vector<T>(safe[Rf_allocVector](get_sexptype(), il.size())),
      capacity_(il.size()) {
  const T* ptr = il.begin();

  if (data_p_ != nullptr) {
    for (R_xlen_t i = 0; i < capacity_; ++i) {
      data_p_[i] = static_cast<underlying_type>(ptr[i]);
    }
  } else {
    // Handles both the ALTREP and VECSXP cases
    for (R_xlen_t i = 0; i < capacity_; ++i) {
      set_elt(data_, i, static_cast<underlying_type>(ptr[i]));
    }
  }
}

template <typename T>
inline r_vector<T>::r_vector(std::initializer_list<named_arg> il)
    : cpp4r::r_vector<T>(safe[Rf_allocVector](get_sexptype(), il.size())),
      capacity_(il.size()) {
  auto it = il.begin();

  // SAFETY: Loop through once outside the `unwind_protect()` to perform the
  // validation that might `throw`.
  for (R_xlen_t i = 0; i < capacity_; ++i, ++it) {
    SEXP value = it->value();
    valid_type(value);
    valid_length(value, 1);
  }

  unwind_protect([&] {
    SEXP names;
    PROTECT(names = Rf_allocVector(STRSXP, capacity_));
    Rf_setAttrib(data_, R_NamesSymbol, names);

    auto it = il.begin();

    for (R_xlen_t i = 0; i < capacity_; ++i, ++it) {
      SEXP value = it->value();

      // SAFETY: We've validated type and length ahead of this.
      const underlying_type elt = get_elt(value, 0);

      named_arg_assign_elt(i, elt, std::is_same<T, cpp4r::r_string>{});

      SEXP name = Rf_mkCharCE(it->name(), CE_UTF8);
      SET_STRING_ELT(names, i, name);
    }

    UNPROTECT(1);
  });
}

template <typename T>
inline void r_vector<T>::named_arg_assign_elt(R_xlen_t i, underlying_type elt,
                                              std::true_type) {
  set_elt(data_, i, detail::utf8_charsxp(elt));
}

template <typename T>
inline void r_vector<T>::named_arg_assign_elt(R_xlen_t i, underlying_type elt,
                                              std::false_type) {
  if (data_p_ != nullptr) {
    data_p_[i] = elt;
  } else {
    set_elt(data_, i, elt);
  }
}

template <typename T>
CPP4R_ALWAYS_INLINE r_vector<T>::r_vector(const R_xlen_t size)
    : r_vector(Rf_allocVector(get_sexptype(), size), fresh_allocation_tag{}, size) {}

template <typename T>
template <typename Iter>
inline r_vector<T>::r_vector(Iter first, Iter last) : r_vector() {
  reserve(last - first);
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value) {
    std::copy(first, last, data_p_);
    length_ = capacity_;
    return;
  }
#endif
  while (first != last) {
    push_back(*first);
    ++first;
  }
}

template <typename T>
template <typename V, typename W>
inline r_vector<T>::r_vector(const V& obj) : r_vector(obj.begin(), obj.end()) {}

template <typename T>
inline r_vector<T>& r_vector<T>::operator=(const r_vector& rhs) {
  if (data_ == rhs.data_) {
    return *this;
  }

  // We don't release the old object until the end in case we throw an exception
  // during the duplicate.
  const auto old_protect = protect_;

  // Unlike with move assignment operator, we can't just call the read only parent method.
  // We are in writable mode, so we must duplicate the `rhs` (since it isn't a temporary
  // we can just take ownership of) and recompute the properties from the duplicate.
  const SEXP data = safe[Rf_shallow_duplicate](rhs.data_);
  protect_ = detail::store::insert(data);
  data_ = data;
  is_altrep_ = ALTREP(data_);
  data_p_ = (data_ == R_NilValue) ? nullptr : get_p(is_altrep_, data_);
  length_ = rhs.length_;
  capacity_ = rhs.capacity_;

  detail::store::release(old_protect);

  return *this;
}

template <typename T>
inline r_vector<T>& r_vector<T>::operator=(r_vector&& rhs) {
  if (data_ == rhs.data_) {
    return *this;
  }

  // Call parent read only move assignment operator to move
  // all other properties, including protection handling
  cpp4r::r_vector<T>::operator=(std::move(rhs));

  // Handle fields specific to writable
  capacity_ = rhs.capacity_;

  rhs.capacity_ = 0;

  return *this;
}

template <typename T>
CPP4R_ALWAYS_INLINE r_vector<T>::operator SEXP() const {
  // Fast path: most common case - data is valid and length == capacity
  if (CPP4R_LIKELY(data_ != R_NilValue && length_ == capacity_)) {
    return data_;
  }

  // Slow paths for edge cases
  // Throwing away the const-ness is a bit gross, but we only modify
  // internal details here, and updating the internal data after we resize allows
  // statements like `Rf_setAttrib(<r_vector>, name, value)` to make sense, where
  // people expect that the SEXP inside the `<r_vector>` gets the updated attribute.
  auto* p = const_cast<r_vector<T>*>(this);

  if (CPP4R_UNLIKELY(data_ == R_NilValue)) {
    // Specially call out the `NULL` case, which can occur if immediately
    // returning a default constructed writable `r_vector` as a `SEXP`.
    p->resize(0);
    return data_;
  }

  // length_ < capacity_: Truncate the vector to its `length_`.
  // This unfortunately typically forces an allocation if the user has called
  // `push_back()` on a writable `r_vector`. Importantly, going through `resize()`
  // updates: `data_` and protection of it, `data_p_`, and `capacity_`.
  p->resize(length_);
  return data_;
}

#ifdef LONG_VECTOR_SUPPORT
template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::reference r_vector<T>::operator[](const int pos) const {
  return operator[](static_cast<R_xlen_t>(pos));
}
#endif

template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::reference r_vector<T>::operator[](const R_xlen_t pos) const {
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value) {
    return data_p_[pos];
  } else {
    if (CPP4R_UNLIKELY(is_altrep_)) {
      return {data_, pos, nullptr, true};
    }
    return {data_, pos, data_p_ != nullptr ? &data_p_[pos] : nullptr, false};
  }
#else
  return subscript_impl(pos, traits::use_raw_pointer<T>{});
#endif
}

#if !CPP4R_HAS_CXX17
template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::reference r_vector<T>::subscript_impl(const R_xlen_t pos,
                                                                std::true_type) const {
  return data_p_[pos];
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::reference r_vector<T>::subscript_impl(
    const R_xlen_t pos, std::false_type) const {
  if (CPP4R_UNLIKELY(is_altrep_)) {
    return {data_, pos, nullptr, true};
  }
  return {data_, pos, data_p_ != nullptr ? &data_p_[pos] : nullptr, false};
}
#endif

template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::reference r_vector<T>::operator[](const size_type pos) const {
  return operator[](static_cast<R_xlen_t>(pos));
}

template <typename T>
inline typename r_vector<T>::reference r_vector<T>::operator[](
    const r_string& name) const {
  return at(detail::find_name_pos(data_, length_, name));
}

#ifdef LONG_VECTOR_SUPPORT
template <typename T>
inline typename r_vector<T>::reference r_vector<T>::at(const int pos) const {
  return at(static_cast<R_xlen_t>(pos));
}
#endif

template <typename T>
inline typename r_vector<T>::reference r_vector<T>::at(const R_xlen_t pos) const {
  if (pos < 0 || pos >= length_) {
    throw std::out_of_range("r_vector");
  }
  return operator[](static_cast<R_xlen_t>(pos));
}

template <typename T>
inline typename r_vector<T>::reference r_vector<T>::at(const size_type pos) const {
  return at(static_cast<R_xlen_t>(pos));
}

template <typename T>
inline typename r_vector<T>::reference r_vector<T>::at(const r_string& name) const {
  return operator[](name);
}

template <typename T>
inline void r_vector<T>::ensure_capacity() {
  if (CPP4R_UNLIKELY(length_ >= capacity_)) {
    if (capacity_ >= R_XLEN_T_MAX) throw std::length_error("Vector is full");
    reserve(capacity_ == 0                 ? 1
            : capacity_ > R_XLEN_T_MAX / 2 ? R_XLEN_T_MAX
                                           : capacity_ * 2);
  }
}

template <typename T>
inline void r_vector<T>::push_back(T value) {
  ensure_capacity();
  if (data_p_ != nullptr) {
    data_p_[length_] = static_cast<underlying_type>(value);
  } else {
    set_elt(data_, length_, static_cast<underlying_type>(value));
  }

  ++length_;
}

template <typename T>
inline void r_vector<T>::pop_back() {
  if (length_ == 0) throw std::out_of_range("r_vector");
  --length_;
}

template <typename T>
inline void r_vector<T>::resize(R_xlen_t count) {
  reserve(count);
  length_ = count;
}

/// Reserve a new capacity and copy all elements over
///
/// The SEXP conversion operator also uses this to truncate unused capacity.
template <typename T>
inline void r_vector<T>::reserve(R_xlen_t new_capacity) {
  // A default-constructed vector still needs a typed allocation for resize(0).
  if (new_capacity == capacity_ && data_ != R_NilValue) return;

  const auto old_protect = protect_;

  const SEXP data = (data_ == R_NilValue)
                        ? safe[Rf_allocVector](get_sexptype(), new_capacity)
                        : reserve_data(data_, is_altrep_, new_capacity);
  protect_ = detail::store::insert(data);
  data_ = data;
  is_altrep_ = ALTREP(data_);
  data_p_ = get_p(is_altrep_, data_);
  capacity_ = new_capacity;
  length_ = std::min(length_, capacity_);

  detail::store::release(old_protect);
}

template <typename T>
inline typename r_vector<T>::iterator r_vector<T>::insert(R_xlen_t pos, T value) {
  if (pos < 0 || pos > length_) throw std::out_of_range("r_vector");
  push_back(value);

  if (data_p_ != nullptr && !is_altrep_) {
    std::memmove(data_p_ + pos + 1, data_p_ + pos,
                 (length_ - pos - 1) * sizeof(underlying_type));
  } else {
    for (R_xlen_t i = length_ - 1; i > pos; --i) operator[](i) = (T) operator[](i - 1);
  }
  operator[](pos) = value;

  return begin() + pos;
}

template <typename T>
inline typename r_vector<T>::iterator r_vector<T>::erase(R_xlen_t pos) {
  if (pos < 0 || pos >= length_) throw std::out_of_range("r_vector");
  if (data_p_ != nullptr && !is_altrep_) {
    std::memmove(data_p_ + pos, data_p_ + pos + 1,
                 (length_ - pos - 1) * sizeof(underlying_type));
  } else {
    for (R_xlen_t i = pos; i < length_ - 1; ++i) operator[](i) = (T) operator[](i + 1);
  }
  pop_back();

  return begin() + pos;
}

template <typename T>
inline void r_vector<T>::clear() {
  length_ = 0;
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::iterator r_vector<T>::begin() const {
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value) {
    return reinterpret_cast<iterator>(data_p_);
  } else {
    return generic_iterator(this, 0);
  }
#else
  return begin_impl(traits::use_raw_pointer<T>{});
#endif
}

#if !CPP4R_HAS_CXX17
template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::iterator r_vector<T>::begin_impl(std::true_type) const {
  return reinterpret_cast<iterator>(data_p_);
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::iterator r_vector<T>::begin_impl(
    std::false_type) const {
  return generic_iterator(this, 0);
}
#endif

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::iterator r_vector<T>::end() const {
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value) {
    return reinterpret_cast<iterator>(data_p_ + length_);
  } else {
    return generic_iterator(this, length_);
  }
#else
  return end_impl(traits::use_raw_pointer<T>{});
#endif
}

#if !CPP4R_HAS_CXX17
template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::iterator r_vector<T>::end_impl(std::true_type) const {
  return reinterpret_cast<iterator>(data_p_ + length_);
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::iterator r_vector<T>::end_impl(
    std::false_type) const {
  return generic_iterator(this, length_);
}
#endif

template <typename T>
inline typename r_vector<T>::iterator r_vector<T>::find(const r_string& name) const {
  const R_xlen_t pos = detail::find_name_pos(data_, length_, name);
  return pos < 0 ? end() : begin() + pos;
}

template <typename T>
inline typename r_vector<T>::iterator r_vector<T>::find(
    const std::vector<std::string>& names_cache, const r_string& name) const {
  return find_cached(names_cache, name);
}

template <typename T>
inline typename r_vector<T>::iterator r_vector<T>::find_cached(
    const std::vector<std::string>& names_cache, const r_string& name) const {
  const auto pos = find_name_pos_cached(names_cache, name);
  return pos < 0 || pos >= length_ ? end() : begin() + pos;
}

#ifdef LONG_VECTOR_SUPPORT
template <typename T>
inline T r_vector<T>::value(const int pos) const {
  return value(static_cast<R_xlen_t>(pos));
}
#endif

template <typename T>
inline T r_vector<T>::value(const R_xlen_t pos) const {
  // Use the parent read-only class's operator[] which returns T directly
  return cpp4r::r_vector<T>::operator[](pos);
}

template <typename T>
inline T r_vector<T>::value(const size_type pos) const {
  return value(static_cast<R_xlen_t>(pos));
}

template <typename T>
inline attribute_proxy<r_vector<T>> r_vector<T>::attr(const char* name) const {
  return attribute_proxy<r_vector<T>>(*this, name);
}

template <typename T>
inline attribute_proxy<r_vector<T>> r_vector<T>::attr(const std::string& name) const {
  return attribute_proxy<r_vector<T>>(*this, name.c_str());
}

#if CPP4R_HAS_CXX17
// C++17+: accept string_view directly, avoiding a temporary std::string
template <typename T>
inline attribute_proxy<r_vector<T>> r_vector<T>::attr(std::string_view name) const {
  return attribute_proxy<r_vector<T>>(*this, name);
}
#endif

template <typename T>
inline attribute_proxy<r_vector<T>> r_vector<T>::attr(SEXP name) const {
  return attribute_proxy<r_vector<T>>(*this, name);
}

template <typename T>
inline attribute_proxy<r_vector<T>> r_vector<T>::names() const {
  return attribute_proxy<r_vector<T>>(*this, R_NamesSymbol);
}

template <typename T>
r_vector<T>::proxy::proxy(SEXP data, const R_xlen_t index,
                          typename r_vector::underlying_type* const p, bool is_altrep)
    : data_(data), index_(index), p_(p), is_altrep_(is_altrep) {}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator=(const proxy& rhs) {
  const underlying_type elt = rhs.get();
  set(elt);
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator=(const T& rhs) {
  const underlying_type elt = static_cast<underlying_type>(rhs);
  set(elt);
  return *this;
}

template <typename T>
inline void r_vector<T>::proxy::assign_string(const char* rhs) {
  unwind_protect([&] {
    SEXP ch = PROTECT(Rf_mkCharCE(rhs, CE_UTF8));
    set(ch);
    UNPROTECT(1);
  });
}

template <typename T>
inline void r_vector<T>::proxy::assign_string(char* rhs) {
  assign_string(static_cast<const char*>(rhs));
}

template <typename T>
inline void r_vector<T>::proxy::assign_string(const std::string& rhs) {
  assign_string(rhs.c_str());
}

#if CPP4R_HAS_CXX17
template <typename T>
inline void r_vector<T>::proxy::assign_string(std::string_view rhs) {
  if (rhs.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
    throw std::length_error("String is too long for R");
  }
  unwind_protect([&] {
    SEXP ch = PROTECT(Rf_mkCharLenCE(rhs.empty() ? "" : rhs.data(),
                                     static_cast<int>(rhs.size()), CE_UTF8));
    set(ch);
    UNPROTECT(1);
  });
}
#endif

template <typename T>
template <typename U>
inline void r_vector<T>::proxy::assign_string(const U& rhs) {
  const sexp source(as_sexp(rhs));
  unwind_protect([&] {
    SEXP s = source;
    if (TYPEOF(s) == STRSXP && Rf_xlength(s) > 0) s = STRING_ELT(s, 0);
    SEXP ch = PROTECT(detail::utf8_charsxp(s));
    set(ch);
    UNPROTECT(1);
  });
}

template <typename T>
template <typename U>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator=(const U& rhs) {
#if CPP4R_HAS_CXX17
  if constexpr (std::is_same<T, cpp4r::r_string>::value) {
    assign_string(rhs);
  } else if constexpr (std::is_same<T, cpp4r::r_complex>::value) {
    if constexpr (std::is_same<decay_t<U>, std::complex<double>>::value) {
      Rcomplex c;
      c.r = rhs.real();
      c.i = rhs.imag();
      set(c);
    } else if constexpr (std::is_arithmetic<U>::value) {
      Rcomplex c;
      c.r = static_cast<double>(rhs);
      c.i = 0.0;
      set(c);
    } else {
      const underlying_type elt = static_cast<underlying_type>(rhs);
      set(elt);
    }
  } else {
    const underlying_type elt = static_cast<underlying_type>(rhs);
    set(elt);
  }
#else
  proxy_assign_dispatch(rhs, std::is_same<T, cpp4r::r_string>{},
                        std::is_same<T, cpp4r::r_complex>{});
#endif
  return *this;
}

#if !CPP4R_HAS_CXX17
// Dispatch for r_string type
template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_dispatch(const U& rhs, std::true_type,
                                                      std::false_type) {
  assign_string(rhs);
}

// Dispatch for r_complex type
template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_dispatch(const U& rhs, std::false_type,
                                                      std::true_type) {
  proxy_assign_complex(
      rhs, std::is_same<typename std::decay<U>::type, std::complex<double>>{},
      typename std::conditional<std::is_arithmetic<U>::value, std::true_type,
                                std::false_type>::type{});
}

// Dispatch for other types
template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_dispatch(const U& rhs, std::false_type,
                                                      std::false_type) {
  const underlying_type elt = static_cast<underlying_type>(rhs);
  set(elt);
}

// Complex assignment when U is std::complex<double>
template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_complex(const U& rhs, std::true_type,
                                                     std::false_type) {
  Rcomplex c;
  c.r = rhs.real();
  c.i = rhs.imag();
  set(c);
}

template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_complex(const U& rhs, std::true_type,
                                                     std::true_type) {
  Rcomplex c;
  c.r = rhs.real();
  c.i = rhs.imag();
  set(c);
}

// Complex assignment when U is arithmetic (but not complex)
template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_complex(const U& rhs, std::false_type,
                                                     std::true_type) {
  Rcomplex c;
  c.r = static_cast<double>(rhs);
  c.i = 0.0;
  set(c);
}

// Complex assignment fallback
template <typename T>
template <typename U>
inline void r_vector<T>::proxy::proxy_assign_complex(const U& rhs, std::false_type,
                                                     std::false_type) {
  const underlying_type elt = static_cast<underlying_type>(rhs);
  set(elt);
}
#endif

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator+=(const T& rhs) {
  operator=(static_cast<T>(*this) + rhs);
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator-=(const T& rhs) {
  operator=(static_cast<T>(*this) - rhs);
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator*=(const T& rhs) {
  operator=(static_cast<T>(*this) * rhs);
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator/=(const T& rhs) {
  operator=(static_cast<T>(*this) / rhs);
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator++(int) {
  operator=(static_cast<T>(*this) + 1);
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy& r_vector<T>::proxy::operator--(int) {
  operator=(static_cast<T>(*this) - 1);
  return *this;
}

template <typename T>
inline void r_vector<T>::proxy::operator++() {
  operator=(static_cast<T>(*this) + 1);
}

template <typename T>
inline void r_vector<T>::proxy::operator--() {
  operator=(static_cast<T>(*this) - 1);
}

template <typename T>
inline r_vector<T>::proxy::operator T() const {
  const underlying_type elt = get();
  return static_cast<T>(elt);
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::underlying_type r_vector<T>::proxy::get()
    const {
#if CPP4R_HAS_CXX20
  if (p_ != nullptr) [[likely]] {
    return *p_;
  } else {
    // Handles ALTREP, VECSXP, and STRSXP cases
    return r_vector::get_elt(data_, index_);
  }
#else
  if (CPP4R_LIKELY(p_ != nullptr)) {
    return *p_;
  } else {
    // Handles ALTREP, VECSXP, and STRSXP cases
    return r_vector::get_elt(data_, index_);
  }
#endif
}

template <typename T>
CPP4R_ALWAYS_INLINE void r_vector<T>::proxy::set(
    typename r_vector<T>::underlying_type x) {
#if CPP4R_HAS_CXX20
  if (p_ != nullptr) [[likely]] {
    *p_ = x;
    // An ALTREP proxy with a pointer targets the iterator's region buffer.
    if (is_altrep_) [[unlikely]] {
      set_elt(data_, index_, x);
    }
  } else {
    // Handles ALTREP, VECSXP, and STRSXP cases
    set_elt(data_, index_, x);
  }
#else
  if (CPP4R_LIKELY(p_ != nullptr)) {
    *p_ = x;
    // An ALTREP proxy with a pointer targets the iterator's region buffer.
    if (CPP4R_UNLIKELY(is_altrep_)) {
      set_elt(data_, index_, x);
    }
  } else {
    // Handles ALTREP, VECSXP, and STRSXP cases
    set_elt(data_, index_, x);
  }
#endif
}

template <typename T>
r_vector<T>::generic_iterator::generic_iterator(const r_vector* data, R_xlen_t pos)
    : r_vector::generic_const_iterator(data, pos) {}

template <typename T>
inline typename r_vector<T>::generic_iterator&
r_vector<T>::generic_iterator::operator++() {
  ++pos_;
  // Use `length_ > 0` (a cheap field read) rather than `use_buf(data_->is_altrep())`
  // (a virtual-style call) — same semantics since fill_buf only sets length_ > 0
  // when buffering is active. Matches the optimization already in the const version.
#if CPP4R_HAS_CXX20
  if (length_ > 0 && pos_ >= block_start_ + length_) [[unlikely]] {
    fill_buf(pos_);
  }
#else
  if (CPP4R_UNLIKELY(length_ > 0 && pos_ >= block_start_ + length_)) {
    fill_buf(pos_);
  }
#endif
  return *this;
}

template <typename T>
inline typename r_vector<T>::proxy r_vector<T>::generic_iterator::operator*() const {
  // The region buffer is only valid once `fill_buf()` has run (`length_ > 0`); small
  // ALTREP vectors are never buffered and go through get_elt()/set_elt() instead.
  if (length_ > 0) {
    return proxy(
        data_->data(), pos_,
        const_cast<typename r_vector::underlying_type*>(&buf_[pos_ - block_start_]),
        true);
  } else if (data_->is_altrep()) {
    return proxy(data_->data(), pos_, nullptr, true);
  } else {
    return proxy(data_->data(), pos_,
                 data_->data_p_ != nullptr ? &data_->data_p_[pos_] : nullptr, false);
  }
}

template <typename T>
inline typename r_vector<T>::generic_iterator& r_vector<T>::generic_iterator::operator+=(
    R_xlen_t rhs) {
  r_vector::generic_const_iterator::operator+=(rhs);
  return *this;
}

template <typename T>
inline typename r_vector<T>::generic_iterator r_vector<T>::generic_iterator::operator+(
    R_xlen_t rhs) {
  auto it = *this;
  it += rhs;
  return it;
}

/// Compared to `Rf_xlengthgets()`:
/// - This copies over attributes with `Rf_copyMostAttrib()`, which is important when we
///   truncate right before returning from the `SEXP` operator.
/// - This always allocates, even if it is the same size.
/// - This is more friendly to ALTREP `x`.
///
/// SAFETY: For use only by `reserve()`! This won't retain the `dim` or `dimnames`
/// attributes (which doesn't make much sense anyways).
template <typename T>
inline SEXP r_vector<T>::reserve_data(SEXP x, bool is_altrep, R_xlen_t size) const {
  // Resize core data
  SEXP out = PROTECT(resize_data(x, is_altrep, size));

  // Resize names, if required
  // Protection seems needed to make rchk happy
  SEXP names = PROTECT(Rf_getAttrib(x, R_NamesSymbol));
  if (names != R_NilValue) {
    if (Rf_xlength(names) != size) {
      SEXP resized = PROTECT(resize_names(names, size));
      Rf_setAttrib(out, R_NamesSymbol, resized);
      UNPROTECT(1);
    } else {
      Rf_setAttrib(out, R_NamesSymbol, names);
    }
  }

  // Copy over "most" attributes, and set OBJECT bit and S4 bit as needed.
  // Does not copy over names, dim, or dim names.
  // Names are handled already. Dim and dim names should not be applicable,
  // as this is a vector.
  // Does not look like it would ever error in our use cases, so no `safe[]`.
  Rf_copyMostAttrib(x, out);

  UNPROTECT(2);
  return out;
}

template <typename T>
inline SEXP r_vector<T>::resize_data(SEXP x, bool is_altrep, R_xlen_t size) const {
  underlying_type const* v_x = get_const_p(is_altrep, x);

  SEXP out = PROTECT(safe[Rf_allocVector](get_sexptype(), size));
  underlying_type* v_out = get_p(ALTREP(out), out);

  // The backing SEXP can be much larger than the live prefix after reserve/clear.
  const R_xlen_t copy_size = std::min(length_, size);

  // Copy over data from `x` up to `copy_size` (we could be truncating so don't blindly
  // copy everything from `x`)
  if (v_x != nullptr && v_out != nullptr) {
    std::memcpy(v_out, v_x, copy_size * sizeof(underlying_type));
  } else if (v_out != nullptr) {
    for (R_xlen_t i = 0; i < copy_size;) {
      const auto n = safe[cpp4r::r_vector<T>::get_region](x, i, copy_size - i, v_out + i);
      if (n <= 0 || n > copy_size - i) {
        UNPROTECT(1);
        throw std::runtime_error("Could not read vector region");
      }
      i += n;
    }
  } else {
    // Keep the R write barrier for VECSXP and STRSXP.
    for (R_xlen_t i = 0; i < copy_size; ++i) {
      set_elt(out, i, v_x != nullptr ? v_x[i] : get_elt(x, i));
    }
  }

  UNPROTECT(1);
  return out;
}

template <typename T>
inline SEXP r_vector<T>::resize_names(SEXP x, R_xlen_t size) const {
  const SEXP* v_x = ALTREP(x) ? nullptr : STRING_PTR_RO(x);

  SEXP out = PROTECT(safe[Rf_allocVector](STRSXP, size));

  const R_xlen_t copy_size = std::min({Rf_xlength(x), length_, size});

  for (R_xlen_t i = 0; i < copy_size; ++i) {
    SET_STRING_ELT(out, i, v_x != nullptr ? v_x[i] : STRING_ELT(x, i));
  }

  // Ensure remaining names are initialized to `""`
  for (R_xlen_t i = copy_size; i < size; ++i) {
    SET_STRING_ELT(out, i, R_BlankString);
  }

  UNPROTECT(1);
  return out;
}

}  // namespace writable
}  // namespace cpp4r
