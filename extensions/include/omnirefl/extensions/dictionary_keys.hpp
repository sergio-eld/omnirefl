#pragma once

/** Static dictionary-key checks; generated metadata is not required. */
#include <omnirefl/extensions/impl/dictionary.hpp>
#include <omnirefl/functional.hpp>
#include <omnirefl/traits.hpp>

#include <tuple>

namespace omni {

/** Check static-string keys and their uniqueness without inspecting values. */
template <typename... Pairs>
constexpr bool valid_dict_keys(type_t<std::tuple<Pairs...>>) {
  static_assert(compat::conjunction<traits::is_pair_like<Pairs>...>::value,
    "Dictionary entries must be pair-like");
  static_assert(compat::conjunction<detail::dictionary::is_static_string<
    detail::dictionary::key_type<Pairs>>...>::value,
    "Dictionary keys must provide constant-evaluable str() text");
  return detail::dictionary::unique_keys(detail::dictionary::key_names<
    sizeof...(Pairs)>{{
      detail::static_text_view::of<detail::dictionary::key_type<Pairs>>()...}});
}

} // namespace omni
