// Prototype: an awaiter may report "stopped" through 'bool await_stopped()'.
// It is asked at every explicit co_await and co_yield; on true the
// coroutine leaves every scope (no handler sees it), then
// promise.return_stopped() runs, then the final suspend point. An awaiter that
// may stop requires the promise to declare return_stopped(); one that cannot
// (no await_stopped(), or a static constexpr one returning false) requires
// nothing. The awaiters of initial_suspend() and final_suspend() must not be
// able to stop.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fsyntax-only -fcxx-exceptions -fexceptions -verify %s

#include "Inputs/std-coroutine.h"

struct may_stop {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  bool await_stopped() noexcept; // #may_stop
  void await_resume() noexcept;
};

struct never_stops {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  static constexpr bool await_stopped() noexcept { return false; }
  void await_resume() noexcept;
};

struct always_stops {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  static constexpr bool await_stopped() noexcept { return true; } // #always
  void await_resume() noexcept;
};

struct not_bool {};
struct bad_stopped {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  not_bool await_stopped() noexcept; // expected-note {{return type of 'await_stopped' is required to be contextually convertible to 'bool'}}
  void await_resume() noexcept;
};

// "Declares the member" is name lookup, as for return_void(): a constrained
// return_stopped() that is not satisfied still counts as declared.
template <bool Has, bool Noexcept> struct stopped_hook {};
template <bool Noexcept> struct stopped_hook<true, Noexcept> {
  void return_stopped() noexcept(Noexcept); // #return_stopped
};

template <bool HasReturnStopped, bool NoexceptReturnStopped = true,
          typename Initial = std::suspend_always,
          typename Final = std::suspend_always>
struct task {
  struct promise_type : stopped_hook<HasReturnStopped, NoexceptReturnStopped> {
    task get_return_object();
    Initial initial_suspend() noexcept;
    Final final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
  };
};

using stoppable = task<true>;
using legacy = task<false>;

stoppable ok() {
  co_await may_stop{};
  co_await never_stops{};
  co_await always_stops{};
  try {
    co_await may_stop{};
  } catch (...) {
  }
}

stoppable ok_yield_free() { co_await may_stop{}; }

legacy legacy_ok() {
  co_await never_stops{};      // statically never stops: no return_stopped() needed
  co_await std::suspend_always{};
}

legacy legacy_bad() {
  co_await may_stop{}; // expected-error-re {{awaiter type 'may_stop' may report a stop through 'await_stopped()', but the promise type 'std::coroutine_traits<legacy>::promise_type' {{.*}} does not declare the member 'return_stopped()'}}
                       // expected-note@#may_stop {{'await_stopped()' declared here}}
}

legacy legacy_always() {
  co_await always_stops{}; // expected-error {{awaiter type 'always_stops' may report a stop}}
                           // expected-note@#always {{'await_stopped()' declared here}}
}

stoppable bad_conversion() {
  co_await bad_stopped{}; // expected-error {{value of type 'not_bool' is not contextually convertible to 'bool'}}
}

// return_stopped() runs outside the body's handlers: it must not throw.
task<true, false> throwing_return_stopped() { // expected-error {{the expression '__promise.return_stopped()' is required to be non-throwing}}
  co_await may_stop{};                        // expected-note@#return_stopped {{must be declared with 'noexcept'}}
}

// A promise whose return_stopped() may throw is fine while nothing may stop.
task<true, false> throwing_unused() { co_await never_stops{}; }

// Neither implicit suspend point may stop, whether the promise declares
// return_stopped() or not.
task<true, true, never_stops, never_stops> suspend_points_ok() { co_return; }
task<true, true, may_stop> initial_bad() { // expected-error {{awaiter type 'may_stop' of the initial suspend point may report a stop through 'await_stopped()'}}
                                           // expected-note@-1 {{call to 'initial_suspend' implicitly required by the initial suspend point}}
                                           // expected-note@#may_stop {{'await_stopped()' declared here}}
  co_return;                               // expected-note {{function is a coroutine due to use of 'co_return' here}}
}
task<true, true, std::suspend_always, may_stop> final_bad() { // expected-error {{awaiter type 'may_stop' of the final suspend point may report a stop through 'await_stopped()'}}
                                                              // expected-note@-1 {{call to 'final_suspend' implicitly required by the final suspend point}}
                                                              // expected-note@#may_stop {{'await_stopped()' declared here}}
  co_return;                                                  // expected-note {{function is a coroutine due to use of 'co_return' here}}
}
task<false, true, always_stops> initial_always() { // expected-error {{awaiter type 'always_stops' of the initial suspend point may report a stop}}
                                                   // expected-note@-1 {{call to 'initial_suspend' implicitly required by the initial suspend point}}
                                                   // expected-note@#always {{'await_stopped()' declared here}}
  co_return;                                       // expected-note {{function is a coroutine due to use of 'co_return' here}}
}

// Templates: checked in each instantiation.
template <typename A> legacy tmpl() { co_await A{}; } // expected-error {{awaiter type 'may_stop' may report a stop}}
                                                      // expected-note@#may_stop {{'await_stopped()' declared here}}
template legacy tmpl<never_stops>();
template legacy tmpl<may_stop>(); // expected-note {{in instantiation of function template specialization 'tmpl<may_stop>' requested here}}
