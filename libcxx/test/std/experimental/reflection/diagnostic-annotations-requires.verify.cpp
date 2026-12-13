//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// std::meta::explain also explains a concept whose requires-expression or
// substitution fails.

#include <meta>
#include <string>

template <typename T>
consteval std::string no_foo() {
  return "no foo() in " + std::string(std::meta::display_string_of(^^T));
}

template <typename T>
concept HasFoo [[= std::meta::explain{^^no_foo}]] = requires(T t) { t.foo(); };

template <typename T>
concept HasBar [[= std::meta::explain{^^no_foo}]] = sizeof(typename T::bar) > 0;

template <HasFoo T>
void f(T) {}
template <HasBar T>
void h(T) {}

void g() {
  f(1); // expected-error {{no matching function for call to 'f'}}
        // expected-note@*:* {{no foo() in int}}
  h(1); // expected-error {{no matching function for call to 'h'}}
        // expected-note@*:* {{no foo() in int}}
}
