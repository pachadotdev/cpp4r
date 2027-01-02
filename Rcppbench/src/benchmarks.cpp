#include <Rcpp.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <unordered_map>
#include <vector>

using namespace Rcpp;

// [[Rcpp::export(rng = false)]]
double sum_dbl_for_(NumericVector x) {
  double sum = 0.;
  for (R_xlen_t i = 0; i < x.size(); ++i) sum += x[i];
  return sum;
}

// [[Rcpp::export(rng = false)]]
double sum_dbl_foreach_(NumericVector x) {
  double sum = 0.;
  for (auto val : x) sum += val;
  return sum;
}

// [[Rcpp::export(rng = false)]]
double sum_dbl_regions_(NumericVector x) { return sum_dbl_foreach_(x); }

// [[Rcpp::export(rng = false)]]
double sum_int_for_(IntegerVector x) {
  double sum = 0.;
  for (R_xlen_t i = 0; i < x.size(); ++i) sum += x[i];
  return sum;
}

// [[Rcpp::export(rng = false)]]
double sum_int_foreach_(IntegerVector x) {
  double sum = 0.;
  for (auto val : x) sum += val;
  return sum;
}

// [[Rcpp::export(rng = false)]]
NumericVector add_vec_for_(NumericVector x, double num) {
  NumericVector out = clone(x);
  for (R_xlen_t i = 0; i < out.size(); ++i) out[i] += num;
  return out;
}

namespace {
template <typename Vector, typename Generate>
Vector grow_vector(R_xlen_t n, Generate next) {
  // Rcpp's push_back reallocates each time. Grow geometrically as cpp4r does.
  Vector out(0);
  for (R_xlen_t i = 0; i < n; ++i) {
    if (i == out.size()) {
      Vector larger(i == 0 ? 1 : 2 * i);
      std::copy(out.begin(), out.end(), larger.begin());
      out = larger;
    }
    out[i] = next(i);
  }
  if (out.size() == n) return out;
  Vector trimmed(n);
  std::copy_n(out.begin(), n, trimmed.begin());
  return trimmed;
}

template <typename Slice>
void slice_sum(const Slice& slice, double& sum) {
  sum = 0.;
  for (double val : slice) {
    if (R_IsNA(val)) {
      sum = NA_REAL;
      break;
    }
    sum += val;
  }
}
}  // namespace

// [[Rcpp::export(rng = false)]]
NumericVector grow_(R_xlen_t n) {
  if (n < 0) return NumericVector(0);
  std::vector<double> out;
  for (R_xlen_t i = 0; i < n; ++i) out.push_back(i);
  return wrap(out);
}

// [[Rcpp::export(rng = false)]]
NumericVector grow_preallocated_(R_xlen_t n) {
  NumericVector out(n);
  for (R_xlen_t i = 0; i < n; ++i) out[i] = i;
  return out;
}

// [[Rcpp::export(rng = false)]]
NumericVector col_sums_(NumericMatrix x) {
  NumericVector out(x.ncol());
  for (int j = 0; j < x.ncol(); ++j) slice_sum(x.column(j), out[j]);
  return out;
}

// [[Rcpp::export(rng = false)]]
NumericVector row_sums_(NumericMatrix x) {
  NumericVector out(x.nrow());
  for (int i = 0; i < x.nrow(); ++i) slice_sum(x.row(i), out[i]);
  return out;
}

// [[Rcpp::export(rng = false)]]
NumericMatrix matrix_add_(const NumericMatrix& x, const NumericMatrix& y) {
  const int nrow = x.nrow(), ncol = x.ncol();
  if (nrow != y.nrow() || ncol != y.ncol()) stop("matrix dimensions must match");
  NumericMatrix out(nrow, ncol);
  for (int j = 0; j < ncol; ++j) {
    for (int i = 0; i < nrow; ++i) out(i, j) = x(i, j) + y(i, j);
  }
  return out;
}

// [[Rcpp::export(rng = false)]]
Rcomplex sum_cplx_foreach_(ComplexVector x) {
  Rcomplex sum{0., 0.};
  for (Rcomplex val : x) {
    sum.r += val.r;
    sum.i += val.i;
  }
  return sum;
}

// [[Rcpp::export(rng = false)]]
ComplexVector complex_add_(ComplexVector x, ComplexVector y) {
  if (x.size() != y.size()) stop("complex vector lengths must match");
  ComplexVector out(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    out[i] = Rcomplex{x[i].r + y[i].r, x[i].i + y[i].i};
  }
  return out;
}

// [[Rcpp::export(rng = false)]]
ComplexVector grow_cplx_(R_xlen_t n) {
  if (n < 0) return ComplexVector(0);
  return grow_vector<ComplexVector>(
      n, [](R_xlen_t i) { return Rcomplex{double(i), double(i)}; });
}

// [[Rcpp::export(rng = false)]]
LogicalVector negate_logical_(LogicalVector x) {
  LogicalVector out(x.size());
  for (R_xlen_t i = 0; i < x.size(); ++i) {
    int val = x[i];
    out[i] = val == NA_LOGICAL ? NA_LOGICAL : !val;
  }
  return out;
}

// [[Rcpp::export(rng = false)]]
RawVector raw_xor_(RawVector x, RawVector mask) {
  if (mask.size() != 1) stop("mask must be a single byte");
  const R_xlen_t n = x.size();
  RawVector out(n);
  const Rbyte m = mask[0];
  for (R_xlen_t i = 0; i < n; ++i) out[i] = x[i] ^ m;
  return out;
}

namespace {
std::string draw_random_string() {
  std::string out(10, '\0');
  for (auto& c : out) c = 'a' + static_cast<int>(26 * unif_rand());
  return out;
}
}  // namespace

// [[Rcpp::export(rng = false)]]
CharacterVector grow_strings_(R_xlen_t n, int seed) {
  Function set_seed = Environment::base_env()["set.seed"];
  set_seed(seed);
  if (n < 0) stop("length must be nonnegative");
  RNGScope scope;
  return grow_vector<CharacterVector>(n, [](R_xlen_t) { return draw_random_string(); });
}

// [[Rcpp::export(rng = false)]]
CharacterVector assign_(R_xlen_t n, int seed) {
  Function set_seed = Environment::base_env()["set.seed"];
  set_seed(seed);
  if (n < 0) stop("length must be nonnegative");
  RNGScope scope;
  CharacterVector out(n);
  for (R_xlen_t i = 0; i < n; ++i) out[i] = draw_random_string();
  return out;
}

// [[Rcpp::export(rng = false)]]
SEXP pairlist_to_list_(SEXP x) {
  if (x == R_NilValue || x == R_MissingArg) return List(0);
  if (TYPEOF(x) != LISTSXP && TYPEOF(x) != DOTSXP) stop("Expected a pairlist");
  return Rcpp::unwindProtect([&] { return Rf_PairToVectorList(x); });
}

// [[Rcpp::export(rng = false)]]
List list_of_strings_() {
  List out(2);
  out[0] = CharacterVector{"hello", "world"};
  out[1] = CharacterVector{"foo", "bar", "baz"};
  return out;
}

// [[Rcpp::export(rng = false)]]
List named_list_push_back_() {
  List out;
  out.push_back(1., "one");
  out.push_back(2., "two");
  out.push_back(3., "three");
  out.push_back(4, "four");
  out.push_back(false, "five");
  out.push_back("six", "six");
  out.push_back(std::string("seven"), "seven");
  out.push_back(IntegerVector{8, 8, 8}, "eight");
  out.push_back(NumericVector{9., 9., 9.}, "nine");
  out.push_back(CharacterVector{"ten", "ten"}, "ten");
  return out;
}

namespace {
template <typename Map>
List map_to_list(const NumericVector& x) {
  Map counts;
  for (R_xlen_t i = 0; i < x.size(); ++i) ++counts[x[i]];
  const R_xlen_t n = counts.size();
  List out(n);
  NumericVector keys(n);
  R_xlen_t i = 0;
  for (const auto& entry : counts) {
    keys[i] = entry.first;
    out[i++] = entry.second;
  }
  out.attr("names") = keys;
  return out;
}
}  // namespace

// [[Rcpp::export(rng = false)]]
List ordered_map_to_list_(NumericVector x) {
  return map_to_list<std::map<double, int>>(x);
}

// [[Rcpp::export(rng = false)]]
List unordered_map_to_list_(NumericVector x) {
  return map_to_list<std::unordered_map<double, int>>(x);
}

// [[Rcpp::export(rng = false)]]
List data_frame_() {
  List out = List::create(_["nums"] = IntegerVector{1, 2, 3},
                          _["letters"] = CharacterVector{"x", "y", "z"});
  out.attr("class") = "data.frame";
  out.attr("row.names") = IntegerVector{NA_INTEGER, -3};
  return out;
}

// [[Rcpp::export(rng = false)]]
IntegerVector findInterval2(NumericVector x, NumericVector breaks) {
  IntegerVector out(x.size());
  auto it = out.begin();
  for (auto val : x) {
    auto pos = std::upper_bound(breaks.begin(), breaks.end(), val);
    *it++ = std::distance(breaks.begin(), pos);
  }
  return out;
}

// [[Rcpp::export(rng = false)]]
int find_name_pos_(NumericVector x, std::string name) {
  SEXP names = x.names();
  for (R_xlen_t i = 0; i < Rf_xlength(names); ++i) {
    if (std::strcmp(Rf_translateCharUTF8(STRING_ELT(names, i)), name.c_str()) == 0)
      return i + 1;
  }
  return -1;
}

// [[Rcpp::export(rng = false)]]
int env_get_int_(Environment env, std::string name) { return as<int>(env[name]); }

// [[Rcpp::export(rng = false)]]
void protect_one_(SEXP x, int n) {
  for (int i = 0; i < n; ++i) {
    RObject protected_x(x);
  }
}

// [[Rcpp::export(rng = false)]]
SEXP nullable_extptr_1() {
  // An Rcpp XPtr with a null address is not R NULL.
  return R_NilValue;
}

// [[Rcpp::export(rng = false)]]
bool weak_ref_make_alive_(SEXP key, SEXP value) {
  Shield<SEXP> ref(
      Rcpp::unwindProtect([&] { return R_MakeWeakRef(key, value, R_NilValue, FALSE); }));
  return R_WeakRefKey(ref) != R_NilValue;
}
