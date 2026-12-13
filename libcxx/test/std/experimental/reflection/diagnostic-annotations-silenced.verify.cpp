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
// is reported when the program uses it later, whether it is a function, a
// class or a variable template, and so is the display_as function itself.
// The display_as function runs here only for a warning, so whether the
// program compiles must not depend on the warning.

#include <meta>
#include <string>

template <typename T>
constexpr int fn() {
  static_assert(sizeof(T) == 0);
  return 1;
}

template <typename T>
struct cls {
  static_assert(sizeof(T) == 0);
  static constexpr int v = 1;
};

template <typename T>
constexpr int var = [] {
  static_assert(sizeof(T) == 0);
  return 1;
}();

template <typename T>
consteval std::string show() {
  (void)fn<T>();
  (void)cls<T>::v;
  (void)var<T>;
  return "Pretty";
}

template <typename T>
consteval std::string show_broken() {
  static_assert(sizeof(T) == 0, "boom");
  return "Pretty";
}

struct [[nodiscard]] [[= std::meta::display_as{^^show}]] Widget {
  int x;
};
struct [[nodiscard]] [[= std::meta::display_as{^^show_broken}]] Gadget {
  int x;
};

Widget make_widget() { return {}; }
Gadget make_gadget() { return {}; }

void g() {
  make_widget(); // expected-warning {{ignoring return value of type 'Widget' declared with 'nodiscard' attribute}}
  make_gadget(); // expected-warning {{ignoring return value of type 'Gadget' declared with 'nodiscard' attribute}}
}

int a = fn<Widget>();           // expected-error {{'fn<Widget>' is ill-formed; its errors were not shown}}
cls<Widget> b;                  // expected-error {{'cls<Widget>' is ill-formed; its errors were not shown}}
int c = var<Widget>;            // expected-error {{'var<Widget>' is ill-formed; its errors were not shown}}
constexpr auto n = show_broken<Gadget>().size(); // expected-error {{'show_broken<Gadget>' is ill-formed; its errors were not shown}}
