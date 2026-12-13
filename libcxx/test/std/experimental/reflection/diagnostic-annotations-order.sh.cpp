//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20

// The std::meta::explain message comes first in the notes of a candidate,
// before the trace of how the constraints were checked, whatever its depth.
// The message is not repeated, and the trace is the one without annotations,
// down to the failed atomic constraint.  When explained concepts nest, the
// innermost one explains.

// RUN: not %{cxx} %s %{flags} %{compile_flags} -freflection-latest -fsyntax-only -fno-caret-diagnostics 2> %t.txt
// RUN: grep -A1 "candidate template ignored: constraints not satisfied \[with T = double\]" %t.txt | grep -q "note: 'double' is too big"
// RUN: test $(grep -c "note: 'double' is too big" %t.txt) -eq 1
// RUN: grep -q "because 'sizeof(double) <= 4' (8 <= 4) evaluated to false" %t.txt
// RUN: not grep -q "outer message" %t.txt

#include <meta>
#include <string>

template <typename T>
consteval std::string too_big() {
  return "'" + std::string(std::meta::display_string_of(^^T)) + "' is too big";
}

template <typename T>
consteval std::string outer_message() {
  return "outer message";
}

template <typename T>
concept Small [[= std::meta::explain{^^too_big}]] = sizeof(T) <= 4;

template <typename T>
concept Wrapper = Small<T>;

template <typename T>
concept Outer [[= std::meta::explain{^^outer_message}]] = Wrapper<T>;

template <Outer T>
void f(T) {}

void g() { f(1.0); }
