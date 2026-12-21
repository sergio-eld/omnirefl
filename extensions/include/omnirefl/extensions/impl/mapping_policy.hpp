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

// FIXME: [high] Apply traits::is_static_string to remaining name-provider
// checks consistently. Audit validator/default keys and the Protobuf, CLI,
// and CBOR branches.
// TODO: [high] Reassess runtime-string acceptance in other name APIs and
// whether their referenced lifetime requirements are intentional.
// string-view-lite equality is not constexpr in C++11.
constexpr bool same_policy_name(compat::string_view left,
  compat::string_view right, std::size_t index = 0) {
  return left.size() == right.size()
    && (index == left.size()
      || (left.data()[index] == right.data()[index]
        && same_policy_name(left, right, index + 1)));
}

struct override_name {
  compat::string_view cpp_name;

  template <typename Key,
    typename Value,
    template <typename, typename> class Pair>
  constexpr compat::string_view operator()(compat::string_view result,
    const Pair<Key, Value> &) const {
    return Key::equals(this->cpp_name) ? Value::view() : result;
  }
};

template <typename Names>
OMNI_CPP14_CONSTEXPR compat::string_view resolve_name(const Names &overrides,
  compat::string_view name) {
  return omni::fn::foldl(override_name{name}, name, overrides);
}

template <typename Names>
struct alias_spellings;

template <typename... Names>
struct alias_spellings<std::tuple<Names...>> {
  static constexpr auto get()
    -> omni::detail::dictionary::key_names<sizeof...(Names)> {
    return {{Names::view()...}};
  }
};

#if 201402L <= OMNI_CPLUSPLUS
template <typename Names>
constexpr bool contains_static_name(const Names &names,
  compat::string_view name) {
  for (std::size_t i = 0; i < names.size(); ++i)
    if (same_policy_name(compat::string_view{names[i]}, name))
      return true;
  return false;
}

template <typename Names, typename Keys>
constexpr bool all_names_known(const Names &names, const Keys &keys) {
  for (std::size_t i = 0; i < keys.size(); ++i)
    if (!contains_static_name(names, keys[i]))
      return false;
  return true;
}
#else
// Split both scans to bound C++11 constexpr depth even for late matches.
template <typename Names>
constexpr bool contains_static_name(const Names &names,
  compat::string_view name,
  std::size_t begin,
  std::size_t count) {
  return count == 0 ? false
    : count == 1
    ? same_policy_name(compat::string_view{names[begin]}, name)
    : contains_static_name(names, name, begin, count / 2)
      || contains_static_name(names,
        name,
        begin + count / 2,
        count - count / 2);
}

template <typename Names>
constexpr bool contains_static_name(const Names &names,
  compat::string_view name) {
  return contains_static_name(names, name, 0, names.size());
}

template <typename Names, std::size_t Size>
constexpr bool all_names_known(const Names &names,
  const omni::detail::dictionary::key_names<Size> &keys,
  std::size_t begin = 0,
  std::size_t count = Size) {
  return count == 0 ? true
    : count == 1
    ? contains_static_name(names, keys[begin])
    : all_names_known(names, keys, begin, count / 2)
      && all_names_known(names, keys, begin + count / 2, count - count / 2);
}

#endif

// Only newly introduced spellings can collide. An overridden original name
// no longer participates, so swaps and aliases restoring that name are valid.
template <typename Names, typename Keys, typename External>
OMNI_CPP14_CONSTEXPR bool unoverridden_names_clear(const Names &names,
  const Keys &overrides,
  const External &external) {
  for (const auto &name : names)
    if (!contains_static_name(overrides, compat::string_view{name})
      && contains_static_name(external, compat::string_view{name}))
      return false;
  return true;
}

// std::array's const indexing is constexpr in C++14; its iterators are not.
template <typename Name, std::size_t Size, typename Keys, typename External>
OMNI_CPP14_CONSTEXPR bool unoverridden_names_clear(
  const std::array<Name, Size> &names, const Keys &overrides,
  const External &external) {
  for (std::size_t index = 0; index < Size; ++index)
    if (!contains_static_name(overrides, compat::string_view{names[index]})
      && contains_static_name(external, compat::string_view{names[index]}))
      return false;
  return true;
}

// C++11 cannot loop during constant evaluation. Splitting the scan bounds
// constexpr call depth for wide generated records.
template <std::size_t Size, typename Keys, typename External>
constexpr bool unoverridden_names_clear(
  const omni::detail::dictionary::key_names<Size> &names,
  const Keys &overrides,
  const External &external,
  std::size_t begin = 0,
  std::size_t count = Size) {
  return count == 0 ? true
    : count == 1
    ? (contains_static_name(overrides, names[begin])
        || !contains_static_name(external, names[begin]))
    : unoverridden_names_clear(names, overrides, external, begin, count / 2)
      && unoverridden_names_clear(names,
        overrides,
        external,
        begin + count / 2,
        count - count / 2);
}

template <typename Aliases, typename Overrides>
struct policy_names;

template <typename... Pairs, typename... Overrides>
struct policy_names<std::tuple<Pairs...>, std::tuple<Overrides...>> {
  static constexpr auto get() -> omni::detail::dictionary::key_names<
    sizeof...(Pairs) + sizeof...(Overrides)> {
    return {{omni::detail::dictionary::key_type<Pairs>::view()...,
      omni::detail::dictionary::key_type<Overrides>::view()...}};
  }

  static constexpr auto override_keys()
    -> omni::detail::dictionary::key_names<sizeof...(Overrides)> {
    return {{omni::detail::dictionary::key_type<Overrides>::view()...}};
  }

  using external_strings =
    decltype(std::tuple_cat(std::declval<typename Pairs::second_type>()...,
      std::declval<std::tuple<typename Overrides::second_type...>>()));

  static constexpr auto external_names()
    -> decltype(alias_spellings<external_strings>::get()) {
    return alias_spellings<external_strings>::get();
  }

  template <typename Names>
  static constexpr bool matches(const Names &names) {
    return all_names_known(names, get())
      && unoverridden_names_clear(names, override_keys(), external_names());
  }
};

struct original_name_from_override {
  compat::string_view external_name;

  template <typename Key,
    typename Value,
    template <typename, typename> class Pair>
  auto operator()(compat::optional<compat::string_view> result,
    const Pair<Key, Value> &) const -> compat::optional<compat::string_view> {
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
  const bool matches[] = {false, (Aliases::view() == alias)...};
  for (const bool match : matches)
    if (match)
      return Key::view();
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

// std::array iterators are not constexpr in C++14. Use const indexing.
template <typename Name, std::size_t Size>
constexpr bool contains_name(const std::array<Name, Size> &names,
  compat::string_view name) {
  return contains_static_name(names, name);
}

struct collect_policy_names {
  template <typename... Entries>
  constexpr auto operator()(const Entries &...entries) const
    -> std::array<policy_name, sizeof...(Entries)> {
    return {{entries...}};
  }
};

template <typename Names, typename Groups, std::size_t... Index>
OMNI_CPP14_CONSTEXPR bool valid_alias_groups(const Names &names,
  const Groups &groups,
  compat::index_sequence<Index...>) {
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
        if (entries[index].spelling == compat::string_view{name})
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

// Type-only probe: malformed pair entries fail substitution.
template <typename Groups, std::size_t... Index>
auto valid_policy_entries(compat::index_sequence<Index...>)
  -> compat::conjunction<compat::bool_constant<
    std::tuple_size<typename std::tuple_element<Index, Groups>::type>::value
    == 2>...>;

template <typename Groups, typename = void>
struct valid_policy_table: std::false_type {};

template <typename Groups>
struct valid_policy_table<Groups,
  compat::void_t<decltype(valid_policy_entries<Groups>(
    compat::make_index_sequence<std::tuple_size<Groups>::value>{}))>>:
    decltype(valid_policy_entries<Groups>(
      compat::make_index_sequence<std::tuple_size<Groups>::value>{})) {};

template <typename Policy>
using valid_record_tables = compat::conjunction<
  valid_policy_table<decltype(std::declval<Policy>().validate_fields)>,
  valid_policy_table<decltype(std::declval<Policy>().defaults_by_name)>>;

template <typename Names, typename... Pairs, typename Overrides>
OMNI_CPP14_CONSTEXPR bool aliases_match_names(const Names &names,
  const std::tuple<Pairs...> &,
  const Overrides &) {
  using table = policy_names<std::tuple<Pairs...>, Overrides>;
  constexpr auto keys = table::get();
  if (keys.size() == 0)
    return true;
  for (std::size_t index = 0; index < keys.size(); ++index)
    if (!contains_name(names, keys[index]))
      return false;
  return unoverridden_names_clear(names,
    table::override_keys(),
    table::external_names());
}

template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool check_policy_names(const Names &names,
  const Policy &policy) {
  return aliases_match_names(names,
    policy.aliases_by_name,
    policy.name_overrides);
}

template <typename Names, typename Policy>
constexpr bool check_record_policy_names(const Names &, const Policy &,
  std::false_type) { return false; }

template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool check_record_policy_names(const Names &names,
  const Policy &policy, std::true_type) {
  return check_policy_names(names, policy)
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
