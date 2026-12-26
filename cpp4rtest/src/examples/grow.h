/* roxygen
@title Grow a Vector on 'C++' Side (SEXP in, SEXP out)
@description Test suite
@param n length of the vector to grow
@export
*/
[[cpp4r::register]] cpp4r::writable::doubles grow_(R_xlen_t n) {
  cpp4r::writable::doubles x;
  R_xlen_t i = 0;
  while (i < n) {
    x.push_back(i++);
  }

  return x;
}

/* roxygen
@title Grow a Double Vector with Reserved Capacity
@description Test suite
@param n length of the vector
@export
*/
[[cpp4r::register]] cpp4r::writable::doubles grow_reserved_(R_xlen_t n) {
  cpp4r::writable::doubles out;
  out.reserve(n);
  for (R_xlen_t i = 0; i < n; ++i) out.push_back(i);
  return out;
}

/* roxygen
@title Fill a Preallocated Double Vector
@description Test suite
@param n length of the vector
@export
*/
[[cpp4r::register]] cpp4r::writable::doubles grow_preallocated_(R_xlen_t n) {
  cpp4r::writable::doubles out(n);
  for (R_xlen_t i = 0; i < n; ++i) out[i] = i;
  return out;
}

/* roxygen
@title Grow a Complex Vector on 'C++' Side (SEXP in, SEXP out)
@description Test suite
@param n length of the vector to grow
@export
*/
[[cpp4r::register]] cpp4r::writable::complexes grow_cplx_(R_xlen_t n) {
  cpp4r::writable::complexes x;
  R_xlen_t i = 0;
  while (i < n) {
    x.push_back(std::complex<double>(i, i));
    i++;
  }

  return x;
}
