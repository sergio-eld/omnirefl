// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** CBOR mapping for reflected records and their nested values.
 * Definite-length items, UTF-8 text, and explicit binary values; no CBOR
 * library dependency. C++11 and later.
 * Guide: extras/extensions/cbor/guide/main.cpp. */

// FIXME: [high] Diagnostics-bearing validators need a shared reporting
// contract; expected<Record, string> cannot retain successful warnings.

#include <omnirefl/extensions/mapping_strategy.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>
#include <utility>

namespace omni {
namespace cbor {

/// Explicit binary data; std::string maps to UTF-8 text instead.
struct bytes {
  std::string value;
};

/** Select the shared default record strategy for each record type.
 * strategy_for :: type<Record> -> mapping::record_strategy */
struct strategy_for_t {
  template <typename Record>
  constexpr mapping::record_strategy_t<> operator()(
    omni::type_t<Record>) const {
    return {};
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr strategy_for_t strategy_for{};
#else
static constexpr const strategy_for_t &strategy_for =
  compat::detail::shared_state<strategy_for_t>::value;
#endif

template <typename StrategyFor>
struct serialize_t;
template <typename StrategyFor>
struct deserialize_t;

namespace detail {

// The provider keeps callable bindings aggregate-initializable from C++17.
template <template <typename> class Operation, typename StrategyFor>
struct strategy_for_updates {
  /** (QoL) Return a binding with strategy_for = f(current selector). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const StrategyFor &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  constexpr auto tdm_strategy_for(
    F &&f) const & -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        static_cast<const Operation<StrategyFor> &>(*this).strategy_for),
    };
  }

  /** (QoL) Return a binding with strategy_for = f(moved selector). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, StrategyFor &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_strategy_for(
    F &&f) && -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(static_cast<Operation<StrategyFor> &>(*this).strategy_for)),
    };
  }
};

} // namespace detail

/** Encode reflected records as maps with canonical C++ field names. */
template <typename StrategyFor = strategy_for_t>
struct serialize_t: detail::strategy_for_updates<serialize_t, StrategyFor> {
  using tdm_provider = detail::strategy_for_updates<serialize_t, StrategyFor>;

  // strategy_for :: type<Record> -> mapping::record_strategy
  StrategyFor strategy_for OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy_for;

  /** serialize :: Record -> expected<bytes, string>
   * The selector supplies field filtering for root and nested records.
   * Scalars, enum integers, UTF-8 text, cbor::bytes, optional values, vectors,
   * maps, and nested records are supported. Floating-point output preserves
   * the C++ width; it is not canonical CBOR. Validators do not run on output.
   * Results own their storage; borrowed strategy names must outlive the call.
   */
  OMNI_CONSTRAINED_TEMPLATE((typename Value), (std::is_class<Value>::value))
  auto operator()(const Value &value) const
    -> compat::expected<std::string, std::string>;

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr serialize_t(): strategy_for{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<StrategyFor, Selector &&>::value))
  constexpr serialize_t(Selector &&s)
      : strategy_for(std::forward<Selector>(s)) {}
#endif
};

/** Decode one complete CBOR record using shared mapping strategies. */
template <typename StrategyFor = strategy_for_t>
struct deserialize_t: detail::strategy_for_updates<deserialize_t, StrategyFor> {
  using tdm_provider = detail::strategy_for_updates<deserialize_t, StrategyFor>;

  // strategy_for :: type<Record> -> mapping::record_strategy
  StrategyFor strategy_for OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy_for;

  /** deserialize :: (type<Record>, bytes) -> expected<Record, string>
   * Selected writable field types must support value initialization.
   * Missing fields retain Record{} defaults. Present nested maps decode as
   * fresh nested values. Identical duplicate keys keep the last value;
   * distinct spellings resolving to the same field report an alias conflict.
   * Unknown and filtered fields are skipped. Nonassignable fields retain
   * defaults and are excluded from individual validation.
   *
   * Structural/type decoding errors fail immediately. Shared field validators
   * and record finalizers check surviving values after the complete root has
   * decoded. They preserve values and return expected<T, string-like Error>.
   * Input is borrowed only during the call; results and errors own storage.
   * Only definite-length items are mapped; semantic tags are unsupported. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (std::is_class<Value>::value && !std::is_const<Value>::value
      && std::is_default_constructible<Value>::value))
  auto operator()(omni::type_t<Value>, compat::string_view source) const
    -> compat::expected<Value, std::string>;

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr deserialize_t(): strategy_for{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<StrategyFor, Selector &&>::value))
  constexpr deserialize_t(Selector &&s)
      : strategy_for(std::forward<Selector>(s)) {}
#endif
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr serialize_t<> serialize{};
inline constexpr deserialize_t<> deserialize{};
#else
static constexpr const serialize_t<> &serialize =
  compat::detail::shared_state<serialize_t<>>::value;
static constexpr const deserialize_t<> &deserialize =
  compat::detail::shared_state<deserialize_t<>>::value;
#endif

} // namespace cbor
} // namespace omni

#include <omnirefl/cbor/impl.hpp>

#if defined(OMNI_TOOL_RUN)
// Compatibility wrappers expose value_type/error_type dependencies; mapping
// does not query their own record metadata.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [medium] Define an explicit wire representation contract before
// exposing custom type mappings, semantic tags, or indefinite-length output.
