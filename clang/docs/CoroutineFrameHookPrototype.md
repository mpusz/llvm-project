# Prototype: "stopped" through the coroutine frame (variant A)

This branch prototypes the variant of the "stopped" completion that the paper
sets aside (variant A, the "frame hook"), so that its cost in the compiler can
be measured against the recommended variant B (`await_stopped()` on the
awaiter, branch `feature/coroutine-context`). It is an experiment, not a
proposal for upstream Clang. Both branches start from the same LLVM commit and share the
caller context (section 1), so they differ only in how a stop travels.

The tests are `clang/test/SemaCXX/coroutine-frame-hook.cpp`,
`clang/test/CodeGenCoroutines/coro-frame-hook.cpp`,
`clang/test/PCH/coroutine-context-frame-hook.cpp`,
`clang/test/SemaCXX/coroutine-context.cpp` and
`llvm/test/Transforms/Coroutines/coro-frame-hook.ll`. The library side is
`bench/rejected_variant_a/` in mp-coro, branch
`feature/coroutine-context-frame-hook`.

## 1. `__builtin_current_coroutine_context()`

Unchanged from the `feature/coroutine-context` branch: in a default argument
it is the calling coroutine's `promise.context()`; see `CoroutineContextPrototype.md`
there for the rules and the wording questions.

## 2. "Stopped" through the frame (variant A)

```cpp
struct promise_type {
  // ...
  std::coroutine_handle<> unhandled_stopped() noexcept;   // a hook the language knows
};

void* next = __builtin_coro_set_stopped(h.address());    // std::coroutine_handle<>::set_stopped()
```

- **The operation.** `__builtin_coro_set_stopped(addr)` is the prototype of a
  proposed `std::coroutine_handle<>::set_stopped()`, the `set_done()` of
  P1662R0. Called on a suspended coroutine, it calls that coroutine's
  `promise.unhandled_stopped()` and returns the address of the coroutine to
  run next (usually the awaiting coroutine, which then stops too). The stopped
  coroutine is not resumed; its owner destroys the frame later with
  `destroy()`, which runs the destructors of the locals that are alive at the
  suspend point.
- **Why the frame changes.** The handle has no type, so the hook must be
  reachable from the frame, as `resume` and `destroy` are. The frame header
  of the switch-resume lowering becomes three function pointers:

  | offset | before            | variant A         |
  |-------:|-------------------|-------------------|
  | 0      | resume            | resume            |
  | 8      | destroy           | destroy           |
  | 16     | promise (align 8) | stopped           |
  | 24     | ...               | promise (align 8) |

  The promise moves by one pointer, so `llvm.coro.promise` (behind
  `coroutine_handle<P>::promise()` and `from_promise()`) adds 24 instead of 16
  for a promise aligned to 8 or less, and 32 instead of 16 for one aligned to
  16. This is an ABI change: code compiled before and after it cannot share
  coroutine handles.
- **The entry.** For a promise that declares `unhandled_stopped()`, Clang emits
  a function `<coroutine>.stopped(void *frame)`: it finds the promise at its
  fixed offset, calls `unhandled_stopped()`, converts the result to
  `std::coroutine_handle<>` and returns its `address()`. For any other promise
  the entry is one function per module, `__clang_coro_stopped_terminate`, that
  calls `std::terminate()`, which is what `std::execution` does today. The
  noop coroutine's entry returns the noop coroutine itself: stopping it runs
  nothing.
- **Only for promises with the hook?** Not with this layout. The promise
  offset is computed from the promise's alignment alone
  (`__builtin_coro_promise(p, alignof(P), from)` in the standard library), so
  it cannot depend on whether `P` has the hook; and an untyped
  `set_stopped()` cannot know whether the slot exists. So every switch-ABI
  frame grows by one pointer, and every coroutine stores one more pointer when
  it is created. An alternative that keeps the frame (not prototyped): put the
  entry before the resume function's code as prefix data, so that
  `set_stopped()` reads `((void**)frame[0])[-1]`. That costs 8 bytes of code
  per resume function instead of 8 bytes per live frame, but does not work at
  the final suspend point, where `frame[0]` is null (calling `set_stopped()`
  there is a precondition violation anyway), and it needs executable memory
  that can be read.
- **LLVM.** Two intrinsics: `llvm.coro.stopped.entry(ptr fn)`, emitted by Clang
  after `llvm.coro.begin` and consumed by CoroSplit, which stores `fn` at
  offset 16 next to the resume and destroy pointers; and
  `ptr llvm.coro.set.stopped(ptr frame)`, lowered by CoroEarly to an indirect
  call through `llvm.coro.subfn.addr(frame, 3)` (a new index; CoroElide does
  not devirtualize it), and by CoroCleanup to a load of the third header field.
- **Ill-formed:** an `unhandled_stopped()` that is potentially throwing (it
  runs outside every handler of the body, like `final_suspend()`), and one
  whose result does not convert to `std::coroutine_handle<>`. Templates are
  checked in each instantiation.
- **What a coroutine cannot do.** This is why variant A was set aside: the
  stopped coroutine never runs again, so its body cannot react to the stop
  (no `stopped { }` handler, no `co_return` after cleanup). The library emulates
  the handler with an adaptor (`stopped_as_optional`) that the awaiting
  coroutine must name at each await.

## 3. Wording questions this prototype raised

1. **ABI.** The paper has to say that the frame of every coroutine reserves
   room for the hook, or say nothing and leave the layout to implementations.
   Implementations that share a frame layout (Clang and GCC on Itanium) would
   have to agree on the offset of the new entry and of the promise.
2. **`set_stopped()` on a coroutine without the hook.** The prototype calls
   `std::terminate()`. Should it be a precondition (undefined behavior) instead,
   which would allow the entry to be omitted for such promises only if the
   promise offset were also made independent of it?
3. **At which suspend points.** The prototype does not check: calling
   `set_stopped()` on a coroutine suspended at its final suspend point, or on
   a running one, calls the hook anyway. The wording would make both a
   precondition violation, as for `resume()`.
4. **Result type.** The prototype accepts any type convertible to
   `std::coroutine_handle<>`, like the result of `await_suspend`. Is that
   intended, or must the type be exactly `std::coroutine_handle<>`?
5. **`noexcept`.** The prototype requires `unhandled_stopped()` to be
   non-throwing, as [dcl.fct.def.coroutine] does for `final_suspend()`.
6. **Is the coroutine done?** After `set_stopped()` the frame is not at the final
   suspend point: `done()` is false and `resume()` is still possible. Should
   `set_stopped()` make `done()` true (the frame cannot be resumed), and what
   does `destroy()` then run?
