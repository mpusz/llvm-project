//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest -Wundefined-inline

// A diagnostic built in a SFINAE context is never shown, so it never
// evaluates an annotation: the evaluation would instantiate templates in a
// program that may be well-formed.

#include <meta>
#include <string>

// expected-no-diagnostics

template <typename T>
consteval std::string widget_name(); // declared only

struct [[= std::meta::display_as{^^widget_name}]] Widget {};

template <typename T>
  requires(sizeof(T) == 0)
struct Never {};

template <typename T>
concept HasNever = requires { typename Never<T>; };

static_assert(!HasNever<Widget>);
