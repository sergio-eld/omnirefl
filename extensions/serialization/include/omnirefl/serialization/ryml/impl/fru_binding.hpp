#pragma once

/** Functional record update providers; owners remain aggregates from
 * C++17 onward. Definitions precede the public default objects. */

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

// RapidYAML: third-party JSON/YAML backend.
#include <ryml.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace ryml {

struct serialize_config_t;

template <typename Config, typename SelectMapping>
struct map_by_schema_t;

template <typename Config, typename SelectMapping>
struct deserialize_t;

template <typename SelectMapping>
struct as_owning_tree_t;

template <typename SelectMapping>
struct as_ref_tree_t;

template <typename SelectMapping>
struct serialize_t;

namespace detail {

template <typename Config, typename SelectMapping>
struct fru_for_map_by_schema {
  private:
  using owner_t = map_by_schema_t<Config, SelectMapping>;

  public:
  /** (QoL) Replace or transform .config, preserving the source. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_copy_constructible<SelectMapping>::value))
  constexpr auto fru_config(Value &&value)
    const & -> map_by_schema_t<compat::decay_t<Value &&>, SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/
      std::forward<Value>(value),
      /*select_mapping=*/this->derived().select_mapping,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const Config &, const owner_t &>>
  constexpr auto fru_config(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_config(std::declval<Result>())) {
    return this->fru_config(compat::invoke(std::move(update.function),
      this->derived().config,
      this->derived()));
  }

  /** (QoL) Update data member `.config`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_move_constructible<SelectMapping>::value))
  // C++11 constexpr member functions are implicitly const, preventing moves.
  OMNI_CPP14_CONSTEXPR auto fru_config(Value &&value)
    && -> map_by_schema_t<compat::decay_t<Value>, SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/
      std::forward<Value>(value),
      /*select_mapping=*/std::move(this->derived().select_mapping),
    };
  }

  template <typename F,
    typename Result = compat::invoke_result_t<F, Config &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_config(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_config(std::declval<Result>())) {
    return std::move(*this).fru_config(compat::invoke(
      std::move(update.function),
      std::move(this->derived().config),
      static_cast<const owner_t &>(*this)));
  }

  /** (QoL) Replace or transform .select_mapping, preserving the source. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_copy_constructible<Config>::value))
  constexpr auto fru_select_mapping(Value &&value)
    const & -> map_by_schema_t<Config, compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/this->derived().config,
      /*select_mapping=*/
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const SelectMapping &, const owner_t &>>
  constexpr auto fru_select_mapping(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_select_mapping(std::declval<Result>())) {
    return this->fru_select_mapping(compat::invoke(std::move(update.function),
      this->derived().select_mapping,
      this->derived()));
  }

  /** (QoL) Update `.select_mapping`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_move_constructible<Value>::value
      && std::is_move_constructible<Config>::value))
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    Value value) && -> map_by_schema_t<Config, Value> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/std::move(this->derived().config),
      /*select_mapping=*/
      std::move(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, SelectMapping &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_select_mapping(std::declval<Result>())) {
    return std::move(*this).fru_select_mapping(compat::invoke(
      std::move(update.function),
      std::move(this->derived().select_mapping),
      static_cast<const owner_t &>(*this)));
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

template <typename Config, typename SelectMapping>
struct fru_for_deserialize {
  private:
  using owner_t = deserialize_t<Config, SelectMapping>;

  public:
  /** (QoL) Replace or transform .config, preserving the source. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_copy_constructible<SelectMapping>::value))
  constexpr auto fru_config(Value &&value)
    const & -> deserialize_t<compat::decay_t<Value &&>, SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/
      std::forward<Value>(value),
      /*select_mapping=*/this->derived().select_mapping,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const Config &, const owner_t &>>
  constexpr auto fru_config(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_config(std::declval<Result>())) {
    return this->fru_config(compat::invoke(std::move(update.function),
      this->derived().config,
      this->derived()));
  }

  /** (QoL) Update data member `.config`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_move_constructible<SelectMapping>::value))
  // C++11 constexpr member functions are implicitly const, preventing moves.
  OMNI_CPP14_CONSTEXPR auto fru_config(
    Value &&value) && -> deserialize_t<compat::decay_t<Value>, SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/
      std::forward<Value>(value),
      /*select_mapping=*/std::move(this->derived().select_mapping),
    };
  }

  template <typename F,
    typename Result = compat::invoke_result_t<F, Config &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_config(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_config(std::declval<Result>())) {
    return std::move(*this).fru_config(compat::invoke(
      std::move(update.function),
      std::move(this->derived().config),
      static_cast<const owner_t &>(*this)));
  }

  /** (QoL) Replace or transform .select_mapping, preserving the source. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_copy_constructible<Config>::value))
  constexpr auto fru_select_mapping(
    Value &&value) const & -> deserialize_t<Config, compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/this->derived().config,
      /*select_mapping=*/
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const SelectMapping &, const owner_t &>>
  constexpr auto fru_select_mapping(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_select_mapping(std::declval<Result>())) {
    return this->fru_select_mapping(compat::invoke(std::move(update.function),
      this->derived().select_mapping,
      this->derived()));
  }

  /** (QoL) Update `.select_mapping`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_move_constructible<Value>::value
      && std::is_move_constructible<Config>::value))
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    Value value) && -> deserialize_t<Config, Value> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*config=*/std::move(this->derived().config),
      /*select_mapping=*/
      std::move(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, SelectMapping &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_select_mapping(std::declval<Result>())) {
    return std::move(*this).fru_select_mapping(compat::invoke(
      std::move(update.function),
      std::move(this->derived().select_mapping),
      static_cast<const owner_t &>(*this)));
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

template <typename SelectMapping>
struct fru_for_as_owning_tree {
  private:
  using owner_t = as_owning_tree_t<SelectMapping>;

  public:
  /// (QoL) Update `.select_mapping` in one expression.
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_select_mapping(
    Value &&value) const & -> as_owning_tree_t<compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/
      std::forward<Value>(value),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const SelectMapping &, const owner_t &>>
  constexpr auto fru_select_mapping(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_select_mapping(std::declval<Result>())) {
    return this->fru_select_mapping(compat::invoke(std::move(update.function),
      this->derived().select_mapping,
      this->derived()));
  }

  /** (QoL) Update `.select_mapping`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    Value &&value) && -> as_owning_tree_t<compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/
      std::forward<Value>(value),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, SelectMapping &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_select_mapping(std::declval<Result>())) {
    return std::move(*this).fru_select_mapping(compat::invoke(
      std::move(update.function),
      std::move(this->derived().select_mapping),
      static_cast<const owner_t &>(*this)));
  }

  /** (QoL) Functional update of the shared serialization policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<serialize_config_t, Value &&>::value
      && std::is_copy_constructible<SelectMapping>::value))
  constexpr auto fru_config(
    Value &&value) const & -> as_owning_tree_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/this->derived().select_mapping,
      /*config=*/
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const serialize_config_t &, const owner_t &>>
  constexpr auto fru_config(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_config(std::declval<Result>())) {
    return this->fru_config(compat::invoke(std::move(update.function),
      this->derived().config,
      this->derived()));
  }

  /** (QoL) Functional update of the shared serialization policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<serialize_config_t, Value &&>::value
      && std::is_move_constructible<SelectMapping>::value))
  OMNI_CPP14_CONSTEXPR auto fru_config(
    Value value) && -> as_owning_tree_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/std::move(this->derived().select_mapping),
      /*config=*/
      std::move(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, serialize_config_t &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_config(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_config(std::declval<Result>())) {
    return std::move(*this).fru_config(compat::invoke(
      std::move(update.function),
      std::move(this->derived().config),
      static_cast<const owner_t &>(*this)));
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

template <typename SelectMapping>
struct fru_for_as_ref_tree {
  private:
  using owner_t = as_ref_tree_t<SelectMapping>;

  public:
  /// (QoL) Update `.select_mapping` in one expression.
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_select_mapping(
    Value &&value) const & -> as_ref_tree_t<compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/
      std::forward<Value>(value),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const SelectMapping &, const owner_t &>>
  constexpr auto fru_select_mapping(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_select_mapping(std::declval<Result>())) {
    return this->fru_select_mapping(compat::invoke(std::move(update.function),
      this->derived().select_mapping,
      this->derived()));
  }

  /** (QoL) Update `.select_mapping`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    Value &&value) && -> as_ref_tree_t<compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/
      std::forward<Value>(value),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, SelectMapping &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_select_mapping(std::declval<Result>())) {
    return std::move(*this).fru_select_mapping(compat::invoke(
      std::move(update.function),
      std::move(this->derived().select_mapping),
      static_cast<const owner_t &>(*this)));
  }

  /** (QoL) Functional update of the shared serialization policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<serialize_config_t, Value &&>::value
      && std::is_copy_constructible<SelectMapping>::value))
  constexpr auto fru_config(
    Value &&value) const & -> as_ref_tree_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/this->derived().select_mapping,
      /*config=*/
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const serialize_config_t &, const owner_t &>>
  constexpr auto fru_config(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_config(std::declval<Result>())) {
    return this->fru_config(compat::invoke(std::move(update.function),
      this->derived().config,
      this->derived()));
  }

  /** (QoL) Functional update of the shared serialization policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<serialize_config_t, Value &&>::value
      && std::is_move_constructible<SelectMapping>::value))
  OMNI_CPP14_CONSTEXPR auto fru_config(
    Value value) && -> as_ref_tree_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*select_mapping=*/std::move(this->derived().select_mapping),
      /*config=*/
      std::move(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, serialize_config_t &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_config(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_config(std::declval<Result>())) {
    return std::move(*this).fru_config(compat::invoke(
      std::move(update.function),
      std::move(this->derived().config),
      static_cast<const owner_t &>(*this)));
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

template <typename SelectMapping>
struct fru_for_serialize {
  private:
  using owner_t = serialize_t<SelectMapping>;

  public:
  /** (QoL) Replace or transform .format, preserving the source. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_convertible<Value &&, ::ryml::EmitType_e>::value
      && std::is_copy_constructible<SelectMapping>::value))
  constexpr auto fru_format(
    Value &&value) const & -> serialize_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*format=*/
      std::forward<Value>(value),
      /*select_mapping=*/this->derived().select_mapping,
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const ::ryml::EmitType_e &, const owner_t &>>
  constexpr auto fru_format(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_format(std::declval<Result>())) {
    return this->fru_format(compat::invoke(std::move(update.function),
      this->derived().format,
      this->derived()));
  }

  /** (QoL) Update `.format`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_convertible<Value &&, ::ryml::EmitType_e>::value
      && std::is_constructible<SelectMapping, SelectMapping &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_format(
    Value &&value) && -> serialize_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*format=*/
      std::forward<Value>(value),
      /*select_mapping=*/std::move(this->derived().select_mapping),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, ::ryml::EmitType_e &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_format(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_format(std::declval<Result>())) {
    return std::move(*this).fru_format(compat::invoke(
      std::move(update.function),
      std::move(this->derived().format),
      static_cast<const owner_t &>(*this)));
  }

  /// (QoL) Update `.select_mapping` in one expression.
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_select_mapping(
    Value &&value) const & -> serialize_t<compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*format=*/this->derived().format,
      /*select_mapping=*/
      std::forward<Value>(value),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const SelectMapping &, const owner_t &>>
  constexpr auto fru_select_mapping(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_select_mapping(std::declval<Result>())) {
    return this->fru_select_mapping(compat::invoke(std::move(update.function),
      this->derived().select_mapping,
      this->derived()));
  }

  /** (QoL) Update `.select_mapping`, consuming this binding. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    Value &&value) && -> serialize_t<compat::decay_t<Value &&>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*format=*/this->derived().format,
      /*select_mapping=*/
      std::forward<Value>(value),
      /*config=*/this->derived().config,
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, SelectMapping &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_select_mapping(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_select_mapping(std::declval<Result>())) {
    return std::move(*this).fru_select_mapping(compat::invoke(
      std::move(update.function),
      std::move(this->derived().select_mapping),
      static_cast<const owner_t &>(*this)));
  }

  /** (QoL) Functional update of the shared serialization policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<serialize_config_t, Value &&>::value
      && std::is_copy_constructible<SelectMapping>::value))
  constexpr auto fru_config(
    Value &&value) const & -> serialize_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*format=*/this->derived().format,
      /*select_mapping=*/this->derived().select_mapping,
      /*config=*/
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const serialize_config_t &, const owner_t &>>
  constexpr auto fru_config(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_config(std::declval<Result>())) {
    return this->fru_config(compat::invoke(std::move(update.function),
      this->derived().config,
      this->derived()));
  }

  /** (QoL) Functional update of the shared serialization policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<serialize_config_t, Value &&>::value
      && std::is_move_constructible<SelectMapping>::value))
  OMNI_CPP14_CONSTEXPR auto fru_config(
    Value value) && -> serialize_t<SelectMapping> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*format=*/this->derived().format,
      /*select_mapping=*/std::move(this->derived().select_mapping),
      /*config=*/
      std::move(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, serialize_config_t &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_config(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_config(std::declval<Result>())) {
    return std::move(*this).fru_config(compat::invoke(
      std::move(update.function),
      std::move(this->derived().config),
      static_cast<const owner_t &>(*this)));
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
} // namespace ryml
} // namespace omni
