#include <cpp11.hpp>

#include <R_ext/Random.h>
#include <iterator>
#include <map>
#include <unordered_map>
#include <vector>

using namespace cpp11;

[[cpp11::register]] double sum_dbl_for_(doubles x) {
  double sum = 0.;
  for (R_xlen_t i = 0; i < x.size(); ++i) sum += x[i];
  return sum;
}

[[cpp11::register]] double sum_dbl_foreach_(doubles x) {
  double sum = 0.;
  for (auto val : x) sum += val;
  return sum;
}

[[cpp11::register]] double sum_dbl_regions_(doubles x) { return sum_dbl_foreach_(x); }

[[cpp11::register]] double sum_int_for_(integers x) {
  double sum = 0.;
  for (R_xlen_t i = 0; i < x.size(); ++i) sum += x[i];
  return sum;
}

[[cpp11::register]] double sum_int_foreach_(integers x) {
  double sum = 0.;
  for (auto val : x) sum += val;
  return sum;
}

[[cpp11::register]] writable::doubles add_vec_for_(writable::doubles x, double num) {
  for (R_xlen_t i = 0; i < x.size(); ++i) x[i] = x[i] + num;
  return x;
}

[[cpp11::register]] writable::doubles grow_(R_xlen_t n) {
  writable::doubles out;
  for (R_xlen_t i = 0; i < n; ++i) out.push_back(i);
  return out;
}

[[cpp11::register]] writable::doubles grow_reserved_(R_xlen_t n) {
  writable::doubles out;
  out.reserve(n);
  for (R_xlen_t i = 0; i < n; ++i) out.push_back(i);
  return out;
}

[[cpp11::register]] writable::doubles grow_preallocated_(R_xlen_t n) {
  writable::doubles out(n);
  for (R_xlen_t i = 0; i < n; ++i) out[i] = i;
  return out;
}

namespace {
template <typename S>
writable::doubles slice_sums(const doubles_matrix<S>& x, int n) {
  writable::doubles out(n);
  int i = 0;
  for (auto slice : x) {
    double sum = 0.;
    for (auto val : slice) {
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
}  // namespace

[[cpp11::register]] writable::doubles col_sums_(doubles_matrix<by_column> x) {
  return slice_sums(x, x.ncol());
}

[[cpp11::register]] writable::doubles row_sums_(doubles_matrix<by_row> x) {
  return slice_sums(x, x.nrow());
}

[[cpp11::register]] writable::doubles_matrix<> matrix_add_(const doubles_matrix<>& x,
                                                           const doubles_matrix<>& y) {
  const int nrow = x.nrow(), ncol = x.ncol();
  if (nrow != y.nrow() || ncol != y.ncol()) stop("matrix dimensions must match");
  writable::doubles_matrix<> out(nrow, ncol);
  for (int j = 0; j < ncol; ++j) {
    for (int i = 0; i < nrow; ++i) out(i, j) = x(i, j) + y(i, j);
  }
  return out;
}

[[cpp11::register]] writable::logicals negate_logical_(logicals x) {
  writable::logicals out(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    out[i] = is_na(x[i]) ? r_bool(NA_LOGICAL) : r_bool(x[i] == r_bool(false));
  }
  return out;
}

[[cpp11::register]] writable::raws raw_xor_(raws x, raws mask) {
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

std::string random_string() {
  std::string out(10, '\0');
  for (auto& c : out) c = 'a' + static_cast<int>(26 * unif_rand());
  return out;
}
}  // namespace

[[cpp11::register]] writable::strings grow_strings_(R_xlen_t n, int seed) {
  package("base")["set.seed"](seed);
  rng_scope scope;
  writable::strings out;
  for (R_xlen_t i = 0; i < n; ++i) out.push_back(random_string());
  return out;
}

[[cpp11::register]] writable::strings assign_(R_xlen_t n, int seed) {
  package("base")["set.seed"](seed);
  rng_scope scope;
  writable::strings out(n);
  for (R_xlen_t i = 0; i < n; ++i) out[i] = random_string();
  return out;
}

[[cpp11::register]] list pairlist_to_list_(SEXP x) {
  if (x == R_NilValue || x == R_MissingArg) return writable::list(R_xlen_t{0});
  if (TYPEOF(x) != LISTSXP && TYPEOF(x) != DOTSXP) stop("Expected a pairlist");
  return safe[Rf_PairToVectorList](x);
}

[[cpp11::register]] writable::list list_of_strings_() {
  writable::list_of<writable::strings> out(2);
  out[0] = writable::strings({"hello", "world"});
  out[1] = writable::strings({"foo", "bar", "baz"});
  return SEXP(out);
}

[[cpp11::register]] writable::list named_list_push_back_() {
  using namespace cpp11::literals;
  writable::list out;
  out.push_back("one"_nm = 1.);
  out.push_back("two"_nm = 2.);
  out.push_back("three"_nm = 3.);
  out.push_back("four"_nm = 4);
  out.push_back("five"_nm = false);
  out.push_back("six"_nm = "six");
  out.push_back("seven"_nm = std::string("seven"));
  out.push_back("eight"_nm = std::vector<int>{8, 8, 8});
  out.push_back("nine"_nm = std::vector<double>{9., 9., 9.});
  out.push_back("ten"_nm = std::vector<std::string>{"ten", "ten"});
  return out;
}

namespace {
template <typename Map>
writable::list map_to_list(const doubles& x) {
  Map counts;
  for (R_xlen_t i = 0; i < x.size(); ++i) ++counts[x[i]];
  writable::list out(counts.size());
  writable::doubles keys(counts.size());
  R_xlen_t i = 0;
  for (const auto& entry : counts) {
    keys[i] = entry.first;
    out[i++] = as_sexp(entry.second);
  }
  out.attr("names") = keys;
  return out;
}
}  // namespace

[[cpp11::register]] writable::list ordered_map_to_list_(doubles x) {
  return map_to_list<std::map<double, int>>(x);
}

[[cpp11::register]] writable::list unordered_map_to_list_(doubles x) {
  return map_to_list<std::unordered_map<double, int>>(x);
}

[[cpp11::register]] writable::list data_frame_() {
  using namespace cpp11::literals;
  writable::list out({"nums"_nm = {1, 2, 3}, "letters"_nm = {"x", "y", "z"}});
  out.attr("class") = "data.frame";
  out.attr("row.names") = {NA_INTEGER, -3};
  return out;
}

[[cpp11::register]] writable::integers findInterval2(doubles x, doubles breaks) {
  writable::integers out(x.size());
  R_xlen_t i = 0;
  // Avoid copying cpp11's buffered iterators at each binary-search step.
  for (auto val : x) {
    R_xlen_t lo = 0, hi = breaks.size();
    while (lo < hi) {
      const R_xlen_t mid = lo + (hi - lo) / 2;
      if (val < breaks[mid]) {
        hi = mid;
      } else {
        lo = mid + 1;
      }
    }
    out[i++] = lo;
  }
  return out;
}

[[cpp11::register]] int find_name_pos_(doubles x, std::string name) {
  auto it = x.find(name.c_str());
  return it == x.end() ? -1 : std::distance(x.begin(), it) + 1;
}

[[cpp11::register]] int env_get_int_(environment env, std::string name) {
  return as_cpp<int>(SEXP(env[name]));
}

[[cpp11::register]] void protect_one_(SEXP x, int n) {
  for (int i = 0; i < n; ++i) {
    SEXP token = detail::store::insert(x);
    detail::store::release(token);
  }
}

[[cpp11::register]] SEXP nullable_extptr_1() {
  // cpp11's external_pointer constructor does not map nullptr to R NULL.
  return R_NilValue;
}

[[cpp11::register]] bool weak_ref_make_alive_(SEXP key, SEXP value) {
  sexp ref(safe[R_MakeWeakRef](key, value, R_NilValue, FALSE));
  return R_WeakRefKey(ref) != R_NilValue;
}
