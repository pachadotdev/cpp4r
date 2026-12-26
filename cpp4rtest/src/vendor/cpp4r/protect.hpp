#pragma once

#include <csetjmp>    // for longjmp, setjmp, jmp_buf
#include <exception>  // for exception
#include <stdexcept>  // for std::runtime_error
#include <string>     // for string, basic_string
#include <tuple>      // for tuple, make_tuple, std::apply (C++17)
#include <vector>

// C++14+: std::index_sequence and std::make_index_sequence
#if CPP4R_HAS_CXX14
#include <utility>  // for std::index_sequence, std::make_index_sequence
#endif

// NB: cpp4r/R.hpp must precede R_ext/Error.h to ensure R_NO_REMAP is defined
#include "cpp4r/R.hpp"            // for R’s C interface (e.g., for SEXP)
#include "cpp4r/cpp_version.hpp"  // for CPP4R_ALWAYS_INLINE, CPP4R_LIKELY, etc.
// C++17+: std::string_view for zero-allocation string argument passing
#if CPP4R_HAS_CXX17
#include <string_view>
#endif
#include "R_ext/Boolean.h"  // for Rboolean
#include "R_ext/Error.h"    // for Rf_error, Rf_warning
#include "R_ext/Print.h"    // for REprintf
#include "R_ext/Utils.h"    // for R_CheckUserInterrupt

namespace cpp4r {
class unwind_exception : public std::exception {
 public:
  SEXP token;
  unwind_exception(SEXP token_) : token(token_) {}
};

namespace detail {
template <typename Fun>
SEXP unwind_protect_with_token(Fun&& code, SEXP token) {
  std::jmp_buf jmpbuf;
  if (setjmp(jmpbuf)) {
    throw unwind_exception(token);
  }

  SEXP res = R_UnwindProtect(
      [](void* data) -> SEXP {
        auto callback = static_cast<decltype(&code)>(data);
        return static_cast<Fun&&>(*callback)();
      },
      &code,
      [](void* jmpbuf, Rboolean jump) {
        if (jump == TRUE) {
          // We need to first jump back into the C++ stacks because you can't safely
          // throw exceptions from C stack frames.
          longjmp(*static_cast<std::jmp_buf*>(jmpbuf), 1);
        }
      },
      &jmpbuf, token);

  // R_UnwindProtect adds the result to the CAR of the continuation token,
  // which implicitly protects the result. However if there is no error and
  // R_UwindProtect does a normal exit the memory shouldn't be protected, so we
  // unset it here before returning the value ourselves.
  SETCAR(token, R_NilValue);

  return res;
}
}  // namespace detail

// Unwind protection from C longjmp's, like those used in R error handling.
template <typename Fun, typename = typename std::enable_if<std::is_same<
                            decltype(std::declval<Fun&&>()()), SEXP>::value>::type>
SEXP unwind_protect(Fun&& code) {
  static SEXP token = [] {
    SEXP res = R_MakeUnwindCont();
    R_PreserveObject(res);
    return res;
  }();
  return detail::unwind_protect_with_token(std::forward<Fun>(code), token);
}

template <typename Fun, typename = typename std::enable_if<std::is_same<
                            decltype(std::declval<Fun&&>()()), void>::value>::type>
void unwind_protect(Fun&& code) {
  (void)unwind_protect([&] {
    std::forward<Fun>(code)();
    return R_NilValue;
  });
}

template <typename Fun, typename R = decltype(std::declval<Fun&&>()())>
typename std::enable_if<!std::is_same<R, SEXP>::value && !std::is_same<R, void>::value,
                        R>::type
unwind_protect(Fun&& code) {
  R out;
  (void)unwind_protect([&] {
    out = std::forward<Fun>(code)();
    return R_NilValue;
  });
  return out;
}

namespace detail {

// C++11: custom index_sequence / make_index_sequence (added to <utility> in C++14)
#if !CPP4R_HAS_CXX14
template <size_t...>
struct index_sequence {
  using type = index_sequence;
};

template <typename, size_t>
struct appended_sequence;

template <std::size_t... I, std::size_t J>
struct appended_sequence<index_sequence<I...>, J> : index_sequence<I..., J> {};

template <size_t N>
struct make_index_sequence
    : appended_sequence<typename make_index_sequence<N - 1>::type, N - 1> {};

template <>
struct make_index_sequence<0> : index_sequence<> {};
#else
// C++14+: use the standard library
using std::index_sequence;
using std::make_index_sequence;
#endif

// C++11/14: custom apply() (std::apply not available until C++17 in <tuple>)
#if !CPP4R_HAS_CXX17
template <typename F, typename... Aref, size_t... I>
decltype(std::declval<F&&>()(std::declval<Aref>()...)) apply(
    F&& f, std::tuple<Aref...>&& a, const index_sequence<I...>&) {
  return std::forward<F>(f)(std::get<I>(std::move(a))...);
}

template <typename F, typename... Aref>
decltype(std::declval<F&&>()(std::declval<Aref>()...)) apply(F&& f,
                                                             std::tuple<Aref...>&& a) {
  return apply(std::forward<F>(f), std::move(a), make_index_sequence<sizeof...(Aref)>{});
}

// overload to silence a compiler warning that the (empty) tuple parameter is set but
// unused
template <typename F>
decltype(std::declval<F&&>()()) apply(F&& f, std::tuple<>&&) {
  return std::forward<F>(f)();
}
#endif

template <typename F, typename... Aref>
struct closure {
  decltype(std::declval<F*>()(std::declval<Aref>()...)) operator()() && {
#if CPP4R_HAS_CXX17
    // C++17+: std::apply from <tuple>; function pointer is directly callable
    return std::apply(ptr_, std::move(arefs_));
#else
    return apply(ptr_, std::move(arefs_));
#endif
  }
  F* ptr_;
  std::tuple<Aref...> arefs_;
};

}  // namespace detail

struct protect {
  template <typename F>
  struct function {
    template <typename... A>
    decltype(std::declval<F*>()(std::declval<A&&>()...)) operator()(A&&... a) const {
      // workaround to support gcc4.8, which can't capture a parameter pack
      return unwind_protect(
          detail::closure<F, A&&...>{ptr_, std::forward_as_tuple(std::forward<A>(a)...)});
    }

    F* ptr_;
  };

  // May not be applied to a function bearing attributes, which interfere with linkage on
  // some compilers; use an appropriately attributed alternative. (For example, Rf_error
  // bears the [[noreturn]] attribute and must be protected with safe.noreturn rather
  // than safe.operator[]).
  template <typename F>
  constexpr function<F> operator[](F* raw) const {
    return {raw};
  }

  template <typename F>
  struct noreturn_function {
    template <typename... A>
    void operator() [[noreturn]] (A&&... a) const {
      // workaround to support gcc4.8, which can't capture a parameter pack
      unwind_protect(
          detail::closure<F, A&&...>{ptr_, std::forward_as_tuple(std::forward<A>(a)...)});
      // Compiler hint to allow [[noreturn]] attribute; this is never executed since
      // the above call will not return.
      throw std::runtime_error("[[noreturn]]");
    }
    F* ptr_;
  };

  template <typename F>
  constexpr noreturn_function<F> noreturn(F* raw) const {
    return {raw};
  }
};
constexpr struct protect safe = {};

inline void check_user_interrupt() { safe[R_CheckUserInterrupt](); }

template <typename... Args>
void stop [[noreturn]] (const char* fmt, Args... args) {
  safe.noreturn(Rf_errorcall)(R_NilValue, fmt, args...);
}

template <typename... Args>
void stop [[noreturn]] (const std::string& fmt, Args... args) {
  safe.noreturn(Rf_errorcall)(R_NilValue, fmt.c_str(), args...);
}

template <typename... Args>
void warning(const char* fmt, Args... args) {
  safe[Rf_warningcall](R_NilValue, fmt, args...);
}

template <typename... Args>
void warning(const std::string& fmt, Args... args) {
  safe[Rf_warningcall](R_NilValue, fmt.c_str(), args...);
}

#if CPP4R_HAS_CXX17
// C++17+: accept string_view directly, avoiding a temporary std::string
template <typename... Args>
void stop [[noreturn]] (std::string_view fmt, Args... args) {
  std::string s(fmt);
  safe.noreturn(Rf_errorcall)(R_NilValue, s.c_str(), args...);
}

template <typename... Args>
void warning(std::string_view fmt, Args... args) {
  std::string s(fmt);
  safe[Rf_warningcall](R_NilValue, s.c_str(), args...);
}
#endif

namespace detail {

// The inline accessor shares one pool across translation units; only its R
// vector contains object references. Slot indices remain valid across growth.
namespace store {

using token = R_xlen_t;
constexpr token no_token = -1;

struct root_pool {
  SEXP values = nullptr;
  token* free_next = nullptr;
  token capacity = 0;
  token free_head = no_token;
  R_xlen_t live = 0;
};

inline root_pool& pool() {
  static root_pool state;
  return state;
}

CPP4R_NOINLINE inline void grow(root_pool& state, SEXP x) {
  if (state.capacity == R_XLEN_T_MAX) throw std::length_error("Protection store is full");
  const token size = state.capacity == 0                 ? 64
                     : state.capacity > R_XLEN_T_MAX / 2 ? R_XLEN_T_MAX
                                                         : state.capacity * 2;
  // Keep allocation and the vector's static initialization off the hot path.
  static std::vector<token> links;
  if (static_cast<size_t>(size) > links.size()) {
    links.resize(static_cast<size_t>(size));
    state.free_next = links.data();
  }

  PROTECT(x);
  // Use a per-call continuation: GC during growth can run a finalizer that
  // allocates another cpp4r object.
  SEXP continuation = PROTECT(R_MakeUnwindCont());
  detail::unwind_protect_with_token(
      [&] {
        SEXP values = PROTECT(Rf_allocVector(VECSXP, size));
        R_PreserveObject(values);
        if (state.capacity < size) {
          SEXP old = state.values;
          for (token i = 0; i < state.capacity; ++i) {
            SET_VECTOR_ELT(values, i, VECTOR_ELT(old, i));
          }
          for (token i = state.capacity; i < size - 1; ++i) {
            state.free_next[i] = i + 1;
          }
          state.free_next[size - 1] = state.free_head;
          state.free_head = state.capacity;
          state.values = values;
          state.capacity = size;
          if (old != nullptr) R_ReleaseObject(old);
        } else {
          R_ReleaseObject(values);
        }
        UNPROTECT(1);
        return R_NilValue;
      },
      continuation);
  // On error the continuation stays rooted until R_ContinueUnwind restores the stack.
  UNPROTECT(2);
}

CPP4R_ALWAYS_INLINE token insert(SEXP x) {
  if (CPP4R_UNLIKELY(x == R_NilValue)) return no_token;
  root_pool& state = pool();
  while (CPP4R_UNLIKELY(state.free_head == no_token)) {
    grow(state, x);
  }
  const token slot = state.free_head;
  state.free_head = state.free_next[slot];
  // A valid write into the ordinary, rooted VECSXP cannot allocate.
  SET_VECTOR_ELT(state.values, slot, x);
  ++state.live;
  return slot;
}

CPP4R_ALWAYS_INLINE void release(token slot) noexcept {
  if (CPP4R_UNLIKELY(slot == no_token)) return;
  root_pool& state = pool();
  SET_VECTOR_ELT(state.values, slot, R_NilValue);
  state.free_next[slot] = state.free_head;
  state.free_head = slot;
  --state.live;
}

inline R_xlen_t count() { return pool().live; }

inline void print() {
  REprintf("Preserved objects count: %" CPP4R_PRIdXLEN_T "\n", count());
}

}  // namespace store

}  // namespace detail

}  // namespace cpp4r
