//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20

// The std::meta::explain message comes first in the notes of a candidate,
// whatever its depth, and is not repeated.  When explained concepts nest, the
// innermost one explains.  When the messages cover every failure, they replace
// the trace of how the constraints were checked; -fdiagnostic-explain-trace
// prints the trace too, the one without annotations, down to the failed atomic
// constraint.  A failure that no message covers keeps the trace.

// RUN: not %{cxx} %s %{flags} %{compile_flags} -freflection-latest -fsyntax-only -fno-caret-diagnostics 2> %t.txt
// RUN: grep -A1 "candidate template ignored: constraints not satisfied \[with T = double\]" %t.txt | grep -q "note: because 'double' is too big"
// RUN: test $(grep -c "note: because 'double' is too big" %t.txt) -eq 2
// RUN: not grep -q "because 'double' does not satisfy 'Outer'" %t.txt
// RUN: test $(grep -c "because 'sizeof(double) <= 4' (8 <= 4) evaluated to false" %t.txt) -eq 1
// RUN: grep -q "and 'double' does not satisfy 'Huge'" %t.txt
// RUN: grep -q "because 'sizeof(double) > 16' (8 > 16) evaluated to false" %t.txt
// RUN: not grep -q "outer message" %t.txt

// RUN: not %{cxx} %s %{flags} %{compile_flags} -freflection-latest -fdiagnostic-explain-trace -fsyntax-only -fno-caret-diagnostics 2> %t.trace.txt
// RUN: grep -A1 "candidate template ignored: constraints not satisfied \[with T = double\]" %t.trace.txt | grep -q "note: because 'double' is too big"
// RUN: grep -q "because 'double' does not satisfy 'Outer'" %t.trace.txt
// RUN: test $(grep -c "because 'sizeof(double) <= 4' (8 <= 4) evaluated to false" %t.trace.txt) -eq 2
// RUN: not grep -q "outer message" %t.trace.txt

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

// Huge is not explained, so the trace stays.
template <typename T>
concept Huge = sizeof(T) > 16;

template <typename T>
  requires Small<T> || Huge<T>
void h(T) {}

void g() {
  f(1.0);
  h(1.0);
}
