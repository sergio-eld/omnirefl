#pragma once

/** Record-aware checks for shared mapping policies. */

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/reflected_scope.hpp>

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
    typename compat::decay_t<compat::invoke_result_t<Check, T &&>>::value_type>>:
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

template <typename Policy>
struct record_policy_check {
  const Policy &policy;

  template <typename... Field>
  OMNI_CPP14_CONSTEXPR bool fields(omni::type_t<std::tuple<Field...>>) const {
    const std::array<compat::string_view, sizeof...(Field)> names{{
      Field::name()...}};
    if (!mapping::valid_record_policy(names, this->policy))
      return false;

    const bool valid[] = {true,
      (policy_filter_for<decltype(this->policy.filter_fields), Field>::value
        && valid_field_callbacks<Field>(this->policy.validate_fields,
          compat::make_index_sequence<std::tuple_size<
            decltype(this->policy.validate_fields)>::value>{}))...};
    for (const bool entry : valid)
      if (!entry)
        return false;
    return true;
  }

  template <typename Meta>
  OMNI_CPP14_CONSTEXPR bool operator()(omni::record_meta_t<Meta> record) const {
    return this->fields(omni::type_t<
        typename decltype(record)::accessible_data_members_t>{})
      && (std::is_same<compat::decay_t<decltype(this->policy.finalize)>,
            omni::fn::identity>::value
        || policy_validator_for<decltype((this->policy.finalize)),
          typename decltype(record)::reflected_type>::value);
  }
};

} // namespace detail

/** (QoL) Check policy names, filter, validators, and finalizer against a record.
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
} // namespace omni
