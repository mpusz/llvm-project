; Prototype (variant A, "frame hook"): the switch-ABI frame header has a third
; entry, after resume and destroy, called through a type-erased handle by
; llvm.coro.set.stopped. The frontend names the function for the entry with
; llvm.coro.stopped.entry; CoroSplit stores it at offset 16 and removes the
; intrinsic. The promise follows the three entries.

; RUN: opt < %s -passes=coro-early -S | FileCheck %s --check-prefix=EARLY
; RUN: opt < %s -passes='coro-early,cgscc(coro-split),coro-cleanup' -S | FileCheck %s --check-prefix=SPLIT

define ptr @f() presplitcoroutine {
entry:
  %promise = alloca i64, align 8
  %id = call token @llvm.coro.id(i32 8, ptr %promise, ptr null, ptr null)
  %size = call i32 @llvm.coro.size.i32()
  %alloc = call ptr @malloc(i32 %size)
  %hdl = call ptr @llvm.coro.begin(token %id, ptr %alloc)
  call void @llvm.coro.stopped.entry(ptr @f.stopped)
  call void @print(i32 0)
  %0 = call i8 @llvm.coro.suspend(token none, i1 false)
  switch i8 %0, label %suspend [i8 0, label %resume
                                i8 1, label %cleanup]
resume:
  call void @print(i32 1)
  br label %cleanup

cleanup:
  %mem = call ptr @llvm.coro.free(token %id, ptr %hdl)
  call void @free(ptr %mem)
  br label %suspend
suspend:
  call void @llvm.coro.end(ptr %hdl, i1 0, token none)
  ret ptr %hdl
}

; A coroutine whose frontend gave no entry: null.
define ptr @g() presplitcoroutine {
entry:
  %id = call token @llvm.coro.id(i32 0, ptr null, ptr null, ptr null)
  %size = call i32 @llvm.coro.size.i32()
  %alloc = call ptr @malloc(i32 %size)
  %hdl = call ptr @llvm.coro.begin(token %id, ptr %alloc)
  %0 = call i8 @llvm.coro.suspend(token none, i1 false)
  switch i8 %0, label %suspend [i8 0, label %cleanup
                                i8 1, label %cleanup]
cleanup:
  %mem = call ptr @llvm.coro.free(token %id, ptr %hdl)
  call void @free(ptr %mem)
  br label %suspend
suspend:
  call void @llvm.coro.end(ptr %hdl, i1 0, token none)
  ret ptr %hdl
}

; The entry: reach the promise from the frame.
define ptr @f.stopped(ptr %frame) {
  %p = call ptr @llvm.coro.promise(ptr %frame, i32 8, i1 false)
  ret ptr %p
}

define ptr @promise16(ptr %frame) {
  %p = call ptr @llvm.coro.promise(ptr %frame, i32 16, i1 false)
  ret ptr %p
}

define ptr @from_promise(ptr %promise) {
  %f = call ptr @llvm.coro.promise(ptr %promise, i32 8, i1 true)
  ret ptr %f
}

define ptr @set_stopped(ptr %h) {
  %next = call ptr @llvm.coro.set.stopped(ptr %h)
  ret ptr %next
}

define ptr @noop_set_stopped() {
  %n = call ptr @llvm.coro.noop()
  call void @llvm.coro.resume(ptr %n)
  %next = call ptr @llvm.coro.set.stopped(ptr %n)
  ret ptr %next
}

; EARLY-LABEL: define ptr @f.stopped(
; EARLY:         getelementptr inbounds i8, ptr %frame, i64 24
; EARLY-LABEL: define ptr @promise16(
; EARLY:         getelementptr inbounds i8, ptr %frame, i64 32
; EARLY-LABEL: define ptr @from_promise(
; EARLY:         getelementptr inbounds i8, ptr %promise, i64 -24
; EARLY-LABEL: define ptr @set_stopped(
; EARLY:         %[[FN:.+]] = call ptr @llvm.coro.subfn.addr(ptr %h, i8 3)
; EARLY-NEXT:    %next = call ptr %[[FN]](ptr %h)

; SPLIT: @NoopCoro.Frame.Const = private constant %NoopCoro.Frame { ptr @__NoopCoro_ResumeDestroy, ptr @__NoopCoro_ResumeDestroy, ptr @__NoopCoro_Stopped }
; Header of three pointers, promise (i64) at 24, index at 32: 40 bytes.
; SPLIT-LABEL: define ptr @f()
; SPLIT:         %alloc = call ptr @malloc(i32 40)
; SPLIT-NEXT:    store ptr @f.resume, ptr %alloc
; SPLIT-NEXT:    %destroy.addr = getelementptr inbounds i8, ptr %alloc, i64 8
; SPLIT-NEXT:    store ptr @f.destroy, ptr %destroy.addr
; SPLIT-NEXT:    %stopped.addr = getelementptr inbounds i8, ptr %alloc, i64 16
; SPLIT-NEXT:    store ptr @f.stopped, ptr %stopped.addr
; SPLIT-NOT:     llvm.coro.stopped.entry
; SPLIT:         getelementptr inbounds i8, ptr %alloc, i64 32
; SPLIT-LABEL: define ptr @g()
; SPLIT:         %stopped.addr = getelementptr inbounds i8, ptr %alloc, i64 16
; SPLIT-NEXT:    store ptr null, ptr %stopped.addr
; SPLIT-LABEL: define ptr @set_stopped(
; SPLIT-NEXT:    %[[ADDR:.+]] = getelementptr inbounds i8, ptr %h, i64 16
; SPLIT-NEXT:    %[[FN:.+]] = load ptr, ptr %[[ADDR]]
; SPLIT-NEXT:    %next = call ptr %[[FN]](ptr %h)
; The noop coroutine: resume is elided, the stopped entry is kept.
; SPLIT-LABEL: define ptr @noop_set_stopped(
; SPLIT-NEXT:    %[[FN:.+]] = load ptr, ptr getelementptr inbounds (i8, ptr @NoopCoro.Frame.Const, i64 16)
; SPLIT-NEXT:    %next = call ptr %[[FN]](ptr @NoopCoro.Frame.Const)
; SPLIT-LABEL: define internal ptr @__NoopCoro_Stopped(ptr %0)
; SPLIT-NEXT:  entry:
; SPLIT-NEXT:    ret ptr %0

declare ptr @llvm.coro.free(token, ptr)
declare i32 @llvm.coro.size.i32()
declare i8  @llvm.coro.suspend(token, i1)
declare void @llvm.coro.resume(ptr)
declare ptr @llvm.coro.set.stopped(ptr)
declare void @llvm.coro.stopped.entry(ptr)
declare ptr @llvm.coro.promise(ptr, i32, i1)
declare ptr @llvm.coro.noop()
declare token @llvm.coro.id(i32, ptr, ptr, ptr)
declare ptr @llvm.coro.begin(token, ptr)
declare void @llvm.coro.end(ptr, i1, token)

declare noalias ptr @malloc(i32)
declare void @print(i32)
declare void @free(ptr)
