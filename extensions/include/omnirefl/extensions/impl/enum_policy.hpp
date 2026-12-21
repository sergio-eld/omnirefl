#pragma once

/** Bind static policy names to reflected enumerators for all backends. */

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/reflected_scope.hpp>

namespace omni {
namespace mapping {
namespace reflected_scope {
namespace detail {

// Bind the returned table as const for C++11 constexpr element access.
template <typename Enum, std::size_t Index>
struct enum_name_source {
  using entries = decltype(omni::meta_for<Enum>::enumerators());

  static constexpr const char *pick(const entries &names) {
    return names[Index].second;
  }

  static constexpr const char *str() {
    return pick(omni::meta_for<Enum>::enumerators());
  }
};

template <typename Enum, std::size_t... Index>
constexpr auto enum_names(compat::index_sequence<Index...>)
  -> omni::detail::dictionary::key_names<sizeof...(Index)> {
  return {
    {omni::detail::static_text_view::of<enum_name_source<Enum, Index>>()...}};
}

template <typename Enum, typename Policy>
struct valid_bound_enum_policy;

// No configured names means there is nothing to validate against metadata.
template <typename Enum>
struct valid_bound_enum_policy<Enum, mapping::enum_policy_t<>>:
    std::true_type {};

template <typename Enum, typename... Pairs, typename Overrides>
struct valid_bound_enum_policy<Enum,
  mapping::enum_policy_t<Overrides, std::tuple<Pairs...>>> {
  using table = mapping::detail::policy_names<std::tuple<Pairs...>, Overrides>;
  static constexpr bool value =
    mapping::detail::all_names_known(
      enum_names<Enum>(compat::make_index_sequence<
        omni::meta_for<Enum>::enumerators().size()>{}),
      table::get())
    && mapping::detail::unoverridden_names_clear(
      enum_names<Enum>(compat::make_index_sequence<
        omni::meta_for<Enum>::enumerators().size()>{}),
      table::override_keys(),
      table::external_names());
};

} // namespace detail
} // namespace reflected_scope
} // namespace mapping
} // namespace omni
