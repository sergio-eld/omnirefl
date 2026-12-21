// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** Experimental Protobuf wire mapping and matching proto3 schema generation.
 * No Google runtime is required. C++11 and later.
 * Guide: extras/examples/protobuf/guide/main.cpp. */

// FIXME: [high] Diagnostics-bearing validators need a shared reporting
// contract; expected<Record, string> cannot preserve successful warnings.
// Accept expected-returning validators until that contract is available.

#include <omnirefl/extensions/byte_array.hpp>
#include <omnirefl/protobuf/policy.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace omni {
namespace protobuf {

/** Serialize a reflected record into owned Protobuf bytes. */
template <typename SelectPolicy = select_policy_t>
struct serialize_t final:
    detail::select_policy_updates<serialize_t, SelectPolicy> {
  using tdm_provider = detail::select_policy_updates<serialize_t, SelectPolicy>;

  // select_policy :: type<Record> -> message_policy
  SelectPolicy select_policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_select_policy;

  /** serialize :: Record -> expected<vector<uint8_t>, string>
   * Nested records use the same .select_policy selector.
   * See \ref message_policy_t for numbering and field selection. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value))
  auto operator()(const Record &value) const
    -> compat::expected<std::vector<std::uint8_t>, std::string>;

// Before C++17, aggregate bases need constructors for tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr serialize_t(): select_policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<SelectPolicy, Selector &&>::value))
  constexpr serialize_t(Selector &&s)
      : select_policy(std::forward<Selector>(s)) {}
#endif
};

/** Deserialize Protobuf bytes into a value-initialized record. */
template <typename SelectPolicy = select_policy_t>
struct deserialize_t final:
    detail::select_policy_updates<deserialize_t, SelectPolicy> {
  using tdm_provider =
    detail::select_policy_updates<deserialize_t, SelectPolicy>;

  // select_policy :: type<Record> -> message_policy
  SelectPolicy select_policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_select_policy;

  /** deserialize :: (type<Record>, byte_array_like | string_view) ->
   * expected<Record, string>
   * Unknown fields are skipped; last singular/map entries win. Repeated
   * values append, while occurrences of a singular embedded message merge.
   * Missing fields use record_policy.defaults_by_name or Record{} defaults.
   * Defaults run after merging and before validation. Nonassignable fields
   * retain their initialization and are not validated individually.
   * Validators preserve values and return expected<T, Error>, with string-like
   * errors or fn::expect::error.
   * Input is borrowed for this call; results and errors own their storage. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record>,
    compat::span<const compat::byte> bytes) const
    -> compat::expected<Record, std::string>;

  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record> type, compat::string_view bytes) const
    -> compat::expected<Record, std::string> {
    return (*this)(type,
      compat::as_bytes(compat::span<const char>{bytes.data(), bytes.size()}));
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Source),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value
      && traits::is_byte_array<Source>::value))
  auto operator()(omni::type_t<Record> type, const Source &source) const
    -> compat::expected<Record, std::string> {
    using element = compat::range_value_t<Source>;
    return (*this)(type,
      compat::as_bytes(
        compat::span<const element>{source.data(), source.size()}));
  }

// Before C++17, aggregate bases need constructors for tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr deserialize_t(): select_policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<SelectPolicy, Selector &&>::value))
  constexpr deserialize_t(Selector &&s)
      : select_policy(std::forward<Selector>(s)) {}
#endif
};

/** Render the proto3 schema used by the configured wire mapping. */
template <typename SelectPolicy = select_policy_t>
struct render_proto_t final:
    detail::select_policy_updates<render_proto_t, SelectPolicy> {
  using tdm_provider =
    detail::select_policy_updates<render_proto_t, SelectPolicy>;

  // select_policy :: type<Record> -> message_policy
  // select_policy :: type<Enum> -> enum_policy
  SelectPolicy select_policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_select_policy;

  /** render_proto :: type<Record> -> expected<string, string>
   * Uses the same selected fields and numbers as serialize/deserialize.
   * Invalid numbering or unsupported protobuf representations return errors.
   * Field validators remain runtime checks, not protobuf schema options.
   * Names must be valid protobuf identifiers without symbol/JSON-name clashes.
   */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value))
  auto operator()(omni::type_t<Record>) const
    -> compat::expected<std::string, std::string>;

// Before C++17, aggregate bases need constructors for tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr render_proto_t(): select_policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<SelectPolicy, Selector &&>::value))
  constexpr render_proto_t(Selector &&s)
      : select_policy(std::forward<Selector>(s)) {}
#endif
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr serialize_t<> serialize{};
inline constexpr deserialize_t<> deserialize{};
inline constexpr render_proto_t<> render_proto{};
#else
static constexpr const serialize_t<> &serialize =
  compat::detail::shared_state<serialize_t<>>::value;
static constexpr const deserialize_t<> &deserialize =
  compat::detail::shared_state<deserialize_t<>>::value;
static constexpr const render_proto_t<> &render_proto =
  compat::detail::shared_state<render_proto_t<>>::value;
#endif

} // namespace protobuf
} // namespace omni

#include <omnirefl/protobuf/impl.hpp>

#if defined(OMNI_TOOL_RUN)
// Compatibility wrappers expose dependencies through value_type/error_type;
// the mapper does not query wrapper record metadata.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [medium] Decide presence-aware behavior for collection initializers:
// values{1, 2} plus supplied values{3} decodes as {1, 2, 3}. Empty repeated
// fields have no presence; resetting each fragment would lose earlier input.
// TODO: [medium] Support reserved field numbers for deleted schema members.
// TODO: [medium] Define explicit custom wire representations before adding
// byte-mapping callbacks; an opaque callback cannot imply a .proto schema.
