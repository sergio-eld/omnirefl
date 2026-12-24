#pragma once

/** Record-aware policy checking and default-producer dispatch. */

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/reflected_scope.hpp>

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

// Select by name before probing a generic callback with the field type.
template <typename Field, typename Table>
using field_callback = decltype(omni::lookup_dict(std::declval<const Table &>(),
  Field{},
  mapping::detail::no_callback{}));

template <typename Field, typename Table>
using has_field_default =
  policy_default_for<Field, field_callback<Field, Table>>;

template <typename Field, typename Table>
using valid_field_defaults = compat::disjunction<
  std::is_same<field_callback<Field, Table>,
    const mapping::detail::no_callback &>,
  has_field_default<Field, Table>>;

template <typename Field, typename Table>
using valid_field_callbacks = compat::disjunction<
  std::is_same<field_callback<Field, Table>,
    const mapping::detail::no_callback &>,
  policy_validator_for<field_callback<Field, Table>, typename Field::type>>;

OMNI_CONSTRAINED_TEMPLATE((typename Meta, typename Table),
  (has_field_default<omni::data_member_meta_t<Meta>, Table>::value))
void apply_field_default(omni::data_member_meta_t<Meta> field,
  const Table &table,
  compat::optional<typename omni::data_member_meta_t<Meta>::type> *into) {
  into->emplace(invoke_default_producer(
    omni::lookup_dict(table, field, mapping::detail::no_callback{}),
    field));
}

OMNI_CONSTRAINED_TEMPLATE((typename Meta, typename Table),
  (!has_field_default<omni::data_member_meta_t<Meta>, Table>::value))
void apply_field_default(omni::data_member_meta_t<Meta>,
  const Table &,
  compat::optional<typename omni::data_member_meta_t<Meta>::type> *) {}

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
        && valid_field_callbacks<Field,
          decltype(this->policy.validate_fields)>::value
        && valid_field_defaults<Field,
          decltype(this->policy.defaults_by_name)>::value)...};
    for (const bool entry : valid)
      if (!entry)
        return false;
    return true;
  }

  template <typename Meta>
  OMNI_CPP14_CONSTEXPR bool operator()(omni::record_meta_t<Meta> record) const {
    return this->fields(omni::type_t<
        typename decltype(record)::accessible_data_members_t>{},
        mapping::detail::valid_record_tables<Policy>{})
      && (std::is_same<compat::decay_t<decltype(this->policy.finalize)>,
            omni::fn::identity>::value
        || policy_validator_for<decltype((this->policy.finalize)),
          typename decltype(record)::reflected_type>::value);
  }
};

} // namespace detail
} // namespace reflected_scope
} // namespace mapping
} // namespace omni
