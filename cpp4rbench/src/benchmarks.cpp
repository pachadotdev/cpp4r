#include <cpp4r.hpp>

#include <R_ext/Random.h>
#include <algorithm>
#include <iterator>
#include <map>
#include <unordered_map>

using namespace cpp4r;

// Use the same kernels for both cpp4r builds, without APIs newer than CRAN.
template <typename Vector>
double sum_index(const Vector& x) {
  double sum = 0.;
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) sum += x[i];
  return sum;
}

template <typename Vector>
double sum_iterator(const Vector& x) {
  double sum = 0.;
  for (auto val : x) sum += val;
  return sum;
}

[[cpp4r::register]] double sum_dbl_for_(doubles x) { return sum_index(x); }

[[cpp4r::register]] double sum_dbl_foreach_(doubles x) { return sum_iterator(x); }

namespace {
struct sum_double_chunk {
  double* sum;
  void operator()(const double* values, R_xlen_t, R_xlen_t n) const {
    for (R_xlen_t i = 0; i < n; ++i) *sum += values[i];
  }
};

template <typename Vector>
auto sum_regions(SEXP x, int)
    -> decltype(Vector::for_each_region(x, sum_double_chunk{nullptr}), double()) {
  double sum = 0.;
  Vector::for_each_region(x, sum_double_chunk{&sum});
  return sum;
}

template <typename Vector>
double sum_regions(SEXP x, long) {
  return sum_iterator(Vector(x));
}
}  // namespace

[[cpp4r::register]] double sum_dbl_regions_(SEXP x) { return sum_regions<doubles>(x, 0); }

[[cpp4r::register]] double sum_int_for_(integers x) { return sum_index(x); }

[[cpp4r::register]] double sum_int_foreach_(integers x) { return sum_iterator(x); }

[[cpp4r::register]] SEXP add_vec_for_(writable::doubles x, double num) {
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) {
    double cur = x[i];
    x[i] = cur + num;
  }
  return x;
}

[[cpp4r::register]] writable::doubles grow_(R_xlen_t n) {
  writable::doubles out;
  for (R_xlen_t i = 0; i < n; ++i) out.push_back(i);
  return out;
}

[[cpp4r::register]] writable::doubles grow_preallocated_(R_xlen_t n) {
  writable::doubles out(n);
  for (R_xlen_t i = 0; i < n; ++i) out[i] = i;
  return out;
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

[[cpp4r::register]] writable::doubles col_sums_(doubles_matrix<by_column> x) {
  return slice_sums(x, x.ncol());
}

[[cpp4r::register]] writable::doubles row_sums_(doubles_matrix<by_row> x) {
  return slice_sums(x, x.nrow());
}

[[cpp4r::register]] writable::doubles_matrix<> matrix_add_(const doubles_matrix<>& x,
                                                           const doubles_matrix<>& y) {
  const int rows = x.nrow(), cols = x.ncol();
  if (rows != y.nrow() || cols != y.ncol()) stop("matrix dimensions must match");
  writable::doubles_matrix<> out(rows, cols);
  for (int j = 0; j < cols; ++j) {
    for (int i = 0; i < rows; ++i) out(i, j) = x(i, j) + y(i, j);
  }
  return out;
}

[[cpp4r::register]] writable::logicals negate_logical_(logicals x) {
  writable::logicals out(x.size());
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) {
    out[i] = is_na(x[i]) ? r_bool(NA_LOGICAL) : r_bool(x[i] == r_bool(false));
  }
  return out;
}

[[cpp4r::register]] writable::raws raw_xor_(raws x, raws mask) {
  if (mask.size() != 1) stop("mask must be a single byte");
  const R_xlen_t n = x.size();
  writable::raws out(n);
  const Rbyte m = mask[0];
  for (R_xlen_t i = 0; i < n; ++i) out[i] = x[i] ^ m;
  return out;
}

namespace {
struct rng_scope {
  rng_scope() { GetRNGstate(); }
  ~rng_scope() { PutRNGstate(); }
};
}  // namespace

template <bool Grow>
strings make_strings(R_xlen_t n, int seed) {
  package("base")["set.seed"](seed);
  rng_scope scope;
  writable::strings out(Grow ? 0 : n);
  for (R_xlen_t i = 0; i < n; ++i) {
    std::string value(10, '\0');
    for (auto& c : value) c = 'a' + static_cast<int>(26 * unif_rand());
    if (Grow) {
      out.push_back(value);
    } else {
      out[i] = value;
    }
  }
  return out;
}

[[cpp4r::register]] strings grow_strings_(R_xlen_t n, int seed) {
  return make_strings<true>(n, seed);
}

[[cpp4r::register]] strings assign_(R_xlen_t n, int seed) {
  return make_strings<false>(n, seed);
}

[[cpp4r::register]] list pairlist_to_list_(SEXP x) { return pairlist(x).to_list(); }

template <typename Map>
SEXP map_to_list(const doubles& x) {
  Map counts;
  for (R_xlen_t i = 0, n = x.size(); i < n; ++i) ++counts[x[i]];
  return as_sexp(counts);
}

[[cpp4r::register]] SEXP ordered_map_to_list_(doubles x) {
  return map_to_list<std::map<double, int>>(x);
}

[[cpp4r::register]] SEXP unordered_map_to_list_(doubles x) {
  return map_to_list<std::unordered_map<double, int>>(x);
}

[[cpp4r::register]] integers findInterval2(doubles x, doubles breaks) {
  writable::integers out(x.size());
  auto out_it = out.begin();
  for (auto&& val : x) {
    auto pos = std::upper_bound(breaks.begin(), breaks.end(), val);
    *out_it = std::distance(breaks.begin(), pos);
    ++out_it;
  }
  return out;
}

[[cpp4r::register]] int find_name_pos_(doubles x, std::string name) {
  auto it = x.find(name.c_str());
  return it == x.end() ? -1 : static_cast<int>(std::distance(x.begin(), it)) + 1;
}

[[cpp4r::register]] void protect_one_(SEXP x, int n) {
  for (int i = 0; i < n; ++i) {
    const auto token = detail::store::insert(x);
    detail::store::release(token);
  }
}
