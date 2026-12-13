//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// std::meta::display_as changes diagnostics only: the program sees the
// declared name through std::meta::display_string_of.

#include <meta>
#include <string>
#include <string_view>

template <typename T>
consteval std::string pretty() {
  return "Pretty";
}

struct [[= std::meta::display_as{^^pretty}]] Widget {};

static_assert(std::meta::display_string_of(^^Widget) == std::string_view("Widget"));

void g() {
  Widget w = 1; // expected-error {{no viable conversion from 'int' to 'Pretty'}}
}
