#pragma once

#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

#include "R_ext/Arith.h"
#include "cpp4r/R.hpp"
#include "cpp4r/attribute_proxy.hpp"
#include "cpp4r/list.hpp"
#include "cpp4r/r_vector.hpp"

namespace cpp4r {

class named_arg;
namespace writable {
class data_frame;
}

class data_frame : public list {
  using list::list;
  friend class writable::data_frame;

  explicit data_frame(list&& x) noexcept : list(std::move(x)) {}

  static R_xlen_t calc_nrow(SEXP x) noexcept {
    auto nms = Rf_getAttrib(x, R_RowNamesSymbol);
    bool has_short_rownames =
        (Rf_isInteger(nms) && Rf_xlength(nms) == 2 && INTEGER(nms)[0] == NA_INTEGER);
    if (has_short_rownames) return static_cast<R_xlen_t>(abs(INTEGER(nms)[1]));
    if (!Rf_isNull(nms)) return Rf_xlength(nms);
    if (Rf_xlength(x) == 0) return 0;
    return Rf_xlength(VECTOR_ELT(x, 0));
  }

 public:
  CPP4R_NODISCARD R_xlen_t nrow() const noexcept { return calc_nrow(*this); }
  CPP4R_NODISCARD R_xlen_t ncol() const noexcept { return size(); }
};

namespace writable {

class data_frame : public cpp4r::data_frame {
  writable::list set_data_frame_attributes(writable::list&& x) {
    return set_data_frame_attributes(std::move(x), calc_nrow(x));
  }

  static void check_nrow(R_xlen_t nrow) {
    if (nrow < 0 || nrow > std::numeric_limits<int>::max()) {
      throw std::length_error("Data frame row count is out of range");
    }
  }

  // SAFETY: Call inside `unwind_protect()`.
  static void set_attributes(SEXP x, R_xlen_t nrow) {
    SEXP rows = PROTECT(Rf_allocVector(INTSXP, 2));
    INTEGER(rows)[0] = NA_INTEGER;
    INTEGER(rows)[1] = -static_cast<int>(nrow);
    Rf_setAttrib(x, R_RowNamesSymbol, rows);
    SEXP klass = PROTECT(Rf_mkString("data.frame"));
    Rf_setAttrib(x, R_ClassSymbol, klass);
    UNPROTECT(2);
  }

  writable::list set_data_frame_attributes(writable::list&& x, R_xlen_t nrow) {
    check_nrow(nrow);
    unwind_protect([&] { set_attributes(x.data(), nrow); });
    return std::move(x);
  }

  // Columns, names, row names and class in one unwind context.
  static list from_named_args(std::initializer_list<named_arg> il) {
    const R_xlen_t nrow = il.size() == 0 ? 0 : Rf_xlength(il.begin()->value());
    check_nrow(nrow);
    return list(unwind_protect([&] {
      const R_xlen_t size = il.size();
      SEXP data = PROTECT(Rf_allocVector(VECSXP, size));
      SEXP names = PROTECT(Rf_allocVector(STRSXP, size));
      R_xlen_t i = 0;
      for (const auto& arg : il) {
        SET_VECTOR_ELT(data, i, arg.value());
        SET_STRING_ELT(names, i++, Rf_mkCharCE(arg.name(), CE_UTF8));
      }
      Rf_setAttrib(data, R_NamesSymbol, names);
      set_attributes(data, nrow);
      UNPROTECT(2);
      return data;
    }));
  }

 public:
  data_frame(const SEXP data) : cpp4r::data_frame(set_data_frame_attributes(data)) {}
  data_frame(const SEXP data, bool is_altrep)
      : cpp4r::data_frame(set_data_frame_attributes(data), is_altrep) {}
  data_frame(const SEXP data, bool is_altrep, R_xlen_t nrow)
      : cpp4r::data_frame(set_data_frame_attributes(data, nrow), is_altrep) {}
  data_frame(std::initializer_list<list> il)
      : cpp4r::data_frame(set_data_frame_attributes(writable::list(il))) {}
  data_frame(std::initializer_list<named_arg> il)
      : cpp4r::data_frame(from_named_args(il)) {}

  using cpp4r::data_frame::ncol;
  using cpp4r::data_frame::nrow;

  CPP4R_NODISCARD attribute_proxy<data_frame> attr(const char* name) const {
    return {*this, name};
  }
  CPP4R_NODISCARD attribute_proxy<data_frame> attr(const std::string& name) const {
    return {*this, name.c_str()};
  }
  CPP4R_NODISCARD attribute_proxy<data_frame> attr(SEXP name) const {
    return {*this, name};
  }
#if CPP4R_HAS_CXX17
  // C++17+: accept string_view directly, avoiding a temporary std::string
  CPP4R_NODISCARD attribute_proxy<data_frame> attr(std::string_view name) const {
    return {*this, name};
  }
#endif
  CPP4R_NODISCARD attribute_proxy<data_frame> names() const {
    return {*this, R_NamesSymbol};
  }
};

}  // namespace writable

}  // namespace cpp4r
