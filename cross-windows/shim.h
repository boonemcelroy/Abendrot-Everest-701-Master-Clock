// Fills gaps in the 2017 C++ library used for this cross build.
#pragma once
#ifdef __cplusplus
#include <cctype>
#include <tuple>
#include <utility>
#include <array>
#include <set>
#include <memory>
#if __cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
#include <optional>
namespace std {
template <class... T> tuple(T...) -> tuple<T...>;
template <class T> optional(T) -> optional<T>;
template <class T, class... U> array(T, U...) -> array<T, 1 + sizeof...(U)>;
template <class T> shared_ptr(weak_ptr<T>) -> shared_ptr<T>;
template <class T, class D> shared_ptr(unique_ptr<T, D>) -> shared_ptr<T>;
template <class A, class B> tuple(pair<A, B>) -> tuple<A, B>;
}
#endif
#endif
