// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** Experimental CBOR mapping for reflected records and their nested values.
 * Definite-length items, UTF-8 text, and explicit binary values; no CBOR
 * library dependency. C++11 and later.
 * Guide: extras/examples/cbor/guide/main.cpp. */

// FIXME: [high] Diagnostics-bearing validators need a shared reporting
// contract; expected<Record, string> cannot retain successful warnings.

#include <omnirefl/cbor/impl/tdm.hpp>
#include <omnirefl/extensions/mapping_policy.hpp>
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

/** Select the shared default record policy for each record type.
 * select_policy :: type<Record> -> mapping::record_policy */
struct select_policy_t final {
  template <typename Record>
  constexpr mapping::record_policy_t<> operator()(omni::type_t<Record>) const {
    return {};
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr select_policy_t select_policy{};
#else
static constexpr const select_policy_t &select_policy =
  compat::detail::shared_state<select_policy_t>::value;
#endif

/** Encode reflected records as maps with configurable text keys. */
template <typename SelectPolicy = select_policy_t>
struct serialize_t final:
    detail::select_policy_updates<serialize_t, SelectPolicy> {
  using tdm_provider = detail::select_policy_updates<serialize_t, SelectPolicy>;

  // select_policy :: type<Record> -> mapping::record_policy
  SelectPolicy select_policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_select_policy;

  /** serialize :: Record -> expected<string, string>
   * The policy selects fields and overrides their names. Empty optional
   * fields encode as null unless keep_nulls is false.
   * Scalars, enum integers, UTF-8 text, cbor::bytes, optional values, vectors,
   * maps with integral, enum or string keys, and nested records are supported.
   * Floating-point output preserves the C++ width. Encoding is noncanonical.
   * Validators do not run on output.
   * Results own their storage; borrowed policy names must outlive the call.
   */
  OMNI_CONSTRAINED_TEMPLATE((typename Value), (std::is_class<Value>::value))
  auto operator()(const Value &value) const
    -> compat::expected<std::string, std::string>;

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr serialize_t(): select_policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<SelectPolicy, Selector &&>::value))
  constexpr serialize_t(Selector &&s)
      : select_policy(std::forward<Selector>(s)) {}
#endif
};

/** Decode one complete CBOR record using shared mapping strategies. */
template <typename SelectPolicy = select_policy_t>
struct deserialize_t final:
    detail::select_policy_updates<deserialize_t, SelectPolicy> {
  using tdm_provider =
    detail::select_policy_updates<deserialize_t, SelectPolicy>;

  // select_policy :: type<Record> -> mapping::record_policy
  SelectPolicy select_policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_select_policy;

  /** deserialize :: (type<Record>, string_view) -> expected<Record, string>
   * Selected writable field types must support value initialization.
   * Enums require metadata and a fixed underlying type.
   * Input accepts primary names and aliases. Missing fields use
   * defaults_by_name or retain Record{} defaults.
   * Present nested maps decode as fresh nested values.
   * Identical duplicate keys keep the last value.
   * Distinct spellings resolving to the same field report an alias conflict.
   * Unknown and filtered fields are skipped. Nonassignable fields retain
   * defaults and are excluded from individual validation.
   *
   * Structural/type decoding errors fail immediately. Shared field validators
   * and record finalizers check surviving values after the complete root has
   * decoded. They return expected<T, Error>, preserving values and reporting
   * fn::expect::error or string-like errors.
   * Input is borrowed only during the call; results and errors own storage.
   * Only definite-length items are mapped; semantic tags are unsupported. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (std::is_class<Value>::value && !std::is_const<Value>::value
      && std::is_default_constructible<Value>::value))
  auto operator()(omni::type_t<Value>, compat::string_view source) const
    -> compat::expected<Value, std::string>;

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr deserialize_t(): select_policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<SelectPolicy, Selector &&>::value))
  constexpr deserialize_t(Selector &&s)
      : select_policy(std::forward<Selector>(s)) {}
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
