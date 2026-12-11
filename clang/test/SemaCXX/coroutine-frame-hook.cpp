// Prototype (variant A, "frame hook"): promise.unhandled_stopped() is a hook
// known to the language. It is called through a type-erased handle by
// __builtin_coro_set_stopped() (the proposed
// std::coroutine_handle<>::set_stopped()), so it must not throw and its result
// must convert to std::coroutine_handle<>.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fsyntax-only -verify %s

#include "Inputs/std-coroutine.h"

static_assert(__has_builtin(__builtin_coro_set_stopped));

template <typename Hook> struct task {
  struct promise_type : Hook {
    task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
  };
};

struct no_hook {};
struct good_hook {
  std::coroutine_handle<> unhandled_stopped() noexcept;
};
struct typed_hook { // a typed handle converts to coroutine_handle<>
  std::coroutine_handle<good_hook> unhandled_stopped() noexcept;
};
struct throwing_hook {
  std::coroutine_handle<> unhandled_stopped(); // expected-note 2 {{must be declared with 'noexcept'}}
};
struct wrong_type_hook {
  int unhandled_stopped() noexcept;
};
struct hook_with_parameter {
  std::coroutine_handle<> unhandled_stopped(int) noexcept; // expected-note {{'unhandled_stopped' declared here}}
};

task<no_hook> a() { co_return; }
task<good_hook> b() { co_return; }
task<typed_hook> c() { co_return; }
task<throwing_hook> d() { co_return; } // expected-error {{the expression '__promise.unhandled_stopped()' is required to be non-throwing}}
task<wrong_type_hook> e() { co_return; } // expected-error {{the result of '__promise.unhandled_stopped()' (of type 'int') is required to be convertible to 'std::coroutine_handle<void>'}}
task<hook_with_parameter> f() { co_return; } // expected-error {{too few arguments to function call}}

// Templates: checked in each instantiation.
template <typename Hook> task<Hook> g() { co_return; }
template task<good_hook> g<good_hook>();
template task<throwing_hook> g<throwing_hook>(); // expected-note {{in instantiation of function template specialization}}
// expected-error@-3 {{the expression '__promise.unhandled_stopped()' is required to be non-throwing}}

// The builtin itself: an untyped frame address in, the next one out.
void *next(std::coroutine_handle<> h) {
  return __builtin_coro_set_stopped(h.address());
}
