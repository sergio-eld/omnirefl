#pragma once

/** Functional data-member update providers; owners remain aggregates from
 * C++17 onward. Definitions precede the public default objects. */

#include <omnirefl/compat.hpp>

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
struct tdm_for_enum_policy {
  /** (QoL) Functional update of .name_overrides; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const NameOverrides &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value))
  constexpr auto tdm_name_overrides(F &&f) const &
    -> enum_policy_t<compat::decay_t<Result>, AliasesByName> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      compat::invoke(std::forward<F>(f), this->derived().name_overrides),
      this->derived().aliases_by_name,
    };
  }

  /** (QoL) Functional update of .name_overrides; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, NameOverrides &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_name_overrides(F &&f) &&
    -> enum_policy_t<compat::decay_t<Result>, AliasesByName> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().name_overrides)),
      std::move(this->derived().aliases_by_name),
    };
  }

  /** (QoL) Functional update of .aliases_by_name; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const AliasesByName &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_aliases_by_name(F &&f) const &
    -> enum_policy_t<NameOverrides, compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      this->derived().name_overrides,
      compat::invoke(std::forward<F>(f), this->derived().aliases_by_name),
    };
  }

  /** (QoL) Functional update of .aliases_by_name; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, AliasesByName &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_aliases_by_name(F &&f) &&
    -> enum_policy_t<NameOverrides, compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::move(this->derived().name_overrides),
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().aliases_by_name)),
    };
  }

private:
  // Direct returns preserve constexpr updates in C++11.
  constexpr const enum_policy_t<NameOverrides, AliasesByName> &derived() const & {
    return static_cast<const enum_policy_t<NameOverrides, AliasesByName> &>(
      *this);
  }

  OMNI_CPP14_CONSTEXPR enum_policy_t<NameOverrides, AliasesByName> &derived() & {
    return static_cast<enum_policy_t<NameOverrides, AliasesByName> &>(*this);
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
  /** (QoL) Functional update of .filter_fields; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const FilterFields &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_filter_fields(
    F &&f) const & -> record_policy_t<compat::decay_t<Result>,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(
      compat::invoke(std::forward<F>(f), this->derived().filter_fields),
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  /** (QoL) Functional update of .filter_fields; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, FilterFields &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_filter_fields(
    F &&f) && -> record_policy_t<compat::decay_t<Result>,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().filter_fields)),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .name_overrides; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const NameOverrides &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value))
  constexpr auto tdm_name_overrides(
    F &&f) const & -> record_policy_t<FilterFields,
    compat::decay_t<Result>,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      compat::invoke(std::forward<F>(f), this->derived().name_overrides),
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  /** (QoL) Functional update of .name_overrides; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, NameOverrides &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_name_overrides(
    F &&f) && -> record_policy_t<FilterFields,
    compat::decay_t<Result>,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().name_overrides)),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .aliases_by_name; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const AliasesByName &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_aliases_by_name(
    F &&f) const & -> record_policy_t<FilterFields,
    NameOverrides,
    compat::decay_t<Result>,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      compat::invoke(std::forward<F>(f), this->derived().aliases_by_name),
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  /** (QoL) Functional update of .aliases_by_name; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, AliasesByName &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_aliases_by_name(
    F &&f) && -> record_policy_t<FilterFields,
    NameOverrides,
    compat::decay_t<Result>,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().aliases_by_name)),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .validate_fields; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const ValidateFields &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_validate_fields(
    F &&f) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    compat::decay_t<Result>,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      compat::invoke(std::forward<F>(f), this->derived().validate_fields),
      this->derived().finalize,
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  /** (QoL) Functional update of .validate_fields; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, ValidateFields &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_validate_fields(
    F &&f) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    compat::decay_t<Result>,
    Finalize,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().validate_fields)),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .finalize; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const Finalize &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_finalize(F &&f) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    compat::decay_t<Result>,
    KeepNulls,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      compat::invoke(std::forward<F>(f), this->derived().finalize),
      this->derived().keep_nulls,
      this->derived().defaults_by_name);
  }

  /** (QoL) Functional update of .finalize; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F, typename Result = compat::invoke_result_t<F &&, Finalize &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_finalize(
    F &&f) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    compat::decay_t<Result>,
    KeepNulls,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      compat::invoke(std::forward<F>(f), std::move(this->derived().finalize)),
      std::move(this->derived().keep_nulls),
      std::move(this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .keep_nulls; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const KeepNulls &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<DefaultsByName, const DefaultsByName &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_keep_nulls(F &&f) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    compat::decay_t<Result>,
    DefaultsByName> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      compat::invoke(std::forward<F>(f), this->derived().keep_nulls),
      this->derived().defaults_by_name);
  }

  /** (QoL) Functional update of .keep_nulls; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F, typename Result = compat::invoke_result_t<F &&, KeepNulls &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<DefaultsByName, DefaultsByName &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_keep_nulls(
    F &&f) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    compat::decay_t<Result>,
    DefaultsByName> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      compat::invoke(std::forward<F>(f), std::move(this->derived().keep_nulls)),
      std::move(this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .defaults_by_name; other members are copied. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const DefaultsByName &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, const FilterFields &>::value
      && std::is_constructible<AliasesByName, const AliasesByName &>::value
      && std::is_constructible<ValidateFields, const ValidateFields &>::value
      && std::is_constructible<Finalize, const Finalize &>::value
      && std::is_constructible<NameOverrides, const NameOverrides &>::value))
  constexpr auto tdm_defaults_by_name(
    F &&f) const & -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    compat::decay_t<Result>> {
    return make_policy(this->derived().filter_fields,
      this->derived().name_overrides,
      this->derived().aliases_by_name,
      this->derived().validate_fields,
      this->derived().finalize,
      this->derived().keep_nulls,
      compat::invoke(std::forward<F>(f), this->derived().defaults_by_name));
  }

  /** (QoL) Functional update of .defaults_by_name; other members are moved. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, DefaultsByName &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FilterFields, FilterFields &&>::value
      && std::is_constructible<AliasesByName, AliasesByName &&>::value
      && std::is_constructible<ValidateFields, ValidateFields &&>::value
      && std::is_constructible<Finalize, Finalize &&>::value
      && std::is_constructible<NameOverrides, NameOverrides &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_defaults_by_name(
    F &&f) && -> record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    compat::decay_t<Result>> {
    return make_policy(std::move(this->derived().filter_fields),
      std::move(this->derived().name_overrides),
      std::move(this->derived().aliases_by_name),
      std::move(this->derived().validate_fields),
      std::move(this->derived().finalize),
      std::move(this->derived().keep_nulls),
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().defaults_by_name)));
  }

private:
  constexpr const record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> &
    derived() const & {
    return static_cast<const record_policy_t<FilterFields,
      NameOverrides,
      AliasesByName,
      ValidateFields,
      Finalize,
      KeepNulls,
      DefaultsByName> &>(*this);
  }

  OMNI_CPP14_CONSTEXPR record_policy_t<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName> &
    derived() & {
    return static_cast<record_policy_t<FilterFields,
      NameOverrides,
      AliasesByName,
      ValidateFields,
      Finalize,
      KeepNulls,
      DefaultsByName> &>(*this);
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
struct tdm_for_range_policy {
  /** (QoL) Functional update of .keep_nulls. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, const KeepNulls &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  constexpr auto tdm_keep_nulls(F &&f) const &
    -> range_policy_t<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      compat::invoke(std::forward<F>(f), this->derived().keep_nulls),
    };
  }

  /** (QoL) Functional update consuming .keep_nulls. */
  OMNI_CONSTRAINED_TEMPLATE((typename F,
    typename Result = compat::invoke_result_t<F &&, KeepNulls &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_keep_nulls(F &&f) &&
    -> range_policy_t<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().keep_nulls)),
    };
  }

private:
  // Direct returns keep the updater bodies constexpr-compatible with C++11.
  constexpr const range_policy_t<KeepNulls> &derived() const & {
    return static_cast<const range_policy_t<KeepNulls> &>(*this);
  }

  OMNI_CPP14_CONSTEXPR range_policy_t<KeepNulls> &derived() & {
    return static_cast<range_policy_t<KeepNulls> &>(*this);
  }
};

} // namespace detail
} // namespace mapping
} // namespace omni
