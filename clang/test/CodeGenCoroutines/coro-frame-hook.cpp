// Prototype (variant A, "frame hook"): every coroutine gives the third entry of
// its frame header to LLVM through llvm.coro.stopped.entry. With
// promise.unhandled_stopped() the entry is a function of the coroutine that
// calls the hook and returns the next frame address; without it, a shared
// function that calls std::terminate(). __builtin_coro_set_stopped() is
// llvm.coro.set.stopped.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm -o - %s \
// RUN:   -fexceptions -fcxx-exceptions -disable-llvm-passes | FileCheck %s

#include "Inputs/coroutine.h"

struct hook_task {
  struct promise_type {
    long long payload; // the promise is not at the start of the frame
    hook_task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
    std::coroutine_handle<> unhandled_stopped() noexcept;
  };
};

struct plain_task {
  struct promise_type {
    plain_task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
  };
};

hook_task with_hook() { co_return; }
plain_task without_hook() { co_return; }
plain_task without_hook_too() { co_return; }

// CHECK-LABEL: define{{.*}} void @_Z9with_hookv(
// CHECK:         %[[BEGIN:.+]] = call ptr @llvm.coro.begin(
// CHECK-NEXT:    call void @llvm.coro.stopped.entry(ptr @_Z9with_hookv.stopped)

// CHECK-LABEL: define internal noundef ptr @_Z9with_hookv.stopped(ptr noundef nonnull %0)
// CHECK:         %[[FRAME:.+]] = load ptr, ptr
// CHECK-NEXT:    %[[PROMISE:.+]] = call ptr @llvm.coro.promise(ptr %[[FRAME]], i32 8, i1 false)
// CHECK:         call ptr @_ZN9hook_task12promise_type17unhandled_stoppedEv(ptr {{.*}}%[[PROMISE]])
// CHECK:         call {{.*}}ptr @_ZNKSt16coroutine_handleIvE7addressEv(
// CHECK:         ret ptr

// CHECK-LABEL: define{{.*}} void @_Z12without_hookv(
// CHECK:         call ptr @llvm.coro.begin(
// CHECK-NEXT:    call void @llvm.coro.stopped.entry(ptr @__clang_coro_stopped_terminate)

// One entry for the module, emitted with the first coroutine that needs it.
// CHECK-LABEL: define linkonce_odr hidden noundef ptr @__clang_coro_stopped_terminate(ptr noundef %0)
// CHECK-SAME:    comdat
// CHECK-NEXT:    call void @_ZSt9terminatev()
// CHECK-NEXT:    unreachable

// CHECK-LABEL: define{{.*}} void @_Z16without_hook_toov(
// CHECK:         call void @llvm.coro.stopped.entry(ptr @__clang_coro_stopped_terminate)

void *next(std::coroutine_handle<> h) {
  // CHECK-LABEL: define{{.*}} ptr @_Z4nextSt16coroutine_handleIvE(
  // CHECK: call ptr @llvm.coro.set.stopped(ptr
  return __builtin_coro_set_stopped(h.address());
}
