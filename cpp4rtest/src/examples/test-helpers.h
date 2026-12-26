// Helper functions for R test coverage
// These functions are exposed to R and exercise various cpp4r features

#pragma once

#include <algorithm>
#include <cpp4r.hpp>
#include <list>
#include <numeric>

using namespace cpp4r;

[[cpp4r::register]] SEXP roundtrip_cpp_strings_(SEXP input) {
  auto source = as_cpp<strings>(input);
  auto values = as_cpp<std::list<std::string>>(input);
  auto vector_values = as_cpp<std::vector<std::string>>(source);
  if (values.size() != vector_values.size() ||
      !std::equal(values.begin(), values.end(), vector_values.begin())) {
    throw std::runtime_error("String container conversions differ");
  }
  writable::strings result(static_cast<R_xlen_t>(values.size()));
  R_xlen_t i = 0;
  for (const auto& value : values) result[i++] = value;
  return result;
}

[[cpp4r::register]] SEXP roundtrip_cpp_complexes_(SEXP input) {
  auto values = as_cpp<std::vector<std::complex<double>>>(input);
  std::vector<writable::complexes> vectors(1);
  vectors.front().reserve(values.size() + 1);
  SEXP storage = vectors.front().data();
  for (const auto& value : values) vectors.front().push_back(value);
  vectors.reserve(vectors.capacity() + 1);
  if (vectors.front().data() != storage || vectors.front().size() != Rf_xlength(input)) {
    throw std::runtime_error("Vector relocation copied or truncated the R data");
  }
  return vectors.front();
}

[[cpp4r::register]] bool equal_complexes_(cpp4r::complexes x, cpp4r::complexes y) {
  return x == y;
}

[[cpp4r::register]] SEXP roundtrip_cpp_integers_(SEXP input) {
  auto values = as_cpp<std::vector<int>>(input);
  return writable::integers(values.begin(), values.end());
}

[[cpp4r::register]] bool has_numeric_storage_(SEXP x) {
  if (TYPEOF(x) == INTSXP) return INTEGER_OR_NULL(x) != nullptr;
  if (TYPEOF(x) == REALSXP) return REAL_OR_NULL(x) != nullptr;
  throw std::invalid_argument("Expected an integer or double vector");
}

[[cpp4r::register]] writable::logicals buffered_logicals_(SEXP input) {
  // Exercise region reads on R builds without compact logical sequences.
  logicals x(input, true);
  writable::logicals out(x.size());
  if (x.empty()) return out;
  auto it = x.begin();
  it += x.size() - 1;
  out[0] = *it;
  for (R_xlen_t i = 1; i < x.size(); ++i) out[i] = *--it;
  return out;
}

[[cpp4r::register]] writable::integers edit_integers_(writable::integers x, int pos) {
  x.erase(pos);
  x.insert(0, 42);
  return x;
}

[[cpp4r::register]] writable::list reuse_named_list_(writable::list x) {
  x.pop_back();
  x.reserve(x.size() + 4);
  x.push_back(as_sexp(42));
  return x;
}

[[cpp4r::register]] SEXP initializer_lists_(bool flag) {
  writable::list result(6);
  result[0] = as_sexp({1, 2, 3});
  result[1] = as_sexp({1.5, 2.5});
  const std::initializer_list<bool> logicals = {flag, !flag};
  result[2] = as_sexp(logicals);
  result[3] = as_sexp({"first", "second"});
  result[4] = as_sexp(std::initializer_list<int>{});
  result[5] = writable::strings({"missing"_nm = na<r_string>(), "text"_nm = "NA"});
  return result;
}

[[cpp4r::register]] std::string translated_c_string_(SEXP input) {
  return std::string(as_cpp<const char*>(input));
}

[[cpp4r::register]] SEXP cached_name_positions_(SEXP names, SEXP key) {
  std::vector<std::string> cache = translate_names_to_vector(names);
  r_string name(STRING_ELT(key, 0));
  writable::doubles values(static_cast<R_xlen_t>(cache.size()));
  values.names() = names;
  SEXP before = values.data();
  values.reserve(values.size());
  if (before != values.data()) throw std::runtime_error("Unnecessary reallocation");
  doubles readonly(values);
  auto found = readonly.find(cache, name);
  auto writable_found = values.find(cache, name);
  if (writable_found != values.find_cached(cache, name) || writable_found != found) {
    throw std::runtime_error("Inconsistent cached name lookup");
  }
  values.clear();
  if (values.find(name) != values.end() || values.find(cache, name) != values.end()) {
    throw std::runtime_error("Lookup returned a name outside the vector length");
  }
  return as_sexp(
      {static_cast<int>(find_name_pos_cached(cache, name)),
       found == readonly.end() ? -1 : static_cast<int>(found - readonly.begin())});
}

/* roxygen
@title Add Integer Value to Integer Vector
@description Test suite
@param x vector of integer numbers (R)
@param value integer value to add
@export
*/
[[cpp4r::register]] writable::integers add_int_vec_(integers x, int value) {
  writable::integers result(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    if (is_na(x[i])) {
      result[i] = NA_INTEGER;
    } else {
      result[i] = x[i] + value;
    }
  }
  return result;
}

/* roxygen
@title Convert Double Vector to Integer Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] integers as_integers_(doubles x) { return as_integers(x); }

/* roxygen
@title Convert Logical Vector to Integer Vector
@description Test suite
@param x vector of logical values (R)
@export
*/
[[cpp4r::register]] writable::logicals negate_logical_(logicals x) {
  const R_xlen_t n = x.size();
  writable::logicals result(n);
  const int missing = NA_LOGICAL;
  const auto negate = [missing](int value) {
    return value == missing ? missing : static_cast<int>(value == FALSE);
  };
  const int* values = x.data_ptr();
  if (n != 0 && !x.is_altrep() && values != nullptr) {
    std::transform(values, values + n, result.data_ptr_writable(), negate);
  } else {
    for (R_xlen_t i = 0; i < n; ++i) {
      result[i] = negate(static_cast<int>(x[i]));
    }
  }
  return result;
}

/* roxygen
@title Convert Logical Vector to Integer Vector
@description Test suite
@param x vector of logical values (R)
@export
*/
[[cpp4r::register]] writable::integers logical_to_int_(logicals x) {
  return as_integers(x);
}

/* roxygen
@title Convert Logical Vector to Double Vector
@description Test suite
@param x vector of logical values (R)
@export
*/
[[cpp4r::register]] writable::doubles logical_to_dbl_(logicals x) {
  return as_doubles(x);
}

/* roxygen
@title Sum Double Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] double iterator_sum_(doubles x) {
  return std::accumulate(x.begin(), x.end(), 0.0);
}

/* roxygen
@title Sum Integer Vector
@description Test suite
@param x vector of integer numbers (R)
@export
*/
[[cpp4r::register]] int iterator_sum_int_(integers x) {
  return std::accumulate(x.begin(), x.end(), 0);
}

/* roxygen
@title Find Value in Double Vector
@description Test suite
@param x vector of double numbers (R)
@param value double value to find
@export
*/
[[cpp4r::register]] int iterator_find_(doubles x, double value) {
  auto it = std::find(x.begin(), x.end(), value);
  if (it == x.end()) {
    return -1;
  }
  return static_cast<int>(std::distance(x.begin(), it)) + 1;  // 1-indexed
}

/* roxygen
@title Count Value in Double Vector
@description Test suite
@param x vector of double numbers (R)
@param value double value to count
@export
*/
[[cpp4r::register]]
int iterator_count_(doubles x, double value) {
  return static_cast<int>(std::count(x.begin(), x.end(), value));
}

/* roxygen
@title Find Minimum Value in Double Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] double iterator_min_(doubles x) {
  if (x.size() == 0) return NA_REAL;
  return *std::min_element(x.begin(), x.end());
}

/* roxygen
@title Find Maximum Value in Double Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] double iterator_max_(doubles x) {
  if (x.size() == 0) return NA_REAL;
  return *std::max_element(x.begin(), x.end());
}

/* roxygen
@title Double Values in Double Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] writable::doubles iterator_double_values_(doubles x) {
  writable::doubles result(x.size());
  std::transform(x.begin(), x.end(), result.begin(), [](double v) { return v * 2; });
  return result;
}

/* roxygen
@title Reverse Double Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] writable::doubles reverse_vector_(doubles x) {
  writable::doubles result(x.size());
  auto it = x.end();
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    --it;
    result[i] = *it;
  }
  return result;
}

/* roxygen
@title Access Element in Double Vector
@description Test suite
@param x vector of double numbers (R)
@param index index of the element to access (1-based)
@export
*/
[[cpp4r::register]] double iterator_at_(doubles x, int index) {
  auto it = x.begin() + index;
  return *it;
}

/* roxygen
@title Get Distance of Double Vector
@description Test suite
@param x vector of double numbers (R)
@export
*/
[[cpp4r::register]] int iterator_distance_(doubles x) {
  return static_cast<int>(std::distance(x.begin(), x.end()));
}

/* roxygen
@title Copy Raw Vector
@description Test suite
@param x vector of raw bytes (R)
@export
*/
[[cpp4r::register]] writable::raws raw_copy_(raws x) {
  writable::raws result(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    result[i] = x[i];
  }
  return result;
}

/* roxygen
@title XOR Raw Vector with Mask
@description Test suite
@param x vector of raw bytes (R)
@param mask single byte mask (R)
@export
*/
[[cpp4r::register]] writable::raws raw_xor_(raws x, raws mask) {
  if (mask.size() != 1) {
    stop("mask must be a single byte");
  }
  writable::raws result(x.size());
  const Rbyte m = mask[0];
  Rbyte* dst = result.data_ptr_writable();
  raws::for_each_region(x.data(), [&](const Rbyte* src, R_xlen_t offset, R_xlen_t n) {
    for (R_xlen_t i = 0; i < n; ++i) dst[offset + i] = src[i] ^ m;
  });
  return result;
}
