#pragma once

/** Record-aware policy checks and declared-member initializer producers. */

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <functional>

namespace omni {
namespace mapping {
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
struct policy_filter_for: std::false_type {};

template <typename Filter, typename Field>
struct policy_filter_for<Filter, Field, compat::void_t<
    decltype(compat::decay_t<compat::invoke_result_t<
      const Filter &, Field>>::value)>>:
    std::is_default_constructible<Filter> {};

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

template <typename Field, typename Producer, typename = void>
struct policy_default_for: std::false_type {};

template <typename Field, typename Producer>
struct policy_default_for<Field, Producer, compat::void_t<
    compat::invoke_result_t<const Producer &, Field>>>:
    std::is_constructible<typename Field::type,
      compat::invoke_result_t<const Producer &, Field>> {};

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
      this->into->emplace(compat::invoke(std::get<1>(group), Field{}));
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
        record_policy_shape<Policy>{})
      && (std::is_same<compat::decay_t<decltype(this->policy.finalize)>,
            omni::fn::identity>::value
        || policy_validator_for<decltype((this->policy.finalize)),
          typename decltype(record)::reflected_type>::value);
  }
};

} // namespace detail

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
    detail::record_policy_check<Policy>{policy}), type);
}

} // namespace mapping

namespace fn {

/** (QoL) Produce a field value from its accessible declared member initializer.
 * from_member_initializer :: field_meta -> field_value
 * Copies the value exposed by `field_meta::default_value()`. It never uses
 * `T{}` or constructs an enclosing record. An unavailable initializer or a
 * value that cannot be copied is rejected by `valid_record_policy`.
 * Direct invocation of an unsupported field reports a static assertion. */
struct from_member_initializer_t {
  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (traits::is<omni::data_member_meta_t, Field>()
      && Field::has_default_value_access()
      && std::is_copy_constructible<typename Field::type>::value))
  auto operator()(Field) const -> typename Field::type {
    return Field::default_value();
  }

  // Void keeps contract probing harmless for unrelated fields when dictionary
  // keys are runtime strings; directly calling this overload diagnoses misuse.
  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (traits::is<omni::data_member_meta_t, Field>()
      && (!Field::has_default_value_access()
        || !std::is_copy_constructible<typename Field::type>::value)))
  void operator()(Field) const {
    static_assert(Field::has_default_member_initializer(),
      "from_member_initializer requires a declared member initializer");
    static_assert(!Field::has_default_member_initializer()
        || Field::has_default_value_access(),
      "The declared member initializer is not accessible through reflection");
    static_assert(!Field::has_default_value_access()
        || std::is_copy_constructible<typename Field::type>::value,
      "from_member_initializer must copy the cached initializer value");
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr from_member_initializer_t from_member_initializer{};
#else
static constexpr const from_member_initializer_t &from_member_initializer =
  compat::detail::shared_state<from_member_initializer_t>::value;
#endif

} // namespace fn
} // namespace omni
