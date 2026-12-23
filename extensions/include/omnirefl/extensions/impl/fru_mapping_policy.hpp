#pragma once

/** Functional record update providers; owners remain aggregates from
 * C++17 onward. Definitions precede the public default objects. */

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace mapping {

template <typename NameOverrides, typename AliasesByName>
struct enum_policy_t;

template <typename FilterFields,
  typename NameOverrides,
  typename AliasesByName,
  typename ValidateFields,
  typename Finalize,
  typename KeepNulls,
  typename DefaultsByName>
struct record_policy_t;

template <typename KeepNulls>
struct range_policy_t;

namespace detail {

template <typename NameOverrides, typename AliasesByName>
struct fru_for_enum_policy {
  private:
  using owner_t = enum_policy_t<NameOverrides, AliasesByName>;

  public:
  /** (QoL) Functional update of .name_overrides; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value))
  constexpr auto fru_name_overrides(Value &&value)
    const & -> enum_policy_t<compat::decay_t<Value>, AliasesByName> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::forward<Value>(value),
      this->derived().aliases_by_name,
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const NameOverrides &, const owner_t &>>>
  constexpr auto fru_name_overrides(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_name_overrides(std::declval<Result>())) {
    return this->fru_name_overrides(Result(compat::invoke(
      std::move(update.function),
      this->derived().name_overrides,
      this->derived())));
  }

  /** (QoL) Functional update of .name_overrides; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_name_overrides(
    Value &&value) && -> enum_policy_t<compat::decay_t<Value>, AliasesByName> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::forward<Value>(value),
      std::move(this->derived().aliases_by_name),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, NameOverrides &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_name_overrides(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_name_overrides(std::declval<Result>())) {
    return std::move(*this).fru_name_overrides(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().name_overrides),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .aliases_by_name; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_aliases_by_name(Value &&value)
    const & -> enum_policy_t<NameOverrides, compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      this->derived().name_overrides,
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const AliasesByName &, const owner_t &>>>
  constexpr auto fru_aliases_by_name(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_aliases_by_name(std::declval<Result>())) {
    return this->fru_aliases_by_name(Result(compat::invoke(
      std::move(update.function),
      this->derived().aliases_by_name,
      this->derived())));
  }

  /** (QoL) Functional update of .aliases_by_name; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_aliases_by_name(
    Value &&value) && -> enum_policy_t<NameOverrides, compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::move(this->derived().name_overrides),
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, AliasesByName &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_aliases_by_name(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_aliases_by_name(std::declval<Result>())) {
    return std::move(*this).fru_aliases_by_name(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().aliases_by_name),
      static_cast<const owner_t &>(*this))));
  }

  private:
  // Direct returns preserve constexpr updates in C++11.
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename FilterFields,
  typename NameOverrides,
  typename AliasesByName,
  typename ValidateFields,
  typename Finalize,
  typename KeepNulls,
  typename DefaultsByName>
struct record_policy_updates {
  private:
  using owner_t = record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName>;

  public:
  /** (QoL) Functional update of .filter_fields; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_filter_fields(
    Value &&value) const & -> record_policy_t<compat::decay_t<Value>,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::forward<Value>(value),
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const FilterFields &, const owner_t &>>>
  constexpr auto fru_filter_fields(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_filter_fields(std::declval<Result>())) {
    return this->fru_filter_fields(Result(compat::invoke(
      std::move(update.function),
      this->derived().filter_fields,
      this->derived())));
  }

  /** (QoL) Functional update of .filter_fields; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_filter_fields(
    Value &&value) && -> record_policy_t<compat::decay_t<Value>,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::forward<Value>(value),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, FilterFields &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_filter_fields(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_filter_fields(std::declval<Result>())) {
    return std::move(*this).fru_filter_fields(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().filter_fields),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .name_overrides; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value))
  constexpr auto fru_name_overrides(
    Value &&value) const & -> record_policy_t<FilterFields,
    compat::decay_t<Value>,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      std::forward<Value>(value),
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const NameOverrides &, const owner_t &>>>
  constexpr auto fru_name_overrides(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_name_overrides(std::declval<Result>())) {
    return this->fru_name_overrides(Result(compat::invoke(
      std::move(update.function),
      this->derived().name_overrides,
      this->derived())));
  }

  /** (QoL) Functional update of .name_overrides; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_name_overrides(
    Value &&value) && -> record_policy_t<FilterFields,
    compat::decay_t<Value>,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::forward<Value>(value),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, NameOverrides &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_name_overrides(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_name_overrides(std::declval<Result>())) {
    return std::move(*this).fru_name_overrides(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().name_overrides),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .aliases_by_name; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_aliases_by_name(
    Value &&value) const & -> record_policy_t<FilterFields,
    NameOverrides,
    compat::decay_t<Value>,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      std::forward<Value>(value),
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const AliasesByName &, const owner_t &>>>
  constexpr auto fru_aliases_by_name(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_aliases_by_name(std::declval<Result>())) {
    return this->fru_aliases_by_name(Result(compat::invoke(
      std::move(update.function),
      this->derived().aliases_by_name,
      this->derived())));
  }

  /** (QoL) Functional update of .aliases_by_name; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_aliases_by_name(
    Value &&value) && -> record_policy_t<FilterFields,
    NameOverrides,
    compat::decay_t<Value>,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::forward<Value>(value),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, AliasesByName &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_aliases_by_name(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_aliases_by_name(std::declval<Result>())) {
    return std::move(*this).fru_aliases_by_name(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().aliases_by_name),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .validate_fields; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_validate_fields(
    Value &&value) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    compat::decay_t<Value>,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      std::forward<Value>(value),
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const ValidateFields &, const owner_t &>>>
  constexpr auto fru_validate_fields(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_validate_fields(std::declval<Result>())) {
    return this->fru_validate_fields(Result(compat::invoke(
      std::move(update.function),
      this->derived().validate_fields,
      this->derived())));
  }

  /** (QoL) Functional update of .validate_fields; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_validate_fields(
    Value &&value) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    compat::decay_t<Value>,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::forward<Value>(value),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, ValidateFields &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_validate_fields(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_validate_fields(std::declval<Result>())) {
    return std::move(*this).fru_validate_fields(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().validate_fields),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .finalize; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_finalize(
    Value &&value) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    compat::decay_t<Value>,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      std::forward<Value>(value),
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const Finalize &, const owner_t &>>>
  constexpr auto fru_finalize(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_finalize(std::declval<Result>())) {
    return this->fru_finalize(Result(compat::invoke(std::move(update.function),
      this->derived().finalize,
      this->derived())));
  }

  /** (QoL) Functional update of .finalize; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_finalize(
    Value &&value) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    compat::decay_t<Value>,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::forward<Value>(value),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  template <typename F,
    typename Result =
      compat::decay_t<compat::invoke_result_t<F, Finalize &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_finalize(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_finalize(std::declval<Result>())) {
    return std::move(*this).fru_finalize(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().finalize),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .keep_nulls; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_keep_nulls(
    Value &&value) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    compat::decay_t<Value>,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      std::forward<Value>(value),
      this->derived().defaults_by_name);
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const KeepNulls &, const owner_t &>>>
  constexpr auto fru_keep_nulls(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_keep_nulls(std::declval<Result>())) {
    return this->fru_keep_nulls(Result(compat::invoke(
      std::move(update.function),
      this->derived().keep_nulls,
      this->derived())));
  }

  /** (QoL) Functional update of .keep_nulls; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_keep_nulls(
    Value &&value) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    compat::decay_t<Value>,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::forward<Value>(value),
      std::move(this->derived().defaults_by_name));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, KeepNulls &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_keep_nulls(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_keep_nulls(std::declval<Result>())) {
    return std::move(*this).fru_keep_nulls(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().keep_nulls),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .defaults_by_name; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto fru_defaults_by_name(
    Value &&value) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    compat::decay_t<Value>> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      std::forward<Value>(value));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const DefaultsByName &, const owner_t &>>>
  constexpr auto fru_defaults_by_name(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_defaults_by_name(std::declval<Result>())) {
    return this->fru_defaults_by_name(Result(compat::invoke(
      std::move(update.function),
      this->derived().defaults_by_name,
      this->derived())));
  }

  /** (QoL) Functional update of .defaults_by_name; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_defaults_by_name(
    Value &&value) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    compat::decay_t<Value>> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::forward<Value>(value));
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, DefaultsByName &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_defaults_by_name(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_defaults_by_name(std::declval<Result>())) {
    return std::move(*this).fru_defaults_by_name(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().defaults_by_name),
      static_cast<const owner_t &>(*this))));
  }

  private:
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }

  template <typename Filter,
    typename Names,
    typename Aliases,
    typename Validators,
    typename Finish,
    typename Nulls,
    typename Defaults>
  static constexpr auto make_policy(Filter &&filter,
    Names &&names,
    Aliases &&aliases,
    Validators &&validators,
    Finish &&finish,
    Nulls &&nulls,
    Defaults &&defaults) -> record_policy_t<compat::decay_t<Filter>,
    compat::decay_t<Names>,
    compat::decay_t<Aliases>,
    compat::decay_t<Validators>,
    compat::decay_t<Finish>,
    compat::decay_t<Nulls>,
    compat::decay_t<Defaults>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*filter_fields=*/std::forward<Filter>(filter),
      /*name_overrides=*/std::forward<Names>(names),
      /*aliases_by_name=*/std::forward<Aliases>(aliases),
      /*validate_fields=*/std::forward<Validators>(validators),
      /*finalize=*/std::forward<Finish>(finish),
      /*keep_nulls=*/std::forward<Nulls>(nulls),
      /*defaults_by_name=*/std::forward<Defaults>(defaults),
    };
  }
};

template <typename KeepNulls>
struct fru_for_range_policy {
  private:
  using owner_t = range_policy_t<KeepNulls>;

  public:
  /** (QoL) Functional update of .keep_nulls. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_keep_nulls(
    Value &&value) const & -> range_policy_t<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const KeepNulls &, const owner_t &>>>
  constexpr auto fru_keep_nulls(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_keep_nulls(std::declval<Result>())) {
    return this->fru_keep_nulls(Result(compat::invoke(
      std::move(update.function),
      this->derived().keep_nulls,
      this->derived())));
  }

  /** (QoL) Functional update consuming .keep_nulls. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_keep_nulls(
    Value &&value) && -> range_policy_t<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, KeepNulls &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_keep_nulls(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_keep_nulls(std::declval<Result>())) {
    return std::move(*this).fru_keep_nulls(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().keep_nulls),
      static_cast<const owner_t &>(*this))));
  }

  private:
  // Direct returns keep the updater bodies constexpr-compatible with C++11.
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

} // namespace detail
} // namespace mapping
} // namespace omni
