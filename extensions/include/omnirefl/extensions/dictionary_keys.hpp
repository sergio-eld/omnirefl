#pragma once

/** Static dictionary-key checks; generated metadata is not required. */
#include <omnirefl/extensions/impl/dictionary.hpp>
#include <omnirefl/extensions/traits.hpp>

#include <tuple>

namespace omni {

/** Check uniqueness of a tuple of static strings or keys of pair-like entries.
 * Mapped values are not inspected. */
template <typename Dictionary>
struct unique_keys;

template <typename... Entry>
struct unique_keys<std::tuple<Entry...>> {
  static_assert(compat::conjunction<traits::is_static_string<
    detail::dictionary::key_type<Entry>>...>::value,
    "Dictionary keys must provide constant-evaluable str() text");
  static constexpr bool value = detail::dictionary::unique_keys(
    detail::dictionary::key_names<sizeof...(Entry)>{{
      detail::static_text_view::of<detail::dictionary::key_type<Entry>>()...}});
};

} // namespace omni
