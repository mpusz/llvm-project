//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// An inherited std::meta::display_as spells the classes derived from the
// annotated one, through public bases only; an empty text keeps the class
// spelled as declared.

#include <meta>
#include <string>

template <typename T>
consteval std::string unit_name() {
  if constexpr (requires { T::symbol; })
    return std::string("unit ") + T::symbol;
  else
    return "";
}

struct [[= std::meta::display_as{^^unit_name, true}]] unit_base {};
struct [[= std::meta::display_as{^^unit_name}]] not_inherited {};

template <const char* S>
struct named : unit_base {
  static constexpr const char* symbol = S;
};

constexpr char m_sym[] = "m";
struct metre final : named<m_sym> {};
struct hidden : private named<m_sym> {};
struct nameless : unit_base {};
struct other : not_inherited {
  static constexpr const char* symbol = "x";
};

void g() {
  metre a    = 1; // expected-error {{no viable conversion from 'int' to 'unit m'}}
  hidden b   = 1; // expected-error {{no viable conversion from 'int' to 'hidden'}}
  nameless c = 1; // expected-error {{no viable conversion from 'int' to 'nameless'}}
  other d    = 1; // expected-error {{no viable conversion from 'int' to 'other'}}
}
