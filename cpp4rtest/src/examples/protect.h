/* roxygen
@title Protect One Object Using R API
@description Test suite
@param x object to protect
@param n number of times to protect
@export
*/
[[cpp4r::register]] void protect_one_rapi_(SEXP x, int n) {
  for (R_xlen_t i = 0; i < n; ++i) {
    PROTECT(x);
    UNPROTECT(1);
  }
}

/* roxygen
@title Protect One Object Using cpp4r Store
@description Test suite
@param x object to protect
@param n number of times to protect
@export
*/
[[cpp4r::register]] void protect_one_sexp_(SEXP x, int n) {
  for (R_xlen_t i = 0; i < n; ++i) {
    cpp4r::sexp y(x);
  }
}

/* roxygen
@title Protect One Object Using cpp4r Store
@description Test suite
@param x object to protect
@param n number of times to protect
@export
*/
[[cpp4r::register]] void protect_one_(SEXP x, int n) {
  for (R_xlen_t i = 0; i < n; ++i) {
    const auto p = cpp4r::detail::store::insert(x);
    cpp4r::detail::store::release(p);
  }
}

/* roxygen
@title Protect One Object Using R_PreserveObject
@description Test suite
@param x object to protect
@param n number of times to protect
@export
*/
[[cpp4r::register]] void protect_one_preserve_(SEXP x, int n) {
  for (R_xlen_t i = 0; i < n; ++i) {
    R_PreserveObject(x);
    R_ReleaseObject(x);
  }
}

// Note: The internal protections here are actually uneeded, but it is a useful way to
// benchmark them

/* roxygen
@title Protect Many Objects Using R API
@description Test suite
@param n number of objects to protect
@export
*/
[[cpp4r::register]] void protect_many_rapi_(int n) {
  std::vector<SEXP> res;
  for (R_xlen_t i = 0; i < n; ++i) {
    res.push_back(PROTECT(Rf_ScalarInteger(n)));
  }

  for (R_xlen_t i = n - 1; i >= 0; --i) {
    SEXP x = res[i];
    (void)x;  // silence unused variable warning while preserving behavior
    UNPROTECT(1);
    res.pop_back();
  }
}

/* roxygen
@title Protect Many Objects Using cpp4r Store
@description Test suite
@param n number of objects to protect
@export
*/
[[cpp4r::register]] void protect_many_(int n) {
  std::vector<cpp4r::detail::store::token> res;
  for (R_xlen_t i = 0; i < n; ++i) {
    res.push_back(cpp4r::detail::store::insert(Rf_ScalarInteger(n)));
  }

  for (R_xlen_t i = n - 1; i >= 0; --i) {
    const auto x = res[i];
    cpp4r::detail::store::release(x);
    res.pop_back();
  }
}

/* roxygen
@title Protect Many Objects Using cpp4r SEXP
@description Test suite
@param n number of objects to protect
@export
*/
[[cpp4r::register]] void protect_many_sexp_(int n) {
  std::vector<cpp4r::sexp> res;
  for (R_xlen_t i = 0; i < n; ++i) {
    res.push_back(Rf_ScalarInteger(n));
  }

  for (R_xlen_t i = n - 1; i >= 0; --i) {
    res.pop_back();
  }
}

[[cpp4r::register]] bool protection_store_reuse_() {
  const auto before = cpp4r::detail::store::count();
  {
    std::vector<cpp4r::sexp> values;
    constexpr int n = 193;
    values.reserve(n);
    for (int i = 0; i < n; ++i) values.emplace_back(cpp4r::safe[Rf_ScalarInteger](i));
    for (int i = 0; i < n; i += 2) values[i] = cpp4r::sexp{};
    cpp4r::safe[R_gc]();
    for (int i = 0; i < n; i += 2) values[i] = cpp4r::safe[Rf_ScalarInteger](-i);
    cpp4r::safe[R_gc]();
    for (int i = 0; i < n; ++i) {
      if (INTEGER_ELT(values[i], 0) != (i % 2 == 0 ? -i : i)) return false;
    }
  }
  return cpp4r::detail::store::count() == before;
}

/* roxygen
@title Protect Many Objects Using R_PreserveObject
@description Test suite
@param n number of objects to protect
@export
*/
[[cpp4r::register]] void protect_many_preserve_(int n) {
  std::vector<cpp4r::sexp> res;
  for (R_xlen_t i = 0; i < n; ++i) {
    SEXP x = Rf_ScalarInteger(n);
    R_PreserveObject(x);
    res.push_back(x);
  }

  for (R_xlen_t i = n - 1; i >= 0; --i) {
    SEXP x = res[i];
    R_ReleaseObject(x);
    res.pop_back();
  }
}
