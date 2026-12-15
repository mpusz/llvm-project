//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest

// A std::meta::explain or std::meta::display_as function whose call fails
// makes the program ill-formed, as a call in the program would: the failure
// is reported once, with its cause, after the diagnostic that needed the
// text.  An explain function that fails gives no message, so the trace of
// how the constraints were checked is kept.

#include <meta>
#include <string>

template <typename T>
consteval std::string throws() { throw 1; } // expected-note {{subexpression not valid in a constant expression}}

template <typename T, typename U>
consteval std::string two() { return "two"; } // expected-note {{candidate template ignored: couldn't infer template argument 'U'}}

consteval std::string plain() { return "plain"; }

template <typename T>
consteval int number() { return 42; }

template <typename T>
concept Big [[= std::meta::explain{^^throws}]] = sizeof(T) > 100; // expected-error {{the text in a diagnostic annotation must be produced by a constant expression}} \
  // expected-note {{in call to 'throws<int>()'}} \
  // expected-note {{while evaluating 'throws<int>()' for the 'std::meta::explain' annotation of 'Big'}} \
  // expected-note {{because 'sizeof(int) > 100' (4 > 100) evaluated to false}}

template <typename T>
concept A [[= std::meta::explain{^^two}]] = sizeof(T) > 100; // expected-error {{no matching function for call to 'two'}} \
  // expected-note {{while evaluating 'two<int>()' for the 'std::meta::explain' annotation of 'A'}} \
  // expected-note 2 {{because 'sizeof(int) > 100' (4 > 100) evaluated to false}}

template <typename T>
concept B [[= std::meta::explain{^^plain}]] = sizeof(T) > 100; // expected-error {{the operand of a 'std::meta::explain' annotation is not a function template}} \
  // expected-note {{while evaluating the 'std::meta::explain' annotation of 'B'}} \
  // expected-note {{because 'sizeof(int) > 100' (4 > 100) evaluated to false}}

template <typename T>
struct [[= std::meta::display_as{^^number}]] N {}; // expected-error {{no matching function for call to 'define_static_string'}} \
  // expected-note {{while evaluating 'number<N<int>>()' for the 'std::meta::display_as' annotation of 'N<int>'}} \
  // expected-note 4 {{candidate constructor}}

template <Big T> void f(T) {} // expected-note {{candidate template ignored: constraints not satisfied [with T = int]}} expected-note {{because 'int' does not satisfy 'Big'}}
template <A T> void fa(T) {} // expected-note 2 {{candidate template ignored: constraints not satisfied [with T = int]}} expected-note 2 {{because 'int' does not satisfy 'A'}}
template <B T> void fb(T) {} // expected-note {{candidate template ignored: constraints not satisfied [with T = int]}} expected-note {{because 'int' does not satisfy 'B'}}

// expected-note@meta:* 2 {{candidate function not viable}}

void g() {
  f(1);  // expected-error {{no matching function for call to 'f'}}
  fa(1); // expected-error {{no matching function for call to 'fa'}}
  fa(2); // expected-error {{no matching function for call to 'fa'}}
  fb(1); // expected-error {{no matching function for call to 'fb'}}
  N<int> n = 1; // expected-error {{no viable conversion from 'int' to 'N<int>'}}
  N<int> m = 2; // expected-error {{no viable conversion from 'int' to 'N<int>'}}
}
