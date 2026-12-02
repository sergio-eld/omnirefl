#pragma once

/** @file MPark.Variant dependency discovery compatibility. */

#include <omnirefl/traits.hpp>
#include <mpark/variant.hpp>

namespace omni {

// Read the public alternative pack without instantiating variant storage,
// including when an alternative is incomplete.
template <typename... Alternative>
struct variant_size<mpark::variant<Alternative...>>:
    std::integral_constant<std::size_t, sizeof...(Alternative)> {};

template <std::size_t Index, typename... Alternative>
struct variant_alternative<Index, mpark::variant<Alternative...>>:
    tuple_element<Index, std::tuple<Alternative...>> {};

} // namespace omni
