#pragma once

#include <omnirefl/extensions/dictionary_keys.hpp>
#include <omnirefl/reflected_scope.hpp>
#include <omnirefl/traits.hpp>

#include <tuple>
#include <utility>

namespace omni {

/** Select a tuple's mapped value by field metadata or binding.
 * Missing entries return `fallback`; the tuple and fallback must outlive use
 * of the returned reference. */
OMNI_CONSTRAINED_TEMPLATE((typename Field, typename DefaultValue,
    typename... Pairs),
  (traits::is<data_member_meta_t, Field>()
    || traits::is<data_member_binding_t, Field>()))
constexpr auto lookup_dict(const std::tuple<Pairs...> &entries, Field,
  const DefaultValue &fallback)
  -> typename detail::dictionary::selected_value_for<
    Field, DefaultValue, Pairs...>::type {
  static_assert(unique_keys<std::tuple<Pairs...>>::value,
    "Dictionary keys must be unique");
  return detail::dictionary::selected_value_for<
    Field, DefaultValue, Pairs...>::read(entries, fallback);
}

/** Dictionary keyed by compile-time text; `operator()` accepts field metadata
 * or a binding and returns the mapped value or a shared default if absent.
 * Keys provide constexpr static `str()` text; mapped values may have
 * different types. */
template <typename DefaultValue, typename... Pairs>
struct value_by_meta_string {
  static constexpr DefaultValue _default{};

  static_assert(compat::conjunction<traits::is_pair_like<Pairs>...>::value,
    "Dictionary entries must be pair-like");
  static_assert(unique_keys<std::tuple<Pairs...>>::value,
    "Dictionary keys must be unique constant-evaluable str() text");

  std::tuple<Pairs...> _dict;

  // CTAD cannot infer the fallback type from the entry types.
  constexpr value_by_meta_string(type_t<DefaultValue>, Pairs... pairs)
    : _dict(std::move(pairs)...) {}

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (traits::is<data_member_meta_t, Field>()
      || traits::is<data_member_binding_t, Field>()))
  constexpr auto operator()(Field field) const
    -> decltype(lookup_dict(_dict, field, _default)) {
    return lookup_dict(_dict, field, _default);
  }

  // TODO: Consider overriding existing entries and adding names.
};

#if !defined(__cpp_inline_variables) || 201606L > __cpp_inline_variables
template <typename DefaultValue, typename... Pairs>
constexpr DefaultValue value_by_meta_string<DefaultValue, Pairs...>::_default;
#endif

/** Construct a dictionary with `DefaultValue{}` for missing keys.
 * Entries are pairs of static-string tokens and arbitrary mapped values. */
template <typename DefaultValue, typename... Pairs>
constexpr auto make_dict(Pairs... pairs)
  -> value_by_meta_string<DefaultValue, Pairs...> {
  return {type_t<DefaultValue>{}, std::move(pairs)...};
}

} // namespace omni
