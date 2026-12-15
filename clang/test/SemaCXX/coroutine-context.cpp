// Prototype of the proposed std::current_coroutine_context(), spelled
// __builtin_current_coroutine_context(): in a default argument it is
// evaluated at the call site and yields promise.context() of the calling
// coroutine. It is ill-formed outside a coroutine and where the promise has no
// context().

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fsyntax-only -verify %s

#include "Inputs/std-coroutine.h"

static_assert(__has_builtin(__builtin_current_coroutine_context));

struct ctx_t {
  int id;
};
struct from_ctx {
  from_ctx(ctx_t);
};

struct task {
  struct promise_type {
    task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
    ctx_t context() const noexcept;
  };
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  void await_resume();
};

struct no_context_task {
  struct promise_type {
    no_context_task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
  };
};

task callee(ctx_t c = __builtin_current_coroutine_context()); // #callee
task converting(from_ctx c = __builtin_current_coroutine_context());
task by_ref(const ctx_t &c = __builtin_current_coroutine_context());
task wrong_type(int c = __builtin_current_coroutine_context()); // #wrong

// --- well-formed ---

task caller() {
  co_await callee();             // the context is the caller's promise.context()
  co_await converting();         // converted to the parameter's type
  co_await by_ref();
  auto t = callee();             // also when the task is not awaited at once
  co_await t;
  ctx_t mine = __builtin_current_coroutine_context();
  co_await callee(mine);         // explicit
  static_assert(__is_same(decltype(__builtin_current_coroutine_context()), ctx_t));
}

// A wrapper that is not a coroutine takes the context as a parameter and passes
// it on; its default argument is evaluated in the coroutine that calls it.
task wrapper(ctx_t c = __builtin_current_coroutine_context()) { return callee(c); }
task uses_wrapper() { co_await wrapper(); }

// Nothing is evaluated in an unevaluated operand.
using callee_result = decltype(callee());

// Templates: resolved in each instantiation.
template <typename T> task tmpl(T) {
  co_await callee();
  ctx_t c = __builtin_current_coroutine_context();
  (void)c;
}
template task tmpl(int);

// --- ill-formed: no enclosing coroutine ---

task plain() {
  return callee(); // expected-error {{'__builtin_current_coroutine_context()' used in 'plain', which is not a coroutine}}
                   // expected-note@-1 {{a function that is not a coroutine must take the context as a parameter and pass it on}}
                   // expected-note@#callee {{in the default argument of parameter 'c' of 'callee', used here}}
}

task global = callee(); // expected-error {{'__builtin_current_coroutine_context()' can only be used in the body of a coroutine or in a default argument}}
                        // expected-note@#callee {{in the default argument of parameter 'c' of 'callee', used here}}

int direct = __builtin_current_coroutine_context(); // expected-error {{can only be used in the body of a coroutine or in a default argument}}

struct with_member {
  ctx_t c = __builtin_current_coroutine_context(); // expected-error {{can only be used in the body of a coroutine or in a default argument}}
};

task lambda_inside() {
  auto l = [] { return callee(); }; // expected-error {{which is not a coroutine}}
                                    // expected-note@-1 {{must take the context as a parameter}}
                                    // expected-note@-2 {{a lambda with a capture-default ('[=]' or '[&]') takes the context of the enclosing coroutine}}
                                    // expected-note@#callee {{in the default argument of parameter 'c' of 'callee', used here}}
  co_await l();
}

template <typename T> task plain_tmpl(T) {
  return callee(); // expected-error {{used in 'plain_tmpl', which is not a coroutine}}
                   // expected-note@-1 {{must take the context as a parameter}}
                   // expected-note@#callee {{in the default argument of parameter 'c' of 'callee', used here}}
}

// --- lambdas: a lambda with a capture-default that is not a coroutine takes
// the context of the enclosing coroutine, as it would take 'this' ---

namespace lambdas {
template <typename T> task tcallee(T, ctx_t c = __builtin_current_coroutine_context());

task by_copy() {
  auto l = [=] { return callee(); };
  static_assert(sizeof(l) == sizeof(ctx_t)); // captured once
  co_await l();
}
task by_ref() {
  int x = 0;
  auto l = [&] { (void)x; return callee(); }; // the context is still a copy
  co_await l();
}
task direct() {
  auto l = [=] { return __builtin_current_coroutine_context(); };
  static_assert(__is_same(decltype(l()), ctx_t));
  co_return;
}
task several_uses() {
  auto l = [=] { (void)callee(); (void)converting(); return by_ref(); };
  static_assert(sizeof(l) == sizeof(ctx_t));
  co_await l();
}
task nested() {
  auto l = [=] { return [&] { return callee(); }(); };
  co_await l();
}
task not_used() {
  auto l = [=] { return 1; };
  static_assert(sizeof(l) == 1); // nothing captured
  co_return;
}
task own_promise() {
  auto l = [=]() -> task { co_await callee(); }; // a coroutine: its own context
  static_assert(sizeof(l) == 1);
  co_await l();
}
task generic() {
  auto l = [=](auto x) { (void)x; return callee(); };
  co_await l(1);
  auto g = [=](auto x) { return tcallee(x); }; // the call is resolved later
  static_assert(sizeof(g) == sizeof(ctx_t));
  co_await g(1);
  co_await g(2.0);
  auto d = [=](auto) { return __builtin_current_coroutine_context(); };
  static_assert(__is_same(decltype(d(1)), ctx_t));
  auto n = [=](auto x) { return x; }; // no call: nothing captured
  static_assert(sizeof(n) == 1);
}
template <typename T> task in_template(T t) {
  auto l = [=] { return callee(); };
  co_await l();
  auto g = [&](auto x) { return tcallee(x + t); };
  co_await g(1);
}
template task in_template(int);

// The enclosing function is not a coroutine.
task not_coroutine() {
  auto l = [=] { return callee(); }; // expected-error {{used in 'not_coroutine', which is not a coroutine}}
                                     // expected-note@-1 {{must take the context as a parameter}}
  return l();
}
// Its promise has no context().
no_context_task no_context() {
  auto l = [=] { return callee(); }; // expected-error {{requires the promise type}}
  (void)l;
  co_return;
}
// An explicit capture list has no capture-default.
task explicit_list() {
  int x = 0;
  auto l = [x] { (void)x; return callee(); }; // expected-error {{used in 'operator()', which is not a coroutine}}
                                              // expected-note@-1 {{must take the context as a parameter}}
                                              // expected-note@-2 {{a lambda with a capture-default}}
                                              // expected-note@#callee {{in the default argument of parameter 'c' of 'callee', used here}}
  auto ok = [x, ctx = __builtin_current_coroutine_context()] { (void)x; return callee(ctx); };
  co_await ok();
  (void)l;
}
} // namespace lambdas

// --- ill-formed: the promise has no context() ---

no_context_task no_context() {
  co_await callee(); // expected-error-re {{'__builtin_current_coroutine_context()' requires the promise type 'std::coroutine_traits<no_context_task>::promise_type' {{.*}} of the enclosing coroutine to declare the member 'context()'}}
                     // expected-note@#callee {{in the default argument of parameter 'c' of 'callee', used here}}
}

no_context_task no_context_direct() {
  ctx_t c = __builtin_current_coroutine_context(); // expected-error {{requires the promise type}}
  co_return;
}

// --- ill-formed: no conversion to the parameter's type ---

task wrong() {
  co_await wrong_type(); // expected-error {{no viable conversion from 'ctx_t' to 'int'}}
                         // expected-note@#wrong {{in the default argument of parameter 'c' of 'wrong_type', used here}}
}

// The library form, as std::source_location::current() is written: an ordinary
// function whose own default argument is the builtin. The nested default
// argument is evaluated at the outermost call site.
namespace library_form {
inline ctx_t current_coroutine_context(ctx_t c = __builtin_current_coroutine_context()) { return c; } // expected-note 4 {{in the default argument of parameter 'c' of 'current_coroutine_context', used here}}

task callee(ctx_t = current_coroutine_context());

task caller() { co_await callee(); }                                  // ok: caller's context
task in_body() { ctx_t c = current_coroutine_context(); (void)c; co_return; } // ok
task wrapper() { return callee(); }   // expected-error {{'__builtin_current_coroutine_context()' used in 'wrapper', which is not a coroutine}} \
                                      // expected-note {{a function that is not a coroutine must take the context as a parameter and pass it on}}
task lambda_in_coroutine() {
  auto l = [] { return callee(); };   // expected-error {{'__builtin_current_coroutine_context()' used in 'operator()', which is not a coroutine}} \
                                      // expected-note {{a function that is not a coroutine must take the context as a parameter and pass it on}} \
                                      // expected-note {{a lambda with a capture-default}}
  (void)l;
  co_return;
}

// Unevaluated operands evaluate nothing, so they need no enclosing coroutine,
// also through the nested default argument.
using unevaluated_type = decltype(callee());
static_assert(sizeof(callee()) > 0);
static_assert(noexcept(callee()) || true);
static_assert(requires { callee(); });

// A default member initializer is checked where it is used: aggregate
// initialization in a coroutine takes that coroutine's context, a constructor
// is not a coroutine.
struct aggregate {
  ctx_t c = current_coroutine_context();
};
task aggregate_in_coroutine() { aggregate a{}; (void)a; co_return; } // ok
struct with_constructor {
  ctx_t c = current_coroutine_context();
  with_constructor() {} // expected-error {{'__builtin_current_coroutine_context()' used in 'with_constructor', which is not a coroutine}} \
                        // expected-note {{a function that is not a coroutine must take the context as a parameter and pass it on}}
};
struct implicit_constructor { // expected-error {{'__builtin_current_coroutine_context()' used in 'implicit_constructor', which is not a coroutine}} \
                              // expected-note {{a function that is not a coroutine must take the context as a parameter and pass it on}}
  ctx_t c = current_coroutine_context();
};
task implicit_constructor_in_coroutine() { implicit_constructor s; (void)s; co_return; } // expected-note {{in implicit default constructor}}
} // namespace library_form
