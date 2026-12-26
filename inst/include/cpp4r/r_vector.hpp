#pragma once

// Main r_vector header - includes all components

#include "cpp4r/r_vector_fwd.hpp"
#include "cpp4r/r_vector_impl.hpp"
#include "cpp4r/r_vector_writable_impl.hpp"

namespace cpp4r {

// Helper conversion functions

namespace detail {
template <typename T>
struct r_element_mapping {
  static constexpr bool enabled = false;
};

template <>
struct r_element_mapping<std::string> {
  static constexpr bool enabled = true;
  using type = r_string;
};

template <>
struct r_element_mapping<std::complex<double>> {
  static constexpr bool enabled = true;
  using type = r_complex;
};
}  // namespace detail

template <typename C, typename T = typename std::decay<C>::type::value_type>
typename std::enable_if<
    !std::is_constructible<C, SEXP>::value &&
        !std::is_same<typename std::decay<C>::type, std::string>::value &&
        !detail::r_element_mapping<typename std::decay<T>::type>::enabled,
    C>::type
as_cpp(SEXP from) {
#if CPP4R_HAS_CXX17
  if constexpr (traits::use_raw_pointer<T>::value &&
                std::is_same<C, std::vector<T>>::value) {
    if (from != nullptr && ALTREP(from)) {
      C out;
      r_vector<T>::for_each_region(from, [&](const T* src, R_xlen_t offset, R_xlen_t n) {
        if (offset == 0) out.reserve(Rf_xlength(from));
        out.insert(out.end(), src, src + n);
      });
      return out;
    }
  }
#endif
  auto obj = cpp4r::r_vector<T>(from);
  return {obj.begin(), obj.end()};
}

namespace detail {
// Read contiguous inputs directly and stream lazy ALTREP inputs in bounded chunks.
template <typename T, typename Region, typename Convert>
inline void convert_regions(SEXP x, R_xlen_t len, const T* src, Region get_region,
                            Convert convert) {
  if (src != nullptr) {
    convert(src, 0, len);
    return;
  }

  constexpr R_xlen_t chunk = 4096 / sizeof(T);
  T buf[chunk];
  for (R_xlen_t i = 0; i < len;) {
    const R_xlen_t requested = std::min(chunk, len - i);
    const R_xlen_t n = get_region(x, i, requested, buf);
    if (n <= 0 || n > requested) throw std::runtime_error("Could not read vector region");
    convert(buf, i, n);
    i += n;
  }
}

// SFINAE check for reserve method
template <typename T>
class has_reserve {
  template <typename C>
  static std::true_type test(decltype(std::declval<C>().reserve(0))*);
  template <typename C>
  static std::false_type test(...);

 public:
  static constexpr bool value = decltype(test<T>(nullptr))::value;
};

template <typename C>
typename std::enable_if<has_reserve<C>::value>::type try_reserve(C& c, size_t n) {
  c.reserve(n);
}

template <typename C>
typename std::enable_if<!has_reserve<C>::value>::type try_reserve(C&, size_t) {
  // No-op
}

template <typename C>
void append_elements(C& out, const r_vector<r_string>& x) {
  const SEXP data = x.data();
  if (data == R_NilValue || ALTREP(data)) {
    for (const auto& value : x) out.emplace_back(static_cast<std::string>(value));
    return;
  }
  // Read CHARSXPs directly: no r_string protection and no unwind context for text that
  // is already UTF-8.
  const SEXP* values = STRING_PTR_RO(data);
  const R_xlen_t n = x.size();
  for (R_xlen_t i = 0; i < n; ++i) {
    if (const char* utf8 = detail::utf8_char_or_null(values[i])) {
      out.emplace_back(utf8, static_cast<size_t>(Rf_xlength(values[i])));
    } else {
      out.emplace_back(static_cast<std::string>(r_string(values[i])));
    }
  }
}

template <typename C>
void append_elements(C& out, const r_vector<r_complex>& x) {
  if (const Rcomplex* values = x.data_ptr()) {
    for (R_xlen_t i = 0; i < x.size(); ++i) {
      out.emplace_back(values[i].r, values[i].i);
    }
  } else {
    for (const auto& value : x) out.emplace_back(value.real(), value.imag());
  }
}
}  // namespace detail

template <typename T>
template <typename Fun>
inline void r_vector<T>::for_each_region(SEXP data, Fun visit) {
  static_assert(!std::is_same<underlying_type, SEXP>::value,
                "Region reads require atomic numeric, logical, complex or raw data");
  const sexp root(valid_type(data));
  const auto* src = get_const_p(ALTREP(data), data);
  detail::convert_regions(data, Rf_xlength(data), src, safe[get_region], visit);
}

template <typename C, typename T = typename std::decay<C>::type::value_type>
typename std::enable_if<
    !std::is_constructible<C, SEXP>::value &&
        detail::r_element_mapping<typename std::decay<T>::type>::enabled,
    typename std::decay<C>::type>::type
as_cpp(SEXP from) {
  using element_type =
      typename detail::r_element_mapping<typename std::decay<T>::type>::type;
  auto obj = cpp4r::r_vector<element_type>(from);
  typename std::decay<C>::type res;
  detail::try_reserve(res, obj.size());
  detail::append_elements(res, obj);
  return res;
}

// Comparison operators

template <typename T>
bool operator==(const r_vector<T>& lhs, const r_vector<T>& rhs) noexcept {
  if (lhs.size() != rhs.size()) {
    return false;
  }

  auto lhs_it = lhs.begin();
  auto rhs_it = rhs.begin();

  auto end = lhs.end();
  while (lhs_it != end) {
    if (!(*lhs_it == *rhs_it)) {
      return false;
    }
    ++lhs_it;
    ++rhs_it;
  }
  return true;
}

// Utility: translate an R `names` STRSXP into a std::vector<std::string> once.
// This is intended for callers that perform many name lookups and want to avoid
// repeated calls to `Rf_translateCharUTF8(STRING_ELT(...))`.
inline std::vector<std::string> translate_names_to_vector(SEXP names) {
  std::vector<std::string> out;
  if (names == R_NilValue) return out;

  R_xlen_t n = Rf_xlength(names);
  out.reserve(static_cast<size_t>(n));
  void* vmax = vmaxget();
  for (R_xlen_t i = 0; i < n; ++i) {
    const char* s = Rf_translateCharUTF8(STRING_ELT(names, i));
    out.emplace_back(s ? s : "");
    vmaxset(vmax);
  }
  return out;
}

// Convenience wrappers to forward cached lookups to r_vector implementations.
template <typename T>
inline typename r_vector<T>::const_iterator find_cached(
    const r_vector<T>& v, const std::vector<std::string>& names_cache,
    const r_string& key) {
  return v.find_cached(names_cache, key);
}

template <typename T>
inline typename writable::r_vector<T>::iterator find_cached(
    const writable::r_vector<T>& v, const std::vector<std::string>& names_cache,
    const r_string& key) {
  return v.find_cached(names_cache, key);
}

template <typename T>
bool operator!=(const r_vector<T>& lhs, const r_vector<T>& rhs) noexcept {
  return !(lhs == rhs);
}

}  // namespace cpp4r
