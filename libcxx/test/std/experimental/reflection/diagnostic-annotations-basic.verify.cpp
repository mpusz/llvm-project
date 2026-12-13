//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// Experimental std::meta::explain and std::meta::display_as annotations.

#include <meta>
#include <string>

#if __cpp_diagnostic_annotations != 202612L
#  error "__cpp_diagnostic_annotations"
#endif

template <typename T>
consteval std::string small_message() {
  // std::to_string is not constexpr.
  return "'" + std::string(std::meta::display_string_of(^^T)) + "' takes " + char('0' + sizeof(T)) + " bytes";
}

template <typename T>
concept Small [[= std::meta::explain{^^small_message}]] = sizeof(T) <= 4;

template <Small T>
void f(T) {}

template <typename T>
consteval std::string box_name() {
  return "box of " + std::string(std::meta::display_string_of(dealias(^^typename T::value_type)));
}

template <typename V>
struct [[= std::meta::display_as{^^box_name}]] Box {
  using value_type = V;
};

void g() {
  f(1.0);          // expected-error {{no matching function for call to 'f'}}
                   // expected-note@*:* {{'double' takes 8 bytes}}
  Box<int> b = 42; // expected-error {{no viable conversion from 'int' to 'box of int'}}
}

// A value of such a class, as a template argument, is spelled the same way,
// and the class is printed whole rather than diffed against another
// specialization.
template <Box<int> B>
struct Holder {};

void h() {
  Holder<Box<int>{}> x = 1; // expected-error {{no viable conversion from 'int' to 'Holder<box of int>'}}
  Box<long> y = Box<int>{}; // expected-error {{no viable conversion from 'box of int' to 'box of long'}}
}

// So is a value written as `T{}`, also of a class with bases.
struct Empty {};
template <typename V>
struct [[= std::meta::display_as{^^box_name}]] BoxWithBase : Empty {
  using value_type = V;
};

template <auto A, auto B>
concept Never = false;

template <typename T>
  requires Never<T{}, 1>
void k(T) {}

void m() {
  k(BoxWithBase<int>{}); // expected-error {{no matching function for call to 'k'}}
                         // expected-note@*:* {{because 'Never<box of int, 1>' evaluated to false}}
}

// And once, where the diagnostic binds the template parameter to it.
template <Box<int> B, typename T>
  requires Never<B, 1>
void n(T) {}

void o() {
  n<Box<int>{}>(1); // expected-error {{no matching function for call to 'n'}}
                    // expected-note@*:* {{candidate template ignored: constraints not satisfied [with B = box of int, T = int]}}
}
