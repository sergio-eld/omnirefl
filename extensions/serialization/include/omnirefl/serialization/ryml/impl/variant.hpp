#pragma once

#include <algorithm>
#include <array>
#include <tuple>

namespace omni {
namespace ryml {
namespace reflected_scope {
namespace detail {

// Ad hoc: lookup exposes callable types without a representation contract.
// REFACTORME: [high] Replace this built-in mapper table with shared
// representation information when the variant policy is designed.
// A C++ record may have a scalar mapper, so its type alone is insufficient.
enum class variant_kind {
  unknown, boolean, integer, number, string, enumeration, array, object
};

template <typename T, typename Mapping>
struct variant_representation:
    std::integral_constant<variant_kind, variant_kind::unknown> {};

template <typename T, typename Check>
struct variant_representation<T, map_boolean_node_t<Check>>:
    std::integral_constant<variant_kind, variant_kind::boolean> {};

template <typename T, typename Check>
struct variant_representation<T, map_integer_node_t<Check>>:
    std::integral_constant<variant_kind, variant_kind::integer> {};

template <typename T, typename Check>
struct variant_representation<T, map_number_node_t<Check>>:
    std::integral_constant<variant_kind, variant_kind::number> {};

template <typename T, typename Check>
struct variant_representation<T, map_string_node_t<Check>>:
    std::integral_constant<variant_kind, variant_kind::string> {};

template <typename T, typename Check>
struct variant_representation<T, map_range_node_t<Check>>:
    std::integral_constant<variant_kind, traits::is_key_value<T>::value
      ? variant_kind::object : variant_kind::array> {};

template <typename T, typename Policy, typename Check>
struct variant_representation<T, map_object_node_t<Policy, Check>>:
    std::integral_constant<variant_kind, variant_kind::object> {};

template <typename T, typename Policy, typename Check>
struct variant_representation<T, map_node_to_enum_t<Policy, Check>>:
    std::integral_constant<variant_kind, variant_kind::enumeration> {};

template <typename T, typename Check>
struct variant_representation<T, map_arithmetic_node_t<Check>>:
    std::integral_constant<variant_kind, std::is_same<bool, T>::value
      ? variant_kind::boolean : std::is_integral<T>::value
        ? variant_kind::integer : variant_kind::number> {};

template <typename T>
struct variant_representation<T, map_boolean_t>:
    std::integral_constant<variant_kind, variant_kind::boolean> {};

template <typename T>
struct variant_representation<T, map_integral_t>:
    std::integral_constant<variant_kind, variant_kind::integer> {};

template <typename T>
struct variant_representation<T, map_floating_point_t>:
    std::integral_constant<variant_kind, variant_kind::number> {};

template <typename T>
struct variant_representation<T, map_string_like_t>:
    std::integral_constant<variant_kind, variant_kind::string> {};

template <typename T, typename Policy>
struct variant_representation<T, map_range_t<Policy>>:
    std::integral_constant<variant_kind, traits::is_key_value<T>::value
      ? variant_kind::object : variant_kind::array> {};

template <typename T, typename Policy>
struct variant_representation<T, map_record_t<Policy>>:
    std::integral_constant<variant_kind, variant_kind::object> {};

template <typename T, typename Policy>
struct variant_representation<T, map_enum_t<Policy>>:
    std::integral_constant<variant_kind, variant_kind::enumeration> {};

template <typename T>
struct variant_representation<T, map_arithmetic_t>:
    std::integral_constant<variant_kind, std::is_same<bool, T>::value
      ? variant_kind::boolean : std::is_integral<T>::value
        ? variant_kind::integer : variant_kind::number> {};

template <variant_kind... Kinds>
struct distinct_variant_kinds: std::true_type {};

template <variant_kind Head, variant_kind... Tail>
struct distinct_variant_kinds<Head, Tail...>:
    compat::conjunction<compat::bool_constant<
      Head != variant_kind::unknown && Tail != variant_kind::unknown
        && Head != Tail>..., distinct_variant_kinds<Tail...>> {};

inline variant_kind variant_input_kind(::ryml::ConstNodeRef node) {
  if (node.is_map())
    return variant_kind::object;
  if (node.is_seq())
    return variant_kind::array;
  if (core::detail::is_boolean_node(node))
    return variant_kind::boolean;
  if (core::detail::is_unquoted_number_node(node))
    return node.val().is_integer() && (!node.has_val_tag()
        || ::ryml::TAG_INT == ::ryml::to_tag(node.val_tag()))
      ? variant_kind::integer : variant_kind::number;
  if (core::expect_string_node(node))
    return variant_kind::string;
  return variant_kind::unknown;
}

// Ordered by specificity. Invalid restricted values retain their mapper's
// diagnostic when no broader alternative matches; recognized values beat a
// shape-only match (enum over string, or integer over floating-point).
// Reserved non-finite numbers also outrank matching enum names and aliases.
// REFACTORME: [medium] Move this fixed precedence into the planned variant
// policy when representation and discriminator rules become configurable.
enum class variant_match_quality {
  none, invalid_value, shape, recognized_name, recognized_value
};

template <typename T, typename Mapping,
  variant_kind Kind = variant_representation<T, Mapping>::value>
struct variant_match {
  static variant_match_quality score(::ryml::ConstNodeRef node,
    variant_kind input, const Mapping &) {
    if (Kind == variant_kind::number && input == variant_kind::string
      && !omni::ryml::detail::quoted_nonfinite(node).empty())
      return variant_match_quality::recognized_value;

    return Kind == variant_kind::unknown || Kind == input
      || (Kind == variant_kind::number && input == variant_kind::integer)
      ? variant_match_quality::shape : variant_match_quality::none;
  }
};

template <typename T, typename Mapping>
struct variant_match<T, Mapping, variant_kind::integer> {
  static variant_match_quality score(::ryml::ConstNodeRef node,
    variant_kind input, const Mapping &) {
    return input != variant_kind::integer ? variant_match_quality::none
      : omni::ryml::detail::from_chars<T>(node.val())
        ? variant_match_quality::recognized_value
        : variant_match_quality::invalid_value;
  }
};

template <typename T, typename Mapping>
struct variant_match<T, Mapping, variant_kind::enumeration> {
  static variant_match_quality score(::ryml::ConstNodeRef node,
    variant_kind input, const Mapping &mapping) {
    if (input != variant_kind::string)
      return variant_match_quality::none;
    return core::reflected_scope::detail::parse_enum_name<T>(
      {node.val().str, node.val().len}, mapping.policy)
      ? variant_match_quality::recognized_name
      : variant_match_quality::invalid_value;
  }
};

template <typename T, typename State>
using variant_selected_mapping_t = compat::decay_t<decltype(compat::invoke(
  std::declval<State>().select_mapping, std::declval<State>().path(),
  omni::type_t<T>{}))>;

template <typename T, typename State, std::size_t... Index>
constexpr bool unambiguous_variant(compat::index_sequence<Index...>) {
  return distinct_variant_kinds<variant_representation<
    typename std::tuple_element<Index,
      traits::variant_alternatives_t<T>>::type,
    variant_selected_mapping_t<typename std::tuple_element<Index,
      traits::variant_alternatives_t<T>>::type, State>>::value...>::value;
}

// C++11 needs indexed recursion to return differently typed alternatives.
// The index stays private; alternatives use the same schema path and depth.
template <std::size_t Index, std::size_t Count>
struct read_variant_alternative {
  template <typename T, typename State>
  static auto apply(std::size_t selected, State state,
    ::ryml::ConstNodeRef node) -> with_diagnostics_t<T> {
    using alternative = typename std::tuple_element<Index,
      traits::variant_alternatives_t<T>>::type;
    if (selected == Index)
      return omni::ryml::detail::read_node(state, node,
        omni::type_t<alternative>{}).transform([](alternative value) -> T {
          return T{std::move(value)};
        });
    return read_variant_alternative<Index + 1, Count>::template apply<T>(
      selected, state, node);
  }
};

template <std::size_t Count>
struct read_variant_alternative<Count, Count> {
  template <typename T, typename State>
  static auto apply(std::size_t, State state, ::ryml::ConstNodeRef node)
    -> with_diagnostics_t<T> {
    return omni::ryml::detail::node_result(state, compat::expected<T, issue>{
      compat::unexpected<issue>{core::make_issue(
        json::issue_code::no_matching_alternative,
        json::value_kind::unknown, node)}}, node);
  }
};

template <typename T, typename State, std::size_t... Index>
auto read_variant(State state, ::ryml::ConstNodeRef node,
  compat::index_sequence<Index...>) -> with_diagnostics_t<T> {
  using alternatives = traits::variant_alternatives_t<T>;
  static_assert(unambiguous_variant<T, State>(
      compat::index_sequence<Index...>{}),
    "Ambiguous variant alternatives or unknown representation: "
    "provide a custom variant mapper; "
    "discriminator policy is not implemented yet");

  const auto input = variant_input_kind(node);
  const std::array<variant_match_quality, sizeof...(Index)> scores{{
    variant_match<
      typename std::tuple_element<Index, alternatives>::type,
      variant_selected_mapping_t<
        typename std::tuple_element<Index, alternatives>::type, State>>::score(
          node, input, compat::invoke(state.select_mapping, state.path(),
            omni::type_t<typename std::tuple_element<Index,
              alternatives>::type>{}))...}};
  const auto best = std::max_element(scores.begin(), scores.end());
  return read_variant_alternative<0, sizeof...(Index)>::template apply<T>(
    *best != variant_match_quality::none
      ? static_cast<std::size_t>(best - scores.begin()) : scores.size(),
    state, node);
}

} // namespace detail
} // namespace reflected_scope

namespace detail {

// C++11 visitor replaces a generic lambda while retaining borrowed values.
template <typename State>
struct write_variant_alternative {
  State state;

  template <typename T>
  auto operator()(const T &value) const -> ::ryml::NodeRef {
    const auto context = state_schema<T>::bind(this->state);
    const auto mapping = select_write_mapping(context, omni::type_t<T>{});
    return mapping(context, value);
  }
};

} // namespace detail

OMNI_CONSTRAINED_TEMPLATE_REDECL((typename T, typename State),
  (traits::is_variant_like<T>::value && is_read_state<State>::value))
auto map_node_to_variant_like_t::operator()(State state,
  ::ryml::ConstNodeRef node, omni::type_t<T>) const -> with_diagnostics_t<T> {
  if (state.limit_exceeded())
    return {compat::nullopt,
      detail::make_node_accumulator(state).result.diagnostics};

  return reflected_scope::detail::read_variant<T>(state, node,
    compat::make_index_sequence<std::tuple_size<
      traits::variant_alternatives_t<T>>::value>{});
}

OMNI_CONSTRAINED_TEMPLATE_REDECL((typename T, typename State),
  (traits::is_variant_like<T>::value
    && std::is_assignable<T &, T &&>::value
    && is_read_state<State>::value))
auto map_node_to_variant_like_t::operator()(State state,
  ::ryml::ConstNodeRef node, T *into) const
  -> with_diagnostics_t<compat::monostate> {
  assert(into);
  return (*this)(state, node, omni::type_t<T>{})
    .transform([into](T value) -> compat::monostate {
      *into = std::move(value);
      return {};
    });
}

OMNI_CONSTRAINED_TEMPLATE_REDECL((typename T, typename State),
  (traits::is_variant_like<T>::value && is_write_state<State>::value))
auto map_variant_like_t::operator()(State state, const T &value) const
  -> ::ryml::NodeRef {
  static_assert(reflected_scope::detail::unambiguous_variant<T, State>(
      compat::make_index_sequence<std::tuple_size<
        traits::variant_alternatives_t<T>>::value>{}),
    "Ambiguous variant alternatives or unknown representation: "
    "provide a custom variant mapper; "
    "discriminator policy is not implemented yet");

  return adapt::visit_variant(detail::write_variant_alternative<State>{state},
    value);
}

} // namespace ryml
} // namespace omni
