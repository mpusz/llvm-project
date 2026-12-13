//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// A display_as function that is ill-formed for the class leaves the class
// spelled as declared, and its errors are not reported.

#include <meta>
#include <string>

template <typename T>
consteval std::string box_name() {
  return std::string(T::no_such_member);
}

template <typename V>
struct [[= std::meta::display_as{^^box_name}]] Box {};

void g() {
  Box<int> b = 42; // expected-error {{no viable conversion from 'int' to 'Box<int>'}}
}
