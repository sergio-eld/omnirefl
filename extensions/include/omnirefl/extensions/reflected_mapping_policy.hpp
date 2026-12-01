#pragma once

/** Record-aware policy checks and declared-member initializer producers. */

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <functional>

namespace omni {
namespace mapping {
namespace reflected_scope {
namespace detail {

template <typename Result, typename = void>
struct has_policy_diagnostics: std::false_type {};

template <typename Result>
struct has_policy_diagnostics<Result, compat::void_t<
    typename Result::diagnostics_type, decltype(std::declval<Result>().value),
    decltype(std::declval<Result>().diagnostics)>>:
    traits::is_optional<compat::decay_t<
      decltype(std::declval<Result>().value)>> {};

template <typename Check, typename T, typename = void>
struct policy_validator_for: std::false_type {};

template <typename Check, typename T>
struct policy_validator_for<Check, T, compat::void_t<
    typename compat::decay_t<
      compat::invoke_result_t<Check, T &&>>::value_type>>:
    compat::conjunction<
      std::is_same<T, typename compat::decay_t<
        compat::invoke_result_t<Check, T &&>>::value_type>,
      compat::disjunction<traits::is_expected_like<compat::decay_t<
        compat::invoke_result_t<Check, T &&>>>,
        has_policy_diagnostics<compat::decay_t<
          compat::invoke_result_t<Check, T &&>>>>> {};

template <typename Filter, typename Field, typename = void>
struct policy_type_filter_for: std::false_type {};

template <typename Filter, typename Field>
struct policy_type_filter_for<Filter, Field, compat::void_t<
    compat::bool_constant<bool(omni::fn::detail::invoke_type<Field &&>(
      Filter{}))>>>:
    compat::conjunction<omni::fn::detail::is_type_callable<Filter>,
      std::is_default_constructible<Filter>> {};

// Match fn::filter's unary trait result and nullary type predicate protocols.
template <typename Filter, typename Field, typename = void>
struct policy_filter_for: policy_type_filter_for<Filter, Field> {};

template <typename Filter, typename Field>
struct policy_filter_for<Filter, Field, compat::void_t<
    compat::bool_constant<bool(compat::decay_t<compat::invoke_result_t<
      const Filter &, Field &&>>::value)>>>:
    compat::conjunction<omni::fn::detail::is_type_callable<Filter>,
      std::is_default_constructible<Filter>> {};

template <typename Key, typename = void>
struct is_policy_string_token: std::false_type {};

template <typename Key>
struct is_policy_string_token<Key, compat::void_t<
    decltype(Key::equals(""))>>: std::true_type {};

template <typename Field, typename Group, std::size_t... Index>
constexpr bool valid_field_validators(compat::index_sequence<Index...>) {
  return compat::conjunction<policy_validator_for<
    const typename std::tuple_element<Index + 1, Group>::type &,
    typename Field::type>...>::value;
}

template <typename Field, typename Group>
constexpr bool valid_selected_validators(std::false_type) { return true; }

template <typename Field, typename Group>
constexpr bool valid_selected_validators(std::true_type) {
  return valid_field_validators<Field, Group>(
    compat::make_index_sequence<std::tuple_size<Group>::value - 1>{});
}

template <typename Field, typename Group>
constexpr bool valid_named_validators(const Group &, std::true_type) {
  return valid_selected_validators<Field, Group>(compat::bool_constant<
    std::tuple_element<0, Group>::type::equals(Field::name())>{});
}

template <typename Field, typename Group>
OMNI_CPP14_CONSTEXPR bool valid_named_validators(const Group &group,
  std::false_type) {
  return compat::string_view{std::get<0>(group)} != Field::name()
    || valid_selected_validators<Field, Group>(std::true_type{});
}

template <typename Field, typename Groups, std::size_t... Index>
OMNI_CPP14_CONSTEXPR bool valid_field_callbacks(const Groups &groups,
  compat::index_sequence<Index...>) {
  const bool valid[] = {true,
    valid_named_validators<Field>(std::get<Index>(groups),
      is_policy_string_token<typename std::tuple_element<0,
        typename std::tuple_element<Index, Groups>::type>::type>{})...};
  for (const bool entry : valid)
    if (!entry)
      return false;
  return true;
}

// Preserve metadata-aware producers when both callable forms are available.
template <typename Producer, typename Field>
auto invoke_default_producer(const Producer &producer, Field field)
  -> decltype(compat::invoke(producer, std::move(field))) {
  return compat::invoke(producer, std::move(field));
}

OMNI_CONSTRAINED_TEMPLATE((typename Producer, typename Field),
  (!compat::is_invocable<const Producer &, Field>::value))
auto invoke_default_producer(const Producer &producer, Field)
  -> decltype(compat::invoke(producer)) {
  return compat::invoke(producer);
}

template <typename Field, typename Producer, typename = void>
struct policy_default_for: std::false_type {};

template <typename Field, typename Producer>
struct policy_default_for<Field, Producer, compat::void_t<
    decltype(invoke_default_producer(std::declval<const Producer &>(),
      Field{}))>>:
    std::is_constructible<typename Field::type,
      decltype(invoke_default_producer(std::declval<const Producer &>(),
        Field{}))> {};

// Name selection precedes callback instantiation for type-carried keys.
// A null destination queries availability without producing a value.
template <typename Field>
struct record_field_default {
  compat::optional<typename Field::type> *into;
  bool found;

  template <typename Group>
  void store(const Group &group, std::true_type) {
    this->found = true;
    if (this->into)
      this->into->emplace(invoke_default_producer(
        std::get<1>(group), Field{}));
  }

  template <typename Group>
  void store(const Group &, std::false_type) {}

  template <typename Group>
  void selected(const Group &, std::false_type) {}

  template <typename Group>
  void selected(const Group &group, std::true_type) {
    this->store(group, policy_default_for<Field,
      typename std::tuple_element<1, Group>::type>{});
  }

  template <typename Group>
  void select(const Group &group, std::true_type) {
    this->selected(group, compat::bool_constant<
      std::tuple_element<0, Group>::type::equals(Field::name())>{});
  }

  template <typename Group>
  void select(const Group &group, std::false_type) {
    if (compat::string_view{std::get<0>(group)} == Field::name())
      this->selected(group, std::true_type{});
  }

  template <typename Group>
  void operator()(const Group &group) {
    this->select(group, is_policy_string_token<
      typename std::tuple_element<0, Group>::type>{});
  }
};

template <typename Field, typename Group>
constexpr bool valid_selected_default(std::false_type) { return true; }

template <typename Field, typename Group>
constexpr bool valid_selected_default(std::true_type) {
  return policy_default_for<Field,
    typename std::tuple_element<1, Group>::type>::value;
}

template <typename Field, typename Group>
constexpr bool valid_named_default(const Group &, std::true_type) {
  return valid_selected_default<Field, Group>(compat::bool_constant<
    std::tuple_element<0, Group>::type::equals(Field::name())>{});
}

template <typename Field, typename Group>
OMNI_CPP14_CONSTEXPR bool valid_named_default(const Group &group,
  std::false_type) {
  return compat::string_view{std::get<0>(group)} != Field::name()
    || valid_selected_default<Field, Group>(std::true_type{});
}

template <typename Field, typename Groups, std::size_t... Index>
OMNI_CPP14_CONSTEXPR bool valid_field_defaults(const Groups &groups,
  compat::index_sequence<Index...>) {
  const bool valid[] = {true,
    valid_named_default<Field>(std::get<Index>(groups),
      is_policy_string_token<typename std::tuple_element<0,
        typename std::tuple_element<Index, Groups>::type>::type>{})...};
  for (const bool entry : valid)
    if (!entry)
      return false;
  return true;
}

template <typename Policy>
struct record_policy_check {
  const Policy &policy;

  template <typename Fields>
  constexpr bool fields(omni::type_t<Fields>, std::false_type) const {
    return false;
  }

  template <typename... Field>
  OMNI_CPP14_CONSTEXPR bool fields(omni::type_t<std::tuple<Field...>>,
    std::true_type) const {
    const std::array<compat::string_view, sizeof...(Field)> names{{
      Field::name()...}};
    if (!mapping::valid_record_policy(names, this->policy))
      return false;

    const bool valid[] = {true,
      (policy_filter_for<decltype(this->policy.filter_fields), Field>::value
        && valid_field_callbacks<Field>(this->policy.validate_fields,
          compat::make_index_sequence<std::tuple_size<
            decltype(this->policy.validate_fields)>::value>{})
        && valid_field_defaults<Field>(this->policy.defaults_by_name,
          compat::make_index_sequence<std::tuple_size<
            decltype(this->policy.defaults_by_name)>::value>{}))...};
    for (const bool entry : valid)
      if (!entry)
        return false;
    return true;
  }

  template <typename Meta>
  OMNI_CPP14_CONSTEXPR bool operator()(omni::record_meta_t<Meta> record) const {
    return this->fields(omni::type_t<
        typename decltype(record)::accessible_data_members_t>{},
        mapping::detail::record_policy_shape<Policy>{})
      && (std::is_same<compat::decay_t<decltype(this->policy.finalize)>,
            omni::fn::identity>::value
        || policy_validator_for<decltype((this->policy.finalize)),
          typename decltype(record)::reflected_type>::value);
  }
};

} // namespace detail

/** (QoL) Copy a field's accessible declared member initializer.
 * from_member_initializer :: field_meta -> field_value
 * Requires `has_default_value_access()` and a copyable field value. Uses the
 * cached value exposed by reflection; never substitutes `T{}` or constructs
 * the enclosing record. */
struct from_member_initializer_t {
  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (traits::is<omni::data_member_meta_t, Field>()
      && Field::has_default_value_access()
      && std::is_copy_constructible<typename Field::type>::value))
  auto operator()(Field) const -> typename Field::type {
    return Field::default_value();
  }
};

} // namespace reflected_scope

/** (QoL) Check policy names and callback contracts against a record.
 * Does not invoke validators or the finalizer. Typed dictionary keys avoid
 * probing a generic validator against unrelated fields. Opaque alias resolvers
 * retain responsibility for their returned names.
 * Use with `static_assert` from C++14 when the policy is constant-evaluable;
 * C++11 and runtime policies can use the Boolean result at runtime. */
OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Policy),
  (is_record_policy<Policy>::value))
constexpr bool valid_record_policy(omni::type_t<Record> type,
  const Policy &policy) {
  return omni::reflected_call(omni::fn::instrumented_validation(
    reflected_scope::detail::record_policy_check<Policy>{policy}), type);
}

} // namespace mapping

namespace fn {

using mapping::reflected_scope::from_member_initializer_t;

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr from_member_initializer_t from_member_initializer{};
#else
static constexpr const from_member_initializer_t &from_member_initializer =
  compat::detail::shared_state<from_member_initializer_t>::value;
#endif

} // namespace fn
} // namespace omni

// TODO: [medium] Consider initializer access with restricted construction or
// noncopyable values. Keep inaccessible member initializers explicit failures;
// never substitute T{}.
