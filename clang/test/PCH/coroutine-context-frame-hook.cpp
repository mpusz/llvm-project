// Round trip of __builtin_current_coroutine_context() (placeholder and use)
// and of the stopped hook of a coroutine body (variant A) through a PCH.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -I %S/../SemaCXX/Inputs -emit-pch -o %t %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -I %S/../SemaCXX/Inputs -include-pch %t -verify -Wno-undefined-inline -emit-llvm -disable-llvm-passes -o - %s | FileCheck %s

#ifndef HEADER
#define HEADER

#include "std-coroutine.h"

struct ctx_t { int id; };

struct task {
  struct promise_type {
    task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
    std::coroutine_handle<> unhandled_stopped() noexcept;
    ctx_t context() const noexcept;
  };
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  void await_resume();
};

task callee(ctx_t c = __builtin_current_coroutine_context());

inline task in_header() {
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
// CHECK:         call void @llvm.coro.stopped.entry(ptr @_Z4userv.stopped)
// CHECK:         call {{.*}}@_ZNK4task12promise_type7contextEv(
// CHECK:         call void @_Z6callee5ctx_t(

void use() { in_header(); }

// CHECK-LABEL: define linkonce_odr void @_Z9in_headerv(
// CHECK:         call void @llvm.coro.stopped.entry(ptr @_Z9in_headerv.stopped)
// CHECK:         call {{.*}}@_ZNK4task12promise_type7contextEv(

// CHECK-LABEL: define internal {{.*}}ptr @_Z9in_headerv.stopped(
// CHECK:         call {{.*}}@_ZN4task12promise_type17unhandled_stoppedEv(

#endif
