//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// A template that a std::meta::display_as function instantiates with errors
// makes the program ill-formed even when the function runs only for a
// warning: the first error the evaluation gives is reported, with its notes.

#include <meta>
#include <string>

template <typename T>
struct cls {
  static_assert(sizeof(T) == 0, "boom"); // expected-error {{static assertion failed due to requirement 'sizeof(Widget) == 0': boom}}
  static constexpr int v = 1;
};

template <typename T>
consteval std::string show() {
  (void)cls<T>::v;
  return "Pretty";
}

struct [[nodiscard]] [[= std::meta::display_as{^^show}]] Widget {
  int x;
};

Widget make_widget() { return {}; }

void g() {
  make_widget(); // expected-warning {{ignoring return value of type 'Widget' declared with 'nodiscard' attribute}}
}
