#pragma once

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/functional.hpp>
#include <omnirefl/reflected_scope.hpp>
#include <omnirefl/serialization/ryml/core.hpp>
#include <omnirefl/serialization/ryml/with_diagnostics.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace ryml {
namespace detail {

// Only default selection can share the traversal of repeated scalar records.
// Global arithmetic mappings are forbidden. String registrations are checked
// in customization.hpp once their lookup is available.
template <typename Selector, typename T, typename = void>
struct path_independent_scalar:
    compat::bool_constant<std::is_arithmetic<T>::value
      && (std::is_same<Selector, reflected_scope::mapping_to_type_t>::value
        || std::is_same<Selector,
          reflected_scope::mapping_from_type_t>::value)> {};

template <typename T>
struct state_schema {
  // Keep the schema for parameterless element() and delegated range mapping.
  template <template <typename> class State, typename Config>
  static constexpr auto bind(const State<Config> &state)
    -> State<typename Config::template at_schema<T>> {
    return {state};
  }

  // Reset the internal path only when no field mapper can observe it.
  // Diagnostic paths come from the document tree.
  template <typename Config, typename... F>
  using record_path = compat::conditional_t<
    compat::conjunction<
      // Terminal children skip mapper lookup, including string registrations.
      compat::bool_constant<(Config::depth < Config::depth_limit)>,
      path_independent_scalar<typename Config::select_mapping_type,
        typename omni::data_member_meta_t<F>::type>...>::value,
    schema_path<root_path_name>,
    typename Config::path_type>;

  template <typename Config, typename... F>
  static constexpr auto record(const read_state_t<Config> &state,
    omni::type_t<std::tuple<omni::data_member_meta_t<F>...>>)
    -> read_state_t<
      typename Config::template at_schema<T, record_path<Config, F...>>> {
    return {state};
  }

  template <typename Config, typename... F>
  static constexpr auto record(const write_state_t<Config> &state,
    omni::type_t<std::tuple<omni::data_member_binding_t<const T, F>...>>)
    -> write_state_t<
      typename Config::template at_schema<T, record_path<Config, F...>>> {
    return {state};
  }
};

// Before constexpr if, tag dispatch selects among different result types.
#if !defined(__cpp_if_constexpr) || 201606L > __cpp_if_constexpr
template <bool FirstAvailable, bool SecondAvailable>
struct first_available_case {
  template <typename First, typename Second, typename Third>
  static constexpr First get(const First &first, const Second &,
    const Third &) { return first; }
};

template <>
struct first_available_case<false, true> {
  template <typename First, typename Second, typename Third>
  static constexpr Second get(const First &, const Second &second,
    const Third &) { return second; }
};

template <>
struct first_available_case<false, false> {
  template <typename First, typename Second, typename Third>
  static constexpr Third get(const First &, const Second &,
    const Third &third) { return third; }
};
#endif

// Return the first registered mapping, or the default (possibly unavailable).
template <typename First, typename Second, typename Third>
constexpr auto first_available(const First &first, const Second &second,
  const Third &third)
  OMNI_CPP11_TRAILING_RETURN(decltype(first_available_case<
    !std::is_base_of<traits::cp::unavailable, First>::value,
    !std::is_base_of<traits::cp::unavailable, Second>::value>
      ::get(first, second, third))) {
#if defined(__cpp_if_constexpr) && 201606L <= __cpp_if_constexpr
  if constexpr (!std::is_base_of<traits::cp::unavailable, First>::value)
    return first;
  else if constexpr (!std::is_base_of<traits::cp::unavailable, Second>::value)
    return second;
  else
    return third;
#else
  return first_available_case<
    !std::is_base_of<traits::cp::unavailable, First>::value,
    !std::is_base_of<traits::cp::unavailable, Second>::value>
      ::get(first, second, third);
#endif
}


struct alias_entry {
  compat::string_view alias;
  compat::string_view name;
};

// Compare bounded character buffers directly; view comparison operators
// lack C++11 constant evaluation. Lengths also preserve embedded NULs.
constexpr bool alias_less(const char *left,
  std::size_t left_size,
  const char *right,
  std::size_t right_size,
  std::size_t index = 0) {
  return index == right_size ? false
    : index == left_size ? true
    : static_cast<unsigned char>(left[index])
        == static_cast<unsigned char>(right[index])
      ? alias_less(left, left_size, right, right_size, index + 1)
      : static_cast<unsigned char>(left[index])
        < static_cast<unsigned char>(right[index]);
}

constexpr bool alias_less(compat::string_view left, compat::string_view right) {
  return alias_less(left.data(), left.size(), right.data(), right.size());
}

// Views borrow the strings supplied to aliases_dict; keep their storage alive.
template <std::size_t Size>
struct name_by_alias_lookup {
  // aliases_dict sorts these entries; users must not modify them afterward.
  std::array<alias_entry, Size> _entries;

  compat::optional<compat::string_view> operator()(
    compat::string_view alias) const {
    const auto found = std::lower_bound(this->_entries.begin(),
      this->_entries.end(),
      alias,
      [](const alias_entry &entry, compat::string_view alias) {
        return entry.alias < alias;
      });

    return found != this->_entries.end() && found->alias == alias
      ? compat::optional<compat::string_view>{found->name}
      : compat::nullopt;
  }
};

// C++11 lambda equivalent: unpack the canonical name and its aliases.
struct cpp11_invert_alias_group {
  template <typename... Aliases>
  OMNI_CPP14_CONSTEXPR auto operator()(compat::string_view name,
    const Aliases &...aliases) const
    -> decltype(std::make_tuple(
      alias_entry{compat::string_view{aliases}, name}...)) {
    return std::make_tuple(alias_entry{compat::string_view{aliases}, name}...);
  }
};

// C++11 cannot mutate arrays in constant evaluation. Build a new index order
// at each insertion, then copy entries only when materializing the result.
// Built-in arrays allow C++11 constexpr access; one slot handles Size=0.
template <std::size_t Size>
struct alias_buffer {
  alias_entry values[Size ? Size : 1];
};

template <std::size_t Size>
struct alias_order {
  std::size_t values[Size ? Size : 1];
};

template <std::size_t... Index>
constexpr alias_order<sizeof...(Index)> alias_indices(
  compat::index_sequence<Index...>) {
  return {{Index...}};
}

template <std::size_t Size>
constexpr std::size_t alias_position(const alias_buffer<Size> &entries,
  const alias_order<Size> &order,
  std::size_t next,
  std::size_t position) {
  return position == 0
      || !alias_less(entries.values[next].alias,
        entries.values[order.values[position - 1]].alias)
    ? position
    : alias_position(entries, order, next, position - 1);
}

template <std::size_t Size, std::size_t... Index>
constexpr alias_order<Size> insert_alias_index(const alias_order<Size> &order,
  std::size_t next,
  std::size_t position,
  compat::index_sequence<Index...>) {
  return {{(Index == position ? next
    : Index > position && Index <= next ? order.values[Index - 1]
    : order.values[Index])...}};
}

template <std::size_t Size>
constexpr alias_order<Size> insertion_sort(const alias_buffer<Size> &entries,
  const alias_order<Size> &order,
  std::size_t next = 1) {
  return next >= Size ? order
    : insertion_sort(entries,
        insert_alias_index(order,
          next,
          alias_position(entries, order, next, next),
          compat::make_index_sequence<Size>{}),
        next + 1);
}

template <std::size_t Size, std::size_t... Index>
constexpr std::array<alias_entry, Size> materialize_alias_array(
  const alias_buffer<Size> &entries,
  const alias_order<Size> &order,
  compat::index_sequence<Index...>) {
  return {{entries.values[order.values[Index]]...}};
}

template <std::size_t Size>
constexpr std::array<alias_entry, Size> sort_alias_entries(
  const alias_buffer<Size> &entries) {
  return materialize_alias_array(entries,
    insertion_sort(entries,
      alias_indices(compat::make_index_sequence<Size>{})),
    compat::make_index_sequence<Size>{});
}

// C++11 lambda equivalent: materialize and sort the flattened fixed-size table.
struct cpp11_sorted_aliases {
  template <typename... Entries>
  constexpr name_by_alias_lookup<sizeof...(Entries)> operator()(
    const Entries &...entries) const {
    return {
      /*_entries=*/sort_alias_entries(
        alias_buffer<sizeof...(Entries)>{{entries...}}),
    };
  }
};

template <typename F, typename = void>
struct is_alias_resolver: std::false_type {};

template <typename F>
struct is_alias_resolver<F,
  compat::void_t<compat::invoke_result_t<F &,
    compat::string_view>>>:
    std::is_same<compat::optional<compat::string_view>,
      compat::invoke_result_t<F &, compat::string_view>> {};

} // namespace detail

// REFACTORME: [high] Rename aliases_dict to make clear that it builds a
// resolver from input aliases to canonical names.
/** Builds an alias-to-name resolver from tuple-like string-view groups.
 * Each group starts with the canonical name; remaining entries are aliases.
 * The caller must ensure aliases do not match another group's canonical
 * name or aliases; collisions are not validated. Mapping results are
 * unspecified for collisions. Canonical names are not implicitly added as
 * aliases. Returned views borrow the supplied strings, whose storage must
 * outlive use of the resolver.
 *
```text
aliases_dict :: (group, ...) -> (string_view -> optional<string_view>)
```
 *
 * Full constexpr factory evaluation requires C++14: std::make_tuple,
 * std::tuple_cat, and std::get are not guaranteed constexpr in C++11.
 * The sorting implementation itself supports C++11 constant evaluation.
 */
template <typename... Groups>
OMNI_CPP14_CONSTEXPR auto aliases_dict(const Groups &...groups)
  -> decltype(compat::apply(detail::cpp11_sorted_aliases{},
    std::tuple_cat(compat::apply(
      detail::cpp11_invert_alias_group{}, groups)...))) {
  return compat::apply(detail::cpp11_sorted_aliases{},
    std::tuple_cat(compat::apply(
      detail::cpp11_invert_alias_group{}, groups)...));
}

namespace detail {

// Overload ranking selects direct construction before adapting a pointer-only
// mapping. Its fallback alone requires a default-constructible destination.
template <typename Mapping, typename T, typename State>
auto map_node_to_value_using(State state,
  const Mapping &mapping,
  ::ryml::ConstNodeRef node,
  omni::type_t<T> type,
  int)
  -> decltype(mapping(std::move(state), node, type)) {
  return mapping(std::move(state), node, type);
}

// Avoid probing pointer calls when value production is available: a generic
// callback can reject the unintended argument types inside its body.
OMNI_CONSTRAINED_TEMPLATE((typename Mapping, typename T, typename State),
  (compat::conjunction<std::is_default_constructible<T>,
    compat::negation<compat::is_invocable<const Mapping &, State,
      ::ryml::ConstNodeRef, omni::type_t<T>>>,
    compat::is_invocable<const Mapping &, State,
      ::ryml::ConstNodeRef, T *>>::value))
auto map_node_to_value_using(State state,
  const Mapping &mapping,
  ::ryml::ConstNodeRef node,
  omni::type_t<T>,
  long)
  -> with_diagnostics_t<T> {
  auto value = compat::make_optional<T>();
  auto mapped = mapping(std::move(state), node, &*value);
  return {
    /*value=*/mapped.value ? std::move(value) : compat::nullopt,
    /*diagnostics=*/std::move(mapped.diagnostics),
  };
}

// Apply the same diagnostic limits to native and adapted value results,
// including custom mappings which return warnings with an available value.
template <typename Mapping, typename T, typename State>
auto map_node_to_value(State state,
  const Mapping &mapping,
  ::ryml::ConstNodeRef node,
  omni::type_t<T> type) -> with_diagnostics_t<T> {
  const auto error_policy = state.config.error_policy;
  const bool stopped = state.limit_exceeded();
  // A single return keeps the mapped value in the caller's result storage.
  auto mapped = compat::invoke([&state, &mapping, node, type, stopped]()
    -> with_diagnostics_t<T> {
    if (stopped)
      return {compat::nullopt, {{
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
        /*base=*/{},
#endif
        state.config.error_policy, {}}, {}, {}}};

    return map_node_to_value_using(state, mapping, node, type,
      /*priority=*/0);
  });

  if (!stopped && !mapped.diagnostics.issues.empty()) {
    // One hard error needs no warning expansion or truncation.
    if (mapped.diagnostics.issues.size() == 1
      && !mapped.diagnostics.issues.front().warning)
      mapped.value.reset();
    else {
      auto result = make_node_accumulator(std::move(state));
      result.result.diagnostics.config.error_policy = error_policy;
      result.append({
        /*value=*/mapped.value ? compat::make_optional(compat::monostate{})
          : compat::nullopt,
        /*diagnostics=*/std::move(mapped.diagnostics),
      });
      if (!result.result.value)
        mapped.value.reset();
      mapped.diagnostics = std::move(result.result.diagnostics);
    }
  }
  mapped.diagnostics.config.error_policy = error_policy;
  return mapped;
}

// C++11 overload ranking prefers value production when assignment is possible.
// The trailing decltype excludes mappings without the type-tag overload.
OMNI_CONSTRAINED_TEMPLATE((typename Mapping, typename T, typename State),
  (std::is_assignable<T &, T &&>::value))
auto read_into(State state,
  const Mapping &mapping,
  ::ryml::ConstNodeRef node,
  T *into,
  int)
  -> decltype(mapping(std::move(state), node, omni::type_t<T>{}),
    with_diagnostics_t<compat::monostate>{}) {
  return mapping(std::move(state), node, omni::type_t<T>{})
    .transform([into](T &&value) -> compat::monostate {
      *into = std::move(value);
      return {};
    });
}

OMNI_CONSTRAINED_TEMPLATE((typename Mapping, typename T, typename State),
  (compat::conjunction<
    compat::negation<compat::conjunction<std::is_assignable<T &, T &&>,
      compat::is_invocable<const Mapping &, State,
        ::ryml::ConstNodeRef, omni::type_t<T>>>>,
    compat::is_invocable<const Mapping &, State,
      ::ryml::ConstNodeRef, T *>>::value))
auto read_into(State state,
  const Mapping &mapping,
  ::ryml::ConstNodeRef node,
  T *into,
  long) -> with_diagnostics_t<compat::monostate> {
  return mapping(std::move(state), node, into);
}

} // namespace detail

namespace reflected_scope {
namespace detail {

// Names depend only on token and metadata types. Do not construct policy
// callbacks merely to validate their tables, especially in C++11.
// Select the empty case before expanding metadata. The Boolean also avoids
// competing variadic partial specializations in C++11.
template <typename Fields,
  typename Names,
  typename Aliases,
  bool Empty = (std::tuple_size<Names>::value == 0
    && std::tuple_size<Aliases>::value == 0)>
struct valid_bound_record_names;

template <typename... Meta, typename Names, typename... Pair>
struct valid_bound_record_names<std::tuple<omni::data_member_meta_t<Meta>...>,
  Names,
  std::tuple<Pair...>,
  false> {
  using table = mapping::detail::policy_names<std::tuple<Pair...>, Names>;
  static constexpr bool value =
    table::matches(omni::detail::dictionary::key_names<sizeof...(Meta)>{
      {omni::data_member_meta_t<Meta>::name()...}});
};

// The ordinary policy needs no name checks or per-field instantiation.
template <typename Fields, typename Names, typename Aliases>
struct valid_bound_record_names<Fields, Names, Aliases, true>:
    std::true_type {};

// Select field types from the pack; elements are never accessed by index.
template <typename Predicate, typename Selected, typename... Field>
struct filter_field_types;

template <typename Predicate, typename... Selected>
struct filter_field_types<Predicate, std::tuple<Selected...>> {
  using type = std::tuple<Selected...>;
};

template <typename Predicate, typename... Selected, typename Field,
  typename... Rest>
struct filter_field_types<Predicate, std::tuple<Selected...>, Field, Rest...>:
    filter_field_types<Predicate,
      compat::conditional_t<
        omni::fn::detail::filter_constant<Predicate, Field &&>::value,
        std::tuple<Selected..., Field>,
        std::tuple<Selected...>>,
      Rest...> {};

template <typename Predicate, typename Fields>
struct filter_fields;

template <typename Predicate, typename... Field>
struct filter_fields<Predicate, std::tuple<Field...>>:
    filter_field_types<compat::decay_t<Predicate>, std::tuple<>, Field...> {};

} // namespace detail
} // namespace reflected_scope
} // namespace ryml
} // namespace omni
