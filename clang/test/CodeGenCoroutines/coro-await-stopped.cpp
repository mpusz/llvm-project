// Prototype: a stop reported by 'await_stopped()' calls promise.return_stopped()
// at the suspend point, as 'co_return;' calls return_void(), then branches
// through the cleanups of every enclosing scope (no landing pad, no handler) to
// the final suspend point. An awaiter that cannot stop emits no check.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm -o - %s \
// RUN:   -fexceptions -fcxx-exceptions -disable-llvm-passes | FileCheck %s

#include "Inputs/coroutine.h"

struct may_stop {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  bool await_stopped() noexcept;
  void await_resume() noexcept;
};

struct never_stops {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  static constexpr bool await_stopped() noexcept { return false; }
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
  };
};

struct guard {
  ~guard();
};
void work();

task stoppable() {
  guard g;
  try {
    co_await may_stop{};
    work();
  } catch (...) {
  }
}

task never() {
  co_await never_stops{};
}

// CHECK-LABEL: define{{.*}} void @_Z9stoppablev(
// CHECK:       [[READY:await[0-9]*\.ready]]:
// CHECK-NEXT:    %[[S:.+]] = call noundef zeroext i1 @_ZN8may_stop13await_stoppedEv(
// CHECK-NEXT:    br i1 %[[S]], label %[[STOPPED:await[0-9]*\.stopped]], label %[[RESUME:await[0-9]*\.resume]]
// return_stopped() runs first, before any destructor, and cannot throw: a call,
// not an invoke.
// CHECK:       [[STOPPED]]:
// CHECK-NEXT:    call void @_ZN4task12promise_type14return_stoppedEv(ptr {{.*}}%__promise)
// CHECK-NEXT:    br label %[[INNER:cleanup[0-9]*]]
// CHECK:       [[RESUME]]:
// CHECK-NEXT:    call void @_ZN8may_stop12await_resumeEv(
// The stop leaves the try block through its cleanups, not through the handler,
// then runs the destructor of 'g' on its way to the final suspend point.
// CHECK:       [[INNER]]:
// CHECK-NEXT:    %[[DEST:.+]] = phi i32 [ [[STOPDEST:[0-9]+]], %[[STOPPED]] ]
// CHECK:       call void @_ZN5guardD1Ev(
// CHECK:       switch i32 %{{.+}}, label %unreachable [
// CHECK:         i32 [[STOPDEST]], label %coro.final
// CHECK:       coro.final:
// CHECK:         call void @_ZN4task12promise_type13final_suspendEv(

// An awaiter that statically never stops: no check, no return_stopped().
// CHECK-LABEL: define{{.*}} void @_Z5neverv(
// CHECK-NOT:     await_stopped
// CHECK-NOT:     return_stopped
// CHECK-NOT:     .stopped
// CHECK:       {{^}}}
