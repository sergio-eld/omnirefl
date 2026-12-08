#pragma once

#include <omnirefl/extensions/static_string.hpp>

#include <cstddef>

namespace omni {
namespace traits {

namespace detail {

// A constexpr view may still point into mutable storage. Each character must
// itself be a constant expression, rather than only the view's pointer/size.
template <char...>
struct static_string_value {};

template <typename T, std::size_t... Index>
auto static_string_characters(compat::index_sequence<Index...>)
  -> static_string_value<omni::detail::static_text_view::of<T>()[Index]...>;

} // namespace detail

} // namespace traits
} // namespace omni
