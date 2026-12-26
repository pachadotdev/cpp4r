/* roxygen
@title Create a Data Frame on 'C++' Side (SEXP in, SEXP out)
@description Test suite
@export
*/
[[cpp4r::register]] SEXP data_frame_() {
  using namespace cpp4r::literals;
  return cpp4r::writable::data_frame({
      "nums"_nm = {1, 2, 3},
      "letters"_nm = {"x", "y", "z"},
  });
}
