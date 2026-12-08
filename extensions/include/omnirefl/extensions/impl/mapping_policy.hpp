#pragma once

/** Policy alias resolution and table checks. */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/extensions/dictionary.hpp>
#include <omnirefl/extensions/static_string.hpp>
#include <omnirefl/functional.hpp>

#include <array>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace mapping {
namespace detail {

using compat::get;

// FIXME: [high] Apply traits::is_static_string to remaining name-provider
// checks instead of concrete string types or member existence. Audit record
// overrides, validator/default keys, and the Protobuf, CLI, and CBOR branches.
// TODO: [high] Reassess runtime-string acceptance in other name APIs and
// whether their referenced lifetime requirements are intentional.
template <typename Names>
struct valid_name_table: std::false_type {};

template <typename... Keys, typename... Values>
struct valid_name_table<std::tuple<std::pair<Keys, Values>...>>:
    compat::conjunction<compat::bool_constant<
      traits::is_specialization_of<cpp11_static_string, Keys>()
        && traits::is_specialization_of<cpp11_static_string, Values>()>...> {};

// string-view-lite equality is not constexpr in C++11.
constexpr bool same_policy_name(compat::string_view left,
  compat::string_view right, std::size_t index = 0) {
  return left.size() == right.size()
    && (index == left.size()
      || (left.data()[index] == right.data()[index]
        && same_policy_name(left, right, index + 1)));
}

template <std::size_t Size>
constexpr compat::string_view resolve_override_name(
  const omni::detail::dictionary::key_names<Size> &keys,
  const omni::detail::dictionary::key_names<Size> &values,
  compat::string_view name, std::size_t remaining = Size) {
  return remaining == 0 ? name
    : same_policy_name(keys[remaining - 1], name) ? values[remaining - 1]
    : resolve_override_name(keys, values, name, remaining - 1);
}

constexpr compat::string_view resolve_name(const std::tuple<> &,
  compat::string_view name) {
  return name;
}

// Text depends only on the table's types. Avoid constructing tokens or
// calling non-constexpr libc++ tuple access during C++11 validation.
template <typename... Keys, typename... Values>
constexpr compat::string_view resolve_name(
  type_t<std::tuple<std::pair<Keys, Values>...>>, compat::string_view name) {
  return resolve_override_name(
    omni::detail::dictionary::key_names<sizeof...(Keys)>{{
      omni::detail::static_text_view::of<Keys>()...}},
    omni::detail::dictionary::key_names<sizeof...(Values)>{{
      omni::detail::static_text_view::of<Values>()...}}, name);
}

template <typename... Keys, typename... Values>
constexpr compat::string_view resolve_name(
  const std::tuple<std::pair<Keys, Values>...> &, compat::string_view name) {
  return resolve_name(type_t<std::tuple<std::pair<Keys, Values>...>>{}, name);
}

template <typename Names>
struct alias_spellings;

template <typename... Names>
struct alias_spellings<std::tuple<Names...>> {
  static constexpr auto get()
    -> omni::detail::dictionary::key_names<sizeof...(Names)> {
    return {{omni::detail::static_text_view::of<Names>()...}};
  }
};

template <typename Names>
constexpr bool contains_static_name(const Names &names,
  compat::string_view name, std::size_t index = 0) {
  return index != names.size()
    && (same_policy_name(compat::string_view{names[index]}, name)
      || contains_static_name(names, name, index + 1));
}

template <typename Names, typename Keys>
constexpr bool all_names_known(const Names &names, const Keys &keys,
  std::size_t index = 0) {
  return index == keys.size()
    || (contains_static_name(names, compat::string_view{keys[index]})
      && all_names_known(names, keys, index + 1));
}

template <typename Names, std::size_t Size, typename Overrides>
constexpr compat::string_view accepted_name(const Names &names,
  const omni::detail::dictionary::key_names<Size> &aliases,
  type_t<Overrides> overrides, std::size_t index) {
  return index < names.size()
    ? resolve_name(overrides, compat::string_view{names[index]})
    : aliases.values[index - names.size()];
}

// Public name checks also accept non-indexed ranges; only fixed-size tables
// below need the C++11 constexpr path used when binding generated metadata.
template <typename Names, std::size_t Size, typename Overrides>
OMNI_CPP14_CONSTEXPR bool non_overlapping_names(const Names &names,
  const omni::detail::dictionary::key_names<Size> &aliases,
  type_t<Overrides> overrides) {
  for (const auto &name : names) {
    const auto resolved = resolve_name(overrides, compat::string_view{name});
    for (std::size_t index = 0; index < Size; ++index)
      if (same_policy_name(resolved, aliases[index]))
        return false;
    if (std::tuple_size<Overrides>::value != 0)
      for (const auto &other : names)
        if (!same_policy_name(compat::string_view{name},
              compat::string_view{other})
          && same_policy_name(resolved,
            resolve_name(overrides, compat::string_view{other})))
          return false;
  }
  return omni::detail::dictionary::unique_keys(aliases);
}

// Fixed-size tables cache spellings below; dynamic name ranges use the
// on-demand resolution above without introducing allocation.
template <typename Names, std::size_t Size>
constexpr bool distinct_resolved_name(const Names &names,
  const omni::detail::dictionary::key_names<Size> &resolved,
  std::size_t index, std::size_t previous, std::size_t count) {
  return count == 0 ? true
    : count == 1 ? ((index < names.size() && previous < names.size()
          && same_policy_name(names[index], names[previous]))
        || !same_policy_name(resolved[index], resolved[previous]))
    : distinct_resolved_name(names, resolved, index, previous, count / 2)
      && distinct_resolved_name(names, resolved, index,
        previous + count / 2, count - count / 2);
}

// Unchanged primary names are already distinct. Compare renamed primaries
// against all primaries, then aliases against earlier accepted names. Splitting
// comparisons keeps C++11 constexpr call depth logarithmic.
template <typename Names, std::size_t Size>
constexpr bool non_overlapping_resolved_names(const Names &names,
  const omni::detail::dictionary::key_names<Size> &resolved,
  std::size_t begin = 0, std::size_t count = Size) {
  return count == 0 ? true
    : count == 1 ? ((begin < names.size()
          && same_policy_name(names[begin], resolved[begin]))
      || distinct_resolved_name(names, resolved, begin, 0,
        begin < names.size() ? names.size() : begin))
    : non_overlapping_resolved_names(names, resolved, begin, count / 2)
      && non_overlapping_resolved_names(names, resolved,
        begin + count / 2, count - count / 2);
}

// Resolve each primary name once. Repeating override lookup for every pair
// exceeds Clang's constexpr step budget for otherwise modest enum policies.
template <typename Names, std::size_t Size, typename Overrides,
  std::size_t... Index>
constexpr bool non_overlapping_static_names(const Names &names,
  const omni::detail::dictionary::key_names<Size> &aliases,
  type_t<Overrides> overrides, compat::index_sequence<Index...>) {
  return non_overlapping_resolved_names(names,
    omni::detail::dictionary::key_names<sizeof...(Index)>{{
      accepted_name(names, aliases, overrides, Index)...}});
}

template <std::size_t Count, std::size_t Size, typename Overrides>
constexpr bool non_overlapping_names(
  const omni::detail::dictionary::key_names<Count> &names,
  const omni::detail::dictionary::key_names<Size> &aliases,
  type_t<Overrides> overrides) {
  return non_overlapping_static_names(names, aliases, overrides,
    compat::make_index_sequence<Count + Size>{});
}

template <typename Name, std::size_t Count, std::size_t Size,
  typename Overrides>
constexpr bool non_overlapping_names(const std::array<Name, Count> &names,
  const omni::detail::dictionary::key_names<Size> &aliases,
  type_t<Overrides> overrides) {
  return non_overlapping_static_names(names, aliases, overrides,
    compat::make_index_sequence<Count + Size>{});
}

template <typename Aliases, typename Overrides>
struct enum_policy_names;

template <typename... Pairs, typename... Overrides>
struct enum_policy_names<std::tuple<Pairs...>, std::tuple<Overrides...>> {
  static constexpr auto get()
    -> omni::detail::dictionary::key_names<
      sizeof...(Pairs) + sizeof...(Overrides)> {
    return {{omni::detail::static_text_view::of<
        omni::detail::dictionary::key_type<Pairs>>()...,
      omni::detail::static_text_view::of<
        omni::detail::dictionary::key_type<Overrides>>()...}};
  }
};

template <typename... Pairs>
using enum_alias_strings = decltype(std::tuple_cat(
  get<1>(std::declval<const Pairs &>())...));

struct original_name_from_override {
  compat::string_view external_name;

  template <typename Key, typename Value>
  auto operator()(compat::optional<compat::string_view> result,
    const std::pair<Key, Value> &) const
    -> compat::optional<compat::string_view> {
    return Value::equals(this->external_name)
      ? compat::optional<compat::string_view>{Key::view()} : result;
  }
};

template <typename Names>
compat::optional<compat::string_view> original_name(const Names &overrides,
  compat::string_view external) {
  return omni::fn::foldl(original_name_from_override{external},
    compat::optional<compat::string_view>{}, overrides);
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

template <typename Key, typename... Aliases,
  template <typename, typename> class Pair>
compat::optional<compat::string_view> group_alias(
  const Pair<Key, std::tuple<Aliases...>> &, compat::string_view alias) {
  const bool matches[] = {false,
    (omni::detail::static_text_view::of<Aliases>() == alias)...};
  for (const bool match : matches)
    if (match)
      return omni::detail::static_text_view::of<Key>();
  return compat::nullopt;
}

template <typename Group>
compat::optional<compat::string_view> group_alias(const Group &group,
  compat::string_view alias) {
  return group_alias(group, alias,
    compat::make_index_sequence<std::tuple_size<Group>::value - 1>{});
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
    group_alias(std::get<Index>(aliases), alias)...};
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

template <typename Names, typename... Keys, typename... Values>
OMNI_CPP14_CONSTEXPR bool valid_name_overrides(const Names &names,
  const std::tuple<std::pair<Keys, Values>...> &overrides) {
  // Token types provide the complete table, independently of policy objects.
  constexpr compat::array<
    compat::pair<compat::string_view, compat::string_view>,
    sizeof...(Keys)> entries{{{Keys::view(), Values::view()}...}};
  for (std::size_t index = 0; index < entries.size(); ++index) {
    if (!contains_name(names, entries[index].first))
      return false;
    for (std::size_t previous = 0; previous < index; ++previous)
      if (entries[index].first == entries[previous].first
        || entries[index].second == entries[previous].second)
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

template <typename Names, typename... Pairs, typename Overrides>
OMNI_CPP14_CONSTEXPR bool enum_aliases_match_names(const Names &names,
  const std::tuple<Pairs...> &, const Overrides &overrides) {
  constexpr omni::detail::dictionary::key_names<sizeof...(Pairs)> keys{{
    omni::detail::static_text_view::of<
      omni::detail::dictionary::key_type<Pairs>>()...}};
  for (std::size_t index = 0; index < sizeof...(Pairs); ++index)
    if (!contains_name(names, keys.values[index]))
      return false;
  return non_overlapping_names(names,
    alias_spellings<enum_alias_strings<Pairs...>>::get(), type_t<Overrides>{});
}

template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool check_enum_policy_names(const Names &names,
  const Policy &policy) {
  constexpr auto keys = enum_policy_names<std::tuple<>,
    decltype(policy.name_overrides)>::get();
  for (std::size_t index = 0; index < keys.size(); ++index)
    if (!contains_name(names, keys[index]))
      return false;
  return enum_aliases_match_names(names,
    policy.aliases_by_name, policy.name_overrides);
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
