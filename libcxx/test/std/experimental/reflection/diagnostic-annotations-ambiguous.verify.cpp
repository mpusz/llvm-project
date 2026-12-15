//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Xclang -verify-ignore-unexpected=note

// The nearest public bases with an inherited std::meta::display_as give the
// text; if they give different texts, the class is spelled as declared.

#include <meta>
#include <string>

template <typename T>
consteval std::string left_name() { return "left text"; }
template <typename T>
consteval std::string right_name() { return "right text"; }
template <typename T>
consteval std::string same_name() { return "same text"; }

struct [[= std::meta::display_as{^^left_name, true}]] left {};
struct [[= std::meta::display_as{^^right_name, true}]] right {};
struct [[= std::meta::display_as{^^same_name, true}]] same1 {};
struct [[= std::meta::display_as{^^same_name, true}]] same2 {};

struct both : left, right {};
struct agreed : same1, same2 {};
struct mid : right {};
struct nearer : mid, left {};
struct only_public : private left, right {};
struct v1 : virtual left {};
struct v2 : virtual left {};
struct diamond : v1, v2 {};

void g() {
  both a        = 1; // expected-error {{no viable conversion from 'int' to 'both'}}
  agreed b      = 1; // expected-error {{no viable conversion from 'int' to 'same text'}}
  nearer c      = 1; // expected-error {{no viable conversion from 'int' to 'left text'}}
  only_public d = 1; // expected-error {{no viable conversion from 'int' to 'right text'}}
  diamond e     = 1; // expected-error {{no viable conversion from 'int' to 'left text'}}
}
