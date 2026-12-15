# Prototype: caller context and "stopped" for coroutines

This branch prototypes two coroutine extensions for a future WG21 paper. It is
an experiment, not a proposal for upstream Clang. The tests are
`clang/test/SemaCXX/coroutine-context.cpp`,
`clang/test/SemaCXX/coroutine-await-stopped.cpp` and
`clang/test/CodeGenCoroutines/coro-await-stopped.cpp`. The library side, with
the examples and benchmarks that use it, is `mp_coro::task` in mp-coro, branch
`feature/coroutine-context` (`mp-coro/task.h`, `mp-coro/stop.h`,
`mp-coro/frame_context.h`).

## 1. `__builtin_current_coroutine_context()`

This is the prototype spelling of the proposed `std::current_coroutine_context()`.

```cpp
task<int> leaf(int x, frame_context ctx = __builtin_current_coroutine_context());

task<int> caller() { co_return co_await leaf(1); }  // ctx is caller's promise.context()
```

- **In a default argument:** the expression is a placeholder of the parameter's
  type. It is rebuilt at every call site, with the same machinery as
  `__builtin_source_location()` (CWG2631). At the call site it becomes
  `promise.context()` of the coroutine that encloses the call, copy-initialized
  to the parameter's type.
- **Written directly in a coroutine body:** it is `promise.context()` of that
  coroutine. Its type is the type of that call, without reference and
  cv-qualifiers.
- **When it is checked:** whether the enclosing function is a coroutine is known
  only at the end of its body, so uses are recorded and resolved in
  `ActOnFinishFunctionBody`.
- **It is ill-formed:**
  - outside any function (a namespace-scope initializer or a default member
    initializer);
  - in a function that is not a coroutine, a lambda without a capture-default
    (`[]`, `[x]`) inside a coroutine included. Diagnostic: "must take the
    context as a parameter and pass it on";
  - where the promise has no member `context()`;
  - where `context()` does not convert to the parameter's type.
- **The library form.** Users are not meant to write the builtin. As with
  `std::source_location::current()`, the library provides an ordinary function
  whose own default argument is the builtin:

  ```cpp
  inline frame_context current_coroutine_context(
      frame_context c = __builtin_current_coroutine_context()) { return c; }

  task<int> leaf(int x, frame_context ctx = current_coroutine_context());
  ```

  The nested default argument is evaluated at the outermost call site
  (CWG2631), and a misuse is diagnosed there, at the call the user wrote.
- **Lambdas with a capture-default.** A lambda with `[=]` or `[&]` that is not
  itself a coroutine takes the context of the enclosing coroutine, as it would
  take `this`:

  ```cpp
  task<int> total(std::span<const int> ids, frame_context = current_coroutine_context()) {
    auto prices = co_await when_all(ids | std::views::transform([=](int id) { return price(id); })
                                        | std::ranges::to<std::vector>());
    // ...
  }
  ```

  The context is captured by copy, also with `[&]`, in an implicit
  init-capture, as if the lambda had
  `[=, __coroutine_context = __builtin_current_coroutine_context()]`. The
  initializer is evaluated where the lambda is defined, so it is a use in the
  enclosing function: in an enclosing coroutine it is that coroutine's
  `promise.context()`; in an enclosing lambda with a capture-default it is
  that lambda's capture; anywhere else it is diagnosed as above. The capture is
  made only if the body uses the context, so a lambda that does not use it does
  not grow. A lambda that is itself a coroutine uses its own promise. The
  decision is made at the end of the lambda's body, where it is known whether
  the lambda is a coroutine.

  A generic lambda's captures are fixed where it is defined, but a call such as
  `price(x)` with a dependent argument is resolved only in an instantiation.
  The prototype therefore captures the context in a generic lambda whose body
  has a use, a call that is not resolved yet, or a default argument that is a
  use. An instantiation that needs the context when none was captured is
  diagnosed.
- **Templates:** checked in each instantiation.
- **Unevaluated operands** (`decltype`, `sizeof`, `noexcept`, `requires`):
  nothing is evaluated, and no coroutine is needed, also through the nested
  default argument of the library form.
- **Default member initializers:** the builtin written there directly is
  ill-formed. The library form used there is checked where the initializer is
  used, as `std::source_location::current()` reports that place: aggregate
  initialization in a coroutine takes that coroutine's context, and a
  constructor, which is not a coroutine, is ill-formed: a user-provided one,
  and an implicit or defaulted one (`S s;`, `std::make_unique<S>()`) too.

## 2. "Stopped" reported by the awaiter (variant B)

```cpp
struct awaiter {
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  bool await_stopped();   // new, optional
  T await_resume();
};
```

- **When it is asked:** on every path that would call `await_resume()`, after
  `await_ready()` returns true or after the coroutine is resumed, at every
  `co_await` and `co_yield` written in the body.
- **On true:** `promise.return_stopped()` runs instead of `return_value()` or
  `return_void()`, and at the same moment: before any scope is left, as
  `co_return;` calls `return_void()`. Then the coroutine leaves every scope:
  - destructors run;
  - no `catch` sees it, `catch (...)` included;
  - `unhandled_exception()` is not called.

  Then the final suspend point. Codegen is the call at the suspend point and a
  branch through cleanups to `coro.final`, as for `co_return`. There is no ABI
  change: no frame field and no new `coroutine_handle` member.
- **An awaiter that cannot stop:** it either has no `await_stopped`, or has a
  `static constexpr` `await_stopped()` that evaluates to `false`. Then the check
  is not emitted, and the promise needs no `return_stopped()`.
- **Ill-formed:**
  - an awaiter that may stop, in a coroutine whose promise does not declare
    `return_stopped()`. This was decided: such a coroutine awaits through a
    library adaptor that handles the stop, such as `stopped_as_optional`, whose
    awaiter does not declare `await_stopped()`;
  - an awaiter of `initial_suspend()` or `final_suspend()` that may stop. At
    the final suspend point the coroutine is already complete. At the initial
    one a stop would skip the body: a cancellation point that the author of the
    coroutine did not write, added to every coroutine of the task type;
  - an `await_stopped()` result that is not contextually convertible to `bool`;
  - a `promise.return_stopped()` that is potentially throwing. It runs outside
    every handler of the body, just like `final_suspend()`.
- **Not done yet:** handler blocks (`stopped { }`). The library adaptor
  `stopped_as_optional` covers that need for one await at a time.

## 3. Wording questions this prototype raised

1. **Type of the placeholder.** In a default argument the expression has the
   parameter's type with reference and cv-qualifiers removed, since the
   coroutine (and so `promise.context()`) is not yet known. Should the wording
   say that the default argument is an initializer that is "replaced at the
   call site by `promise.context()`"? Or should the expression have a type of
   its own, for example a deduced type?
2. **Which coroutine is "enclosing".** The prototype takes the innermost
   function. A lambda that is itself a coroutine uses its own promise. A lambda
   with a capture-default that is not a coroutine captures the context of the
   enclosing coroutine (see above); one without a capture-default is
   ill-formed. The builtin written in a default member initializer or a
   namespace-scope initializer is ill-formed. The library form in a default
   member initializer is checked where it is used (see above). Is that the
   intended rule? The capture is a new kind of implicit capture: the wording
   would have to add it next to `this` in [expr.prim.lambda.capture], and to
   say when a generic lambda captures it.
3. **Nested default arguments.** The library form above (a function whose own
   default argument is the builtin, used as a default argument) works and is
   tested: the builtin is resolved, and diagnosed, at the outermost call. The
   wording has to say so, as [support.srcloc.cons] does for
   `source_location::current()`. Deeper nesting written by users (a default
   argument whose expression calls a user function whose default argument
   calls the library function) is not tested.
4. **Unevaluated operands.** `decltype(f())` outside a coroutine is
   well-formed in the prototype. The wording should say that the
   "only in a coroutine" requirement applies only where the expression is
   potentially evaluated. This also holds for the library form, whose
   default argument is rebuilt in an evaluation context of its own: the
   prototype asks the context of the outermost call.
5. **When the check happens.** "Is a coroutine" is a property of the whole
   body, so a use before the first `co_await` is only diagnosed at the end of
   the body. A direct use in a body gets its type from the promise found
   through `coroutine_traits` on the signature, before the function is known to
   be a coroutine. That needs words.
6. **`std::` spelling.** `std::current_coroutine_context()` cannot be an
   ordinary library function, because its value depends on the call site of
   the function whose default argument it is. It needs compiler support, like
   `std::source_location::current()`. Should it be a keyword-like expression,
   or a library function with "magic" semantics like `source_location`?
7. **"May stop", statically.** The prototype says an awaiter cannot stop when
   it has no member named `await_stopped`, or when that member is a `static
   constexpr` function whose call is a constant expression equal to `false`. A
   non-static `constexpr` member is not treated as "cannot stop", because
   evaluating it would need an object. Is that rule acceptable, or should
   there be a trait or a type (`std::false_type await_stopped()`)?
8. **"Declares the member" `return_stopped`.** The prototype uses name lookup,
   as for `return_void`. A constrained `return_stopped()` whose constraint is
   not satisfied still counts as declared, and the call then fails. Keep
   lookup, or use "the call is well-formed"?
9. **`initial_suspend` and `final_suspend`.** Decided: an awaiter of either
   that may stop makes the coroutine ill-formed. The prototype recognizes them
   by the callee name of the implicit `co_await`. The wording can attach the
   rule to the two implicit `co_await` expressions in [dcl.fct.def.coroutine].
10. **When `return_stopped()` runs.** Decided: where the awaiter stopped,
    before any scope is left, as `co_return;` runs `return_void()`. Can the
    wording then say that a stop behaves as `{ p.return_stopped(); goto
    final-suspend; }` at the suspend point, reusing [stmt.return.coroutine],
    with the difference that no handler of the body is entered?
11. **`co_yield`.** It is asked like `co_await`: a generator whose consumer
    stops can end with `return_stopped()`. Is that intended?
12. **A destructor that throws on the stop path.** The stop is a jump through
    the cleanups, so no handler and no `unhandled_exception()` sees the stop
    itself. But in the prototype a destructor that throws on that path behaves
    as one that throws during a `break`: a `catch` that encloses the destroyed
    object catches it, the coroutine goes on from that handler, and the stop is
    lost: the coroutine may later call `return_void()` or `return_value()` after
    `return_stopped()`, as after a `co_return` whose destructor throws. This is
    a hole in the prototype, not a design choice. Should the wording say this,
    or say that the exception calls `std::terminate`, as an exception from a
    destructor during the destruction of a suspended coroutine does?
13. **`return_stopped()` must be non-throwing.** This mirrors
    [dcl.fct.def.coroutine]/15 for `final_suspend`. Should it be stated in the
    same paragraph?
