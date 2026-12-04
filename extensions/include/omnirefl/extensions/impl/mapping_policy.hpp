#pragma once

/** Policy alias resolution and table checks. */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/traits.hpp>

#include <array>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace mapping {
namespace detail {

template <typename T>
using borrowed_policy_name = compat::bool_constant<
  std::is_convertible<const T &, const char *>::value
    || traits::is_specialization_of<compat::basic_string_view, T>()>;

template <typename Pair>
constexpr auto name_pair(const Pair &pair)
  -> std::pair<compat::string_view, compat::string_view> {
  static_assert(borrowed_policy_name<decltype(std::get<0>(pair))>::value
      && borrowed_policy_name<decltype(std::get<1>(pair))>::value,
    "names_dict borrows text: use literals or explicit string views, "
    "not owning string values");
  return {compat::string_view{std::get<0>(pair)},
    compat::string_view{std::get<1>(pair)}};
}

template <typename Pair, typename = void>
struct valid_name_pair: std::false_type {};

template <typename Pair>
struct valid_name_pair<Pair,
  compat::enable_if_t<std::tuple_size<Pair>::value == 2>>:
    compat::conjunction<std::is_same<compat::string_view,
                          typename std::tuple_element<0, Pair>::type>,
      std::is_same<compat::string_view,
        typename std::tuple_element<1, Pair>::type>> {};

template <typename Names, std::size_t... Index>
auto name_table_entries(compat::index_sequence<Index...>)
  -> compat::conjunction<
    valid_name_pair<typename std::tuple_element<Index, Names>::type>...>;

template <typename Names, typename = void>
struct valid_name_table: std::false_type {};

template <typename Names>
struct valid_name_table<Names,
  compat::void_t<decltype(name_table_entries<Names>(
    compat::make_index_sequence<std::tuple_size<Names>::value>{}))>>:
    decltype(name_table_entries<Names>(
      compat::make_index_sequence<std::tuple_size<Names>::value>{})) {};

constexpr compat::string_view resolve_name(const std::tuple<> &,
  compat::string_view name) {
  return name;
}

template <typename Names, std::size_t... Index>
constexpr auto name_entries(const Names &overrides,
  compat::index_sequence<Index...>)
  -> std::array<std::pair<compat::string_view, compat::string_view>,
    sizeof...(Index)> {
  return {{name_pair(std::get<Index>(overrides))...}};
}

template <typename Names>
OMNI_CPP14_CONSTEXPR compat::string_view resolve_name(const Names &overrides,
  compat::string_view name) {
  static_assert(valid_name_table<Names>::value,
    "Name overrides require string-view pairs; use mapping::names_dict "
    "and keep the backing text alive while using diagnostics");
  const auto entries = name_entries(overrides,
    compat::make_index_sequence<std::tuple_size<Names>::value>{});
  for (const auto &entry : entries)
    if (entry.first == name)
      return entry.second;
  return name;
}

template <typename Names>
compat::optional<compat::string_view> original_name(const Names &overrides,
  compat::string_view external) {
  const auto entries = name_entries(overrides,
    compat::make_index_sequence<std::tuple_size<Names>::value>{});
  for (const auto &entry : entries)
    if (entry.second == external)
      return entry.first;
  return compat::nullopt;
}

template <typename Group>
compat::optional<compat::string_view> group_alias(const Group &,
  compat::string_view, compat::index_sequence<>) {
  return compat::nullopt;
}

template <typename Group, std::size_t... Index>
compat::optional<compat::string_view> group_alias(const Group &group,
  compat::string_view alias, compat::index_sequence<Index...>) {
  const bool matches[] = {false,
    (compat::string_view{std::get<Index + 1>(group)} == alias)...};
  for (const bool match : matches)
    if (match)
      return compat::string_view{std::get<0>(group)};

  return compat::nullopt;
}

template <typename Aliases>
auto resolve_alias(const Aliases &aliases, compat::string_view alias, int)
  -> decltype(compat::invoke(aliases, alias)) {
  return compat::invoke(aliases, alias);
}

inline compat::optional<compat::string_view> resolve_groups(
  const std::tuple<> &, compat::string_view, compat::index_sequence<>) {
  return compat::nullopt;
}

template <typename Aliases, std::size_t... Index>
compat::optional<compat::string_view> resolve_groups(const Aliases &aliases,
  compat::string_view alias, compat::index_sequence<Index...>) {
  const compat::optional<compat::string_view> matches[] = {
    compat::nullopt,
    group_alias(std::get<Index>(aliases), alias,
      compat::make_index_sequence<std::tuple_size<
        compat::remove_cvref_t<decltype(std::get<Index>(aliases))>>::value
          - 1>{})...};
  for (const auto &match : matches)
    if (match)
      return match;

  return compat::nullopt;
}

template <typename Aliases>
compat::optional<compat::string_view> resolve_alias(const Aliases &aliases,
  compat::string_view alias, long) {
  return resolve_groups(aliases, alias,
    compat::make_index_sequence<std::tuple_size<Aliases>::value>{});
}

struct policy_name {
  compat::string_view spelling;
  bool is_canonical;
};

struct alias_group_names {
  template <typename Name, typename... Aliases>
  OMNI_CPP14_CONSTEXPR auto operator()(const Name &name,
    const Aliases &...aliases) const
    -> std::array<policy_name, 1 + sizeof...(Aliases)> {
    return {{{compat::string_view{name}, true},
      {compat::string_view{aliases}, false}...}};
  }
};

template <typename Names>
OMNI_CPP14_CONSTEXPR bool contains_name(const Names &names,
  compat::string_view name) {
  for (const auto &candidate : names)
    if (compat::string_view{candidate} == name)
      return true;

  return false;
}

struct collect_policy_names {
  template <typename... Entries>
  constexpr auto operator()(const Entries &...entries) const
    -> std::array<policy_name, sizeof...(Entries)> {
    return {{entries...}};
  }
};

template <typename Names,
  typename Groups,
  typename Overrides,
  std::size_t... Index>
OMNI_CPP14_CONSTEXPR bool valid_alias_groups(const Names &names,
  const Groups &groups,
  compat::index_sequence<Index...>,
  const Overrides &overrides) {
  const auto entries = compat::apply(collect_policy_names{}, std::tuple_cat(
    compat::apply(alias_group_names{}, std::get<Index>(groups))...));
  // Fixed-size arrays keep validation allocation-free.
  const auto names_valid = std::array<bool, sizeof...(Index)>{{
    contains_name(names, compat::string_view{
      std::get<0>(std::get<Index>(groups))})...}};
  for (const bool valid : names_valid)
    if (!valid)
      return false;

  for (std::size_t index = 0; index < entries.size(); ++index) {
    if (!entries[index].is_canonical)
      for (const auto &name : names)
        if (entries[index].spelling
          == resolve_name(overrides, compat::string_view{name}))
          return false;
    for (std::size_t previous = 0; previous < index; ++previous)
      if (entries[index].is_canonical == entries[previous].is_canonical
        && entries[index].spelling == entries[previous].spelling)
        return false;
  }
  return true;
}

template <typename Names, typename Groups, std::size_t... Index>
OMNI_CPP14_CONSTEXPR bool valid_field_groups(const Names &names,
  const Groups &groups, compat::index_sequence<Index...>) {
  const std::array<compat::string_view, sizeof...(Index)> keys{{
    compat::string_view{std::get<0>(std::get<Index>(groups))}...}};
  for (std::size_t index = 0; index < keys.size(); ++index) {
    if (!contains_name(names, keys[index]))
      return false;
    for (std::size_t previous = 0; previous < index; ++previous)
      if (keys[index] == keys[previous])
        return false;
  }
  return true;
}

// Type-only probe: malformed entries remove this declaration by substitution.
// Alias groups are nonempty; validator/default entries are key/value pairs.
template <typename Groups, bool PairsOnly, std::size_t... Index>
auto valid_policy_entries(compat::index_sequence<Index...>)
  -> compat::conjunction<compat::bool_constant<
    (std::tuple_size<typename std::tuple_element<Index, Groups>::type>::value
        != 0
      && (!PairsOnly || std::tuple_size<
        typename std::tuple_element<Index, Groups>::type>::value == 2))>...>;

template <typename Groups, bool PairsOnly = false, typename = void>
struct valid_policy_table: std::false_type {};

template <typename Groups, bool PairsOnly>
struct valid_policy_table<Groups, PairsOnly, compat::void_t<
    decltype(valid_policy_entries<Groups, PairsOnly>(
      compat::make_index_sequence<std::tuple_size<Groups>::value>{}))>>:
    decltype(valid_policy_entries<Groups, PairsOnly>(
      compat::make_index_sequence<std::tuple_size<Groups>::value>{})) {};

template <typename Policy>
using valid_named_policy_tables = compat::conjunction<
  compat::disjunction<compat::is_invocable<const decltype(std::declval<Policy>()
                                               .aliases_by_name) &,
                        compat::string_view>,
    valid_policy_table<decltype(std::declval<Policy>().aliases_by_name)>>,
  valid_name_table<decltype(std::declval<Policy>().name_overrides)>>;

template <typename Policy>
using valid_record_tables = compat::conjunction<
  valid_named_policy_tables<Policy>,
  valid_policy_table<decltype(std::declval<Policy>().validate_fields), true>,
  valid_policy_table<decltype(std::declval<Policy>().defaults_by_name), true>>;

template <typename Names, typename Aliases, typename Overrides>
constexpr bool check_aliases(const Names &,
  const Aliases &,
  std::true_type,
  const Overrides &) {
  return true;
}

template <typename Names, typename Aliases, typename Overrides>
OMNI_CPP14_CONSTEXPR bool check_aliases(const Names &names,
  const Aliases &aliases,
  std::false_type,
  const Overrides &overrides) {
  return valid_alias_groups(names,
    aliases,
    compat::make_index_sequence<std::tuple_size<Aliases>::value>{},
    overrides);
}

template <typename Names>
constexpr bool valid_name_overrides(const Names &, const std::tuple<> &) {
  return true;
}

template <typename Names, typename Overrides>
OMNI_CPP14_CONSTEXPR bool valid_name_overrides(const Names &names,
  const Overrides &overrides) {
  if (!valid_field_groups(names,
        overrides,
        compat::make_index_sequence<std::tuple_size<Overrides>::value>{}))
    return false;
  const auto entries = name_entries(overrides,
    compat::make_index_sequence<std::tuple_size<Overrides>::value>{});
  for (std::size_t index = 0; index < entries.size(); ++index) {
    for (std::size_t previous = 0; previous < index; ++previous)
      if (entries[index].second == entries[previous].second)
        return false;
    for (const auto &name : names)
      if (entries[index].first != compat::string_view{name}
        && entries[index].second == compat::string_view{name}
        && resolve_name(overrides, compat::string_view{name})
          == compat::string_view{name})
        return false;
  }
  return true;
}

template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool check_names(const Names &names,
  const Policy &policy) {
  return valid_name_overrides(names, policy.name_overrides)
    && check_aliases(names,
      policy.aliases_by_name,
      compat::is_invocable<const decltype(policy.aliases_by_name) &,
        compat::string_view>{},
      policy.name_overrides);
}

template <typename Names, typename Policy>
constexpr bool
  check_enum_policy_names(const Names &, const Policy &, std::false_type) {
  return false;
}

template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool check_enum_policy_names(const Names &names,
  const Policy &policy,
  std::true_type) {
  return check_names(names, policy);
}

template <typename Names, typename Policy>
constexpr bool check_record_policy_names(const Names &, const Policy &,
  std::false_type) { return false; }

template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool check_record_policy_names(const Names &names,
  const Policy &policy, std::true_type) {
  return check_names(names, policy)
    && valid_field_groups(names,
      policy.validate_fields,
      compat::make_index_sequence<
        std::tuple_size<decltype(policy.validate_fields)>::value>{})
    && valid_field_groups(names,
      policy.defaults_by_name,
      compat::make_index_sequence<
        std::tuple_size<decltype(policy.defaults_by_name)>::value>{});
}

} // namespace detail
} // namespace mapping
} // namespace omni
