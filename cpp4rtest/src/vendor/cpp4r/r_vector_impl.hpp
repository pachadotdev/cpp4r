#pragma once

#include "cpp4r/cpp_version.hpp"  // for CPP4R optimization macros
#include "cpp4r/r_vector_fwd.hpp"

namespace cpp4r {

// Read-only r_vector implementations

template <typename T>
inline r_vector<T>::~r_vector() {
  detail::store::release(protect_);
}

// Constructor initialization order matches member declaration order:
// data_, data_p_, length_, protect_, is_altrep_
template <typename T>
inline r_vector<T>::r_vector(const SEXP data)
    : r_vector(data, static_cast<bool>(ALTREP(valid_type(data)))) {}

template <typename T>
inline r_vector<T>::r_vector(const SEXP data, bool is_altrep)
    : data_(valid_type(data)),
      data_p_(get_p(is_altrep, data)),
      length_(Rf_xlength(data)),
      protect_(detail::store::insert(data)),
      is_altrep_(is_altrep) {}

// We are in read-only space so we can just copy over all properties except for
// `protect_`, which we need to manage on our own. `x` persists after this call, so we
// don't clear anything.
template <typename T>
inline r_vector<T>::r_vector(const r_vector& x) {
  data_ = x.data_;
  protect_ = detail::store::insert(data_);
  is_altrep_ = x.is_altrep_;
  data_p_ = x.data_p_;
  length_ = x.length_;
}

// `x` here is a temporary value, it is going to be destructed right after this.
// Take ownership over all `x` details, including `protect_`.
// Importantly, clear `x.protect_` to prevent the `x` destructor from
// releasing the object that we now own.
template <typename T>
inline r_vector<T>::r_vector(r_vector&& x) noexcept {
#if CPP4R_HAS_CXX14
  data_ = std::exchange(x.data_, R_NilValue);
  protect_ = std::exchange(x.protect_, detail::store::no_token);
  is_altrep_ = std::exchange(x.is_altrep_, false);
  data_p_ = std::exchange(x.data_p_, nullptr);
  length_ = std::exchange(x.length_, R_xlen_t(0));
#else
  data_ = x.data_;
  x.data_ = R_NilValue;
  protect_ = x.protect_;
  x.protect_ = detail::store::no_token;
  is_altrep_ = x.is_altrep_;
  x.is_altrep_ = false;
  data_p_ = x.data_p_;
  x.data_p_ = nullptr;
  length_ = x.length_;
  x.length_ = 0;
#endif
}

// `x` here is writable, meaning the underlying `SEXP` could have more `capacity` than
// a read only equivalent would expect. This means we have to go through `SEXP` first,
// to truncate the writable data, and then we can wrap it in a read only `r_vector`.
//
// It would be the same scenario if we came from a writable temporary, i.e.
// `writable::r_vector<T>&& x`, so we let this method handle both scenarios.
template <typename T>
inline r_vector<T>::r_vector(const writable::r_vector<T>& x)
    : r_vector(static_cast<SEXP>(x)) {}

// A writable temporary hands over its SEXP and protection once it is truncated to its
// length, so no second protection slot (or type re-validation) is needed.
template <typename T>
inline r_vector<T>::r_vector(writable::r_vector<T>&& x) {
  data_ = static_cast<SEXP>(x);
  data_p_ = x.data_p_;
  length_ = x.length_;
  protect_ = x.protect_;
  is_altrep_ = x.is_altrep_;

  x.data_ = R_NilValue;
  x.data_p_ = nullptr;
  x.length_ = 0;
  x.protect_ = detail::store::no_token;
  x.is_altrep_ = false;
  x.capacity_ = 0;
}

// Same reasoning as `r_vector(const r_vector& x)` constructor
template <typename T>
inline r_vector<T>& r_vector<T>::operator=(const r_vector& rhs) {
  if (data_ == rhs.data_) {
    return *this;
  }

  const auto token = detail::store::insert(rhs.data_);
  detail::store::release(protect_);

  data_ = rhs.data_;
  protect_ = token;
  is_altrep_ = rhs.is_altrep_;
  data_p_ = rhs.data_p_;
  length_ = rhs.length_;

  return *this;
}

// Same reasoning as `r_vector(r_vector&& x)` constructor
template <typename T>
inline r_vector<T>& r_vector<T>::operator=(r_vector&& rhs) {
  if (data_ == rhs.data_) {
    return *this;
  }

  // Release existing object that we protect
  detail::store::release(protect_);

#if CPP4R_HAS_CXX14
  data_ = std::exchange(rhs.data_, R_NilValue);
  protect_ = std::exchange(rhs.protect_, detail::store::no_token);
  is_altrep_ = std::exchange(rhs.is_altrep_, false);
  data_p_ = std::exchange(rhs.data_p_, nullptr);
  length_ = std::exchange(rhs.length_, R_xlen_t(0));
#else
  data_ = rhs.data_;
  rhs.data_ = R_NilValue;
  protect_ = rhs.protect_;
  rhs.protect_ = detail::store::no_token;
  is_altrep_ = rhs.is_altrep_;
  rhs.is_altrep_ = false;
  data_p_ = rhs.data_p_;
  rhs.data_p_ = nullptr;
  length_ = rhs.length_;
  rhs.length_ = 0;
#endif

  return *this;
}

template <typename T>
inline r_vector<T>::operator SEXP() const {
  return data_;
}

template <typename T>
inline r_vector<T>::operator sexp() const {
  return data_;
}

#ifdef LONG_VECTOR_SUPPORT
template <typename T>
CPP4R_ALWAYS_INLINE T r_vector<T>::operator[](const int pos) const {
  return operator[](static_cast<R_xlen_t>(pos));
}
#endif

template <typename T>
CPP4R_ALWAYS_INLINE T r_vector<T>::operator[](const R_xlen_t pos) const {
  // Handles ALTREP, VECSXP, and STRSXP cases through `get_elt()`
#if CPP4R_HAS_CXX20
  if (data_p_ != nullptr) [[likely]] {
    return static_cast<T>(data_p_[pos]);
  } else {
    return static_cast<T>(get_elt(data_, pos));
  }
#else
  const underlying_type elt =
      CPP4R_LIKELY(data_p_ != nullptr) ? data_p_[pos] : get_elt(data_, pos);
  return static_cast<T>(elt);
#endif
}

template <typename T>
CPP4R_ALWAYS_INLINE T r_vector<T>::operator[](const size_type pos) const {
  return operator[](static_cast<R_xlen_t>(pos));
}

namespace detail {
inline R_xlen_t find_name_pos(SEXP data, R_xlen_t length, const r_string& name) {
  if (length == 0) return -1;
  return unwind_protect([&]() -> R_xlen_t {
    SEXP names = PROTECT(Rf_getAttrib(data, R_NamesSymbol));
    const R_xlen_t size = std::min(length, Rf_xlength(names));
    // Prefer interned matches before comparing across encodings.
    const SEXP key_value = name;
    R_xlen_t pos = 0;
    if (size != 0 && !ALTREP(names)) {
      const SEXP* values = STRING_PTR_RO(names);
      while (pos < size && key_value != values[pos]) ++pos;
    } else {
      while (pos < size && key_value != STRING_ELT(names, pos)) ++pos;
    }

    if (pos == size && size != 0) {
      void* vmax = vmaxget();
      const char* key = Rf_translateCharUTF8(name);
      void* after_key = vmaxget();
      for (pos = 0; pos < size; ++pos) {
        const char* candidate = Rf_translateCharUTF8(STRING_ELT(names, pos));
        if (std::strcmp(key, candidate) == 0) break;
        vmaxset(after_key);
      }
      vmaxset(vmax);
    }
    UNPROTECT(1);
    return pos == size ? -1 : pos;
  });
}
}  // namespace detail

template <typename T>
inline T r_vector<T>::operator[](const r_string& name) const {
  const R_xlen_t pos = detail::find_name_pos(data_, length_, name);
  return pos < 0 ? get_oob() : operator[](pos);
}

#ifdef LONG_VECTOR_SUPPORT
template <typename T>
inline T r_vector<T>::at(const int pos) const {
  return at(static_cast<R_xlen_t>(pos));
}
#endif

template <typename T>
inline T r_vector<T>::at(const R_xlen_t pos) const {
  if (pos < 0 || pos >= length_) {
    throw std::out_of_range("r_vector");
  }

  return operator[](pos);
}

template <typename T>
inline T r_vector<T>::at(const size_type pos) const {
  return at(static_cast<R_xlen_t>(pos));
}

template <typename T>
inline T r_vector<T>::at(const r_string& name) const {
  return operator[](name);
}

template <typename T>
inline bool r_vector<T>::contains(const r_string& name) const {
  return detail::find_name_pos(data_, length_, name) >= 0;
}

template <typename T>
inline bool r_vector<T>::is_altrep() const {
  return is_altrep_;
}

template <typename T>
inline bool r_vector<T>::named() const {
  return Rf_getAttrib(data_, R_NamesSymbol) != R_NilValue;
}

template <typename T>
CPP4R_ALWAYS_INLINE R_xlen_t r_vector<T>::size() const {
  return length_;
}

template <typename T>
CPP4R_ALWAYS_INLINE bool r_vector<T>::empty() const {
  return (!(this->size() > 0));
}

// Provide access to the underlying data, mainly for interface
// compatibility with std::vector
template <typename T>
CPP4R_ALWAYS_INLINE SEXP r_vector<T>::data() const {
  return data_;
}

template <typename T>
inline const sexp r_vector<T>::attr(const char* name) const {
  return SEXP(attribute_proxy<r_vector<T>>(*this, name));
}

template <typename T>
inline const sexp r_vector<T>::attr(const std::string& name) const {
  return SEXP(attribute_proxy<r_vector<T>>(*this, name.c_str()));
}

#if CPP4R_HAS_CXX17
// C++17+: accept string_view directly, avoiding a temporary std::string
template <typename T>
inline const sexp r_vector<T>::attr(std::string_view name) const {
  return SEXP(attribute_proxy<r_vector<T>>(*this, name));
}
#endif

template <typename T>
inline const sexp r_vector<T>::attr(SEXP name) const {
  return SEXP(attribute_proxy<r_vector<T>>(*this, name));
}

template <typename T>
inline r_vector<r_string> r_vector<T>::names() const {
  SEXP nms = Rf_getAttrib(data_, R_NamesSymbol);
  if (nms == R_NilValue) {
    return r_vector<r_string>();
  } else {
    return r_vector<r_string>(nms);
  }
}

template <typename T>
CPP4R_COLD inline T r_vector<T>::get_oob() {
  throw std::out_of_range("r_vector");
}

template <typename T>
inline SEXP r_vector<T>::valid_type(SEXP x) {
  const SEXPTYPE expected = get_sexptype();

#if CPP4R_HAS_CXX20
  if (x == nullptr) [[unlikely]] {
    throw type_error(expected, NILSXP);
  }
  const SEXPTYPE actual = detail::r_typeof(x);
  if (actual != expected) [[unlikely]] {
    throw type_error(expected, actual);
  }
#else
  if (CPP4R_UNLIKELY(x == nullptr)) {
    throw type_error(expected, NILSXP);
  }
  const SEXPTYPE actual = detail::r_typeof(x);
  if (CPP4R_UNLIKELY(actual != expected)) {
    throw type_error(expected, actual);
  }
#endif

  return x;
}

template <typename T>
inline SEXP r_vector<T>::valid_length(SEXP x, R_xlen_t n) {
  R_xlen_t x_n = Rf_xlength(x);

  if (x_n == n) {
    return x;
  }

  char message[128];
  snprintf(message, 128,
           "Invalid input length, expected '%" CPP4R_PRIdXLEN_T
           "' actual '%" CPP4R_PRIdXLEN_T "'.",
           n, x_n);

  throw std::length_error(message);
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::const_iterator r_vector<T>::begin() const {
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value) {
    return reinterpret_cast<const_iterator>(data_p_);
  } else {
    return generic_const_iterator(this, 0);
  }
#else
  return begin_impl(traits::use_raw_pointer<T>{});
#endif
}

#if !CPP4R_HAS_CXX17
template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::const_iterator r_vector<T>::begin_impl(std::true_type) const {
  return reinterpret_cast<const_iterator>(data_p_);
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::const_iterator r_vector<T>::begin_impl(
    std::false_type) const {
  return generic_const_iterator(this, 0);
}
#endif

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::const_iterator r_vector<T>::end() const {
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value) {
    return reinterpret_cast<const_iterator>(data_p_ + length_);
  } else {
    return generic_const_iterator(this, length_);
  }
#else
  return end_impl(traits::use_raw_pointer<T>{});
#endif
}

#if !CPP4R_HAS_CXX17
template <typename T>
CPP4R_ALWAYS_INLINE
    typename r_vector<T>::const_iterator r_vector<T>::end_impl(std::true_type) const {
  return reinterpret_cast<const_iterator>(data_p_ + length_);
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::const_iterator r_vector<T>::end_impl(
    std::false_type) const {
  return generic_const_iterator(this, length_);
}
#endif

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::const_iterator r_vector<T>::cbegin() const {
  return begin();
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::const_iterator r_vector<T>::cend() const {
  return end();
}

template <typename T>
r_vector<T>::generic_const_iterator::generic_const_iterator(const r_vector* data,
                                                            R_xlen_t pos)
    : data_(data), pos_(pos) {
  // `buf_` is deliberately not value-initialized: it is only read after `fill_buf()`
  // writes it (`length_ > 0`), and zeroing it would cost BUF_CAP elements per iterator.
  //
  // Only use the ALTREP region buffer when the specialization allows it and the
  // vector is larger than the tunable threshold. Small vectors are faster when
  // accessed per-element.
  if (use_buf(data_->is_altrep()) &&
      data_->size() >
          static_cast<R_xlen_t>(r_vector<T>::generic_const_iterator::BUF_THRESHOLD)) {
    fill_buf(pos);
  }
}

template <typename T>
CPP4R_ALWAYS_INLINE typename r_vector<T>::generic_const_iterator&
r_vector<T>::generic_const_iterator::operator++() {
  ++pos_;
  // `length_ > 0` is set by `fill_buf` only when the ALTREP region buffer is
  // active. Reading the iterator-local field is cheaper than re-evaluating
  // `use_buf(data_->is_altrep()) && data_->size() > BUF_THRESHOLD` per step.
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
inline typename r_vector<T>::generic_const_iterator&
r_vector<T>::generic_const_iterator::operator--() {
  --pos_;
#if CPP4R_HAS_CXX20
  if (length_ > 0 && pos_ >= 0 && pos_ < block_start_) [[unlikely]] {
    fill_buf(std::max(0_xl, pos_ - static_cast<R_xlen_t>(
                                       r_vector<T>::generic_const_iterator::BUF_CAP)));
  }
#else
  if (CPP4R_UNLIKELY(length_ > 0 && pos_ >= 0 && pos_ < block_start_)) {
    fill_buf(std::max(0_xl, pos_ - static_cast<R_xlen_t>(
                                       r_vector<T>::generic_const_iterator::BUF_CAP)));
  }
#endif
  return *this;
}

template <typename T>
inline typename r_vector<T>::generic_const_iterator&
r_vector<T>::generic_const_iterator::operator+=(R_xlen_t i) {
  pos_ += i;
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
inline typename r_vector<T>::generic_const_iterator&
r_vector<T>::generic_const_iterator::operator-=(R_xlen_t i) {
  pos_ -= i;
#if CPP4R_HAS_CXX20
  if (length_ > 0 && pos_ < block_start_) [[unlikely]] {
    fill_buf(std::max(0_xl, pos_ - static_cast<R_xlen_t>(
                                       r_vector<T>::generic_const_iterator::BUF_CAP)));
  }
#else
  if (CPP4R_UNLIKELY(length_ > 0 && pos_ < block_start_)) {
    fill_buf(std::max(0_xl, pos_ - static_cast<R_xlen_t>(
                                       r_vector<T>::generic_const_iterator::BUF_CAP)));
  }
#endif
  return *this;
}

template <typename T>
inline bool r_vector<T>::generic_const_iterator::operator!=(
    const r_vector::generic_const_iterator& other) const {
  return pos_ != other.pos_;
}

template <typename T>
inline bool r_vector<T>::generic_const_iterator::operator==(
    const r_vector::generic_const_iterator& other) const {
  return pos_ == other.pos_;
}

template <typename T>
inline ptrdiff_t r_vector<T>::generic_const_iterator::operator-(
    const r_vector::generic_const_iterator& other) const {
  return pos_ - other.pos_;
}

template <typename T>
inline typename r_vector<T>::generic_const_iterator
r_vector<T>::generic_const_iterator::operator+(R_xlen_t rhs) {
  auto it = *this;
  it += rhs;
  return it;
}

template <typename T>
inline typename r_vector<T>::const_iterator r_vector<T>::find(
    const r_string& name) const {
  const R_xlen_t pos = detail::find_name_pos(data_, length_, name);
  return pos < 0 ? end() : begin() + pos;
}

inline ptrdiff_t find_name_pos_cached(const std::vector<std::string>& names,
                                      const r_string& key) {
  if (names.empty()) return -1;
  return unwind_protect([&]() -> ptrdiff_t {
    void* vmax = vmaxget();
#if CPP4R_HAS_CXX17
    const std::string_view target(Rf_translateCharUTF8(key));
#else
    const char* target = Rf_translateCharUTF8(key);
#endif
    const auto it = std::find(names.begin(), names.end(), target);
    vmaxset(vmax);
    return it == names.end() ? -1 : it - names.begin();
  });
}

template <typename T>
inline typename r_vector<T>::const_iterator r_vector<T>::find(
    const std::vector<std::string>& names_cache, const r_string& name) const {
  return find_cached(names_cache, name);
}

template <typename T>
inline typename r_vector<T>::const_iterator r_vector<T>::find_cached(
    const std::vector<std::string>& names_cache, const r_string& name) const {
  const auto pos = find_name_pos_cached(names_cache, name);
  return pos < 0 || pos >= length_ ? end() : begin() + pos;
}

template <typename T>
CPP4R_ALWAYS_INLINE T r_vector<T>::generic_const_iterator::operator*() const {
  // `length_ > 0` is set by `fill_buf` only when the ALTREP region buffer is
  // active. Avoid the expensive `use_buf(...) && size > THRESHOLD` chain on
  // every dereference.
#if CPP4R_HAS_CXX20
  if (length_ > 0) [[likely]] {
    return static_cast<T>(buf_[pos_ - block_start_]);
  }
#else
  if (CPP4R_LIKELY(length_ > 0)) {
    return static_cast<T>(buf_[pos_ - block_start_]);
  }
#endif
  return data_->operator[](pos_);
}

template <typename T>
inline void r_vector<T>::generic_const_iterator::fill_buf(R_xlen_t pos) {
  using namespace cpp4r::literals;
  // Guard against buffering for small vectors — callers should avoid invoking
  // this when data is small, but double-guard here to be safe. If the vector
  // is small, avoid filling the buffer and leave length_ == 0.
  if (data_->size() <=
      static_cast<R_xlen_t>(r_vector<T>::generic_const_iterator::BUF_THRESHOLD)) {
    length_ = 0;
    block_start_ = pos;
    return;
  }

  // Limit region size to the iterator buffer capacity (BUF_CAP) to avoid
  // overrunning the buffer and to keep fills predictable.
  length_ = static_cast<R_xlen_t>(
      std::min(static_cast<R_xlen_t>(r_vector<T>::generic_const_iterator::BUF_CAP),
               data_->size() - pos));
  get_region(data_->data_, pos, length_, buf_.data());
  block_start_ = pos;
}

}  // namespace cpp4r
