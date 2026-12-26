#include <cpp4r/declarations.hpp>

#include <R_ext/Random.h>
#include <iterator>
#include <map>
#include <unordered_map>

#include "examples/add.h"
#include "examples/find-intervals.h"
#include "examples/grow.h"
#include "examples/map.h"
#include "examples/pairlist_helpers.h"

// Use the same kernels for both cpp4r builds, without APIs newer than CRAN.
template <typename Vector>
double sum_index(Vector x) {
  double sum = 0.;
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) sum += x[i];
  return sum;
}

template <typename Vector>
double sum_iterator(Vector x) {
  double sum = 0.;
  for (auto val : x) sum += val;
  return sum;
}

template <typename S>
writable::doubles slice_sums(const doubles_matrix<S>& x, int n) {
  writable::doubles out(n);
  int i = 0;
  for (auto slice : x) {
    double sum = 0.;
    for (double val : slice) {
      if (is_na(val)) {
        sum = NA_REAL;
        break;
      }
      sum += val;
    }
    out[i++] = sum;
  }
  return out;
}

writable::doubles col_sums_(doubles_matrix<by_column> x) {
  return slice_sums(x, x.ncol());
}

writable::doubles row_sums_(doubles_matrix<by_row> x) { return slice_sums(x, x.nrow()); }

writable::doubles_matrix<> matrix_add_(const doubles_matrix<>& x,
                                       const doubles_matrix<>& y) {
  const int rows = x.nrow(), cols = x.ncol();
  if (rows != y.nrow() || cols != y.ncol()) stop("matrix dimensions must match");
  writable::doubles_matrix<> out(rows, cols);
  for (int j = 0; j < cols; ++j) {
    for (int i = 0; i < rows; ++i) out(i, j) = x(i, j) + y(i, j);
  }
  return out;
}

writable::logicals negate_logical_(logicals x) {
  writable::logicals out(x.size());
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) {
    out[i] = is_na(x[i]) ? r_bool(NA_LOGICAL) : r_bool(x[i] == r_bool(false));
  }
  return out;
}

writable::raws raw_xor_(raws x, raws mask) {
  writable::raws out(x.size());
  const Rbyte m = mask[0];
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) out[i] = x[i] ^ m;
  return out;
}

template <bool Grow>
strings make_strings(R_xlen_t n, int seed) {
  package("base")["set.seed"](seed);
  writable::strings out(Grow ? 0 : n);
  for (R_xlen_t i = 0; i < n; ++i) {
    std::string value(10, '\0');
    GetRNGstate();
    for (auto& c : value) c = 'a' + static_cast<int>(26 * unif_rand());
    PutRNGstate();
    if (Grow) {
      out.push_back(value);
    } else {
      out[i] = value;
    }
  }
  return out;
}

int find_name_pos_(doubles x, std::string name) {
  auto it = x.find(name.c_str());
  return it == x.end() ? -1 : static_cast<int>(std::distance(x.begin(), it)) + 1;
}

#define WRAP1(name, kernel, A)            \
  extern "C" SEXP name(SEXP a) {          \
    BEGIN_CPP4R                           \
    return as_sexp(kernel(as_cpp<A>(a))); \
    END_CPP4R                             \
  }

#define WRAP2(name, kernel, A, B)                       \
  extern "C" SEXP name(SEXP a, SEXP b) {                \
    BEGIN_CPP4R                                         \
    return as_sexp(kernel(as_cpp<A>(a), as_cpp<B>(b))); \
    END_CPP4R                                           \
  }

WRAP1(reg_sum_dbl_for_, sum_index, doubles)
WRAP1(reg_sum_dbl_foreach_, sum_iterator, doubles)
WRAP1(reg_sum_int_for_, sum_index, integers)
WRAP1(reg_sum_int_foreach_, sum_iterator, integers)
WRAP2(reg_add_vec_for_, add_vec_for_, writable::doubles, double)
WRAP1(reg_grow_, grow_, R_xlen_t)
WRAP1(reg_grow_preallocated_, grow_preallocated_, R_xlen_t)
WRAP1(reg_col_sums_, col_sums_, doubles_matrix<by_column>)
WRAP1(reg_row_sums_, row_sums_, doubles_matrix<by_row>)
WRAP2(reg_matrix_add_, matrix_add_, doubles_matrix<>, doubles_matrix<>)
WRAP1(reg_negate_logical_, negate_logical_, logicals)
WRAP2(reg_raw_xor_, raw_xor_, raws, raws)
WRAP2(reg_grow_strings_, make_strings<true>, R_xlen_t, int)
WRAP2(reg_assign_, make_strings<false>, R_xlen_t, int)
WRAP1(reg_pairlist_to_list_, pairlist_to_list_, SEXP)
WRAP1(reg_ordered_map_to_list_, ordered_map_to_list_, doubles)
WRAP1(reg_unordered_map_to_list_, unordered_map_to_list_, doubles)
WRAP2(reg_findInterval2, findInterval2, doubles, doubles)
WRAP2(reg_find_name_pos_, find_name_pos_, doubles, std::string)

extern "C" SEXP reg_protect_one_(SEXP x, SEXP n) {
  BEGIN_CPP4R
  for (int i = 0, size = as_cpp<int>(n); i < size; ++i) {
    const auto token = detail::store::insert(x);
    detail::store::release(token);
  }
  END_CPP4R
}
