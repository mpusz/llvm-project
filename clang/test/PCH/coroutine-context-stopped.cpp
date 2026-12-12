// Round trip of __builtin_current_coroutine_context() (placeholder and use)
// and of the stopped check of a suspend expression through a PCH.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -I %S/../SemaCXX/Inputs -emit-pch -o %t %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -I %S/../SemaCXX/Inputs -include-pch %t -verify -emit-llvm -o - %s | FileCheck %s

#ifndef HEADER
#define HEADER

#include "std-coroutine.h"

struct ctx_t { int id; };

struct may_stop {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  bool await_stopped() noexcept;
  void await_resume() noexcept;
};

struct task {
  struct promise_type {
    task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
    void return_stopped() noexcept;
    ctx_t context() const noexcept;
  };
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  void await_resume();
};

task callee(ctx_t c = __builtin_current_coroutine_context());

inline task in_header() {
  co_await may_stop{};
  ctx_t c = __builtin_current_coroutine_context();
  co_await callee(c);
}

#else

// expected-no-diagnostics

task user() {
  co_await callee();
  co_await in_header();
}

// CHECK-LABEL: define{{.*}} void @_Z4userv(
// CHECK:         call {{.*}}@_ZNK4task12promise_type7contextEv(
// CHECK:         call void @_Z6callee5ctx_t(

void use() { in_header(); }

// CHECK-LABEL: define linkonce_odr void @_Z9in_headerv(
// CHECK:         call {{.*}} i1 @_ZN8may_stop13await_stoppedEv(
// CHECK:       {{await[0-9]*}}.stopped:
// CHECK-NEXT:    call void @_ZN4task12promise_type14return_stoppedEv(
// CHECK:         call {{.*}}@_ZNK4task12promise_type7contextEv(

#endif
