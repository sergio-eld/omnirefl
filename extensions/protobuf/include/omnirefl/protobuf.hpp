// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** Protobuf wire mapping and matching proto3 schema generation.
 * No Google runtime is required. C++11 and later.
 * Guide: extras/extensions/protobuf/guide/main.cpp. */

// FIXME: [high] Diagnostics-bearing validators need a shared reporting
// contract; expected<Record, string> cannot preserve successful warnings.
// Accept expected-returning validators until that contract is available.

#include <omnirefl/protobuf/strategy.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>
#include <utility>

namespace omni {
namespace protobuf {

/** Serialize a reflected record into owned Protobuf bytes. */
template <typename StrategyFor = strategy_for_t>
struct serialize_t: detail::strategy_for_updates<serialize_t, StrategyFor> {
  using tdm_provider = detail::strategy_for_updates<serialize_t, StrategyFor>;

  // strategy_for :: type<Record> -> message_strategy
  StrategyFor strategy_for OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy_for;

  /** serialize :: Record -> expected<bytes, string>
   * Nested records use the same .strategy_for selector.
   * See \ref message_strategy_t for numbering and field selection. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value))
  auto operator()(const Record &value) const
    -> compat::expected<std::string, std::string>;

// Before C++17, aggregate bases need constructors for tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr serialize_t(): strategy_for{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<StrategyFor, Selector &&>::value))
  constexpr serialize_t(Selector &&s)
      : strategy_for(std::forward<Selector>(s)) {}
#endif
};

/** Deserialize Protobuf bytes into a value-initialized record. */
template <typename StrategyFor = strategy_for_t>
struct deserialize_t: detail::strategy_for_updates<deserialize_t, StrategyFor> {
  using tdm_provider = detail::strategy_for_updates<deserialize_t, StrategyFor>;

  // strategy_for :: type<Record> -> message_strategy
  StrategyFor strategy_for OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy_for;

  /** deserialize :: (type<Record>, bytes) -> expected<Record, string>
   * Unknown fields are skipped; last singular/map entries win. Repeated
   * values append, while occurrences of a singular embedded message merge.
   * Missing and nonassignable fields retain Record{} defaults. Nonassignable
   * fields are not validated individually. Validation checks the assembled
   * result, including defaults, after all occurrences have been merged.
   * Validators return expected<T, string-like Error> and preserve values.
   * Input is borrowed for this call; results and errors own their storage. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record>, compat::string_view bytes) const
    -> compat::expected<Record, std::string>;

// Before C++17, aggregate bases need constructors for tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr deserialize_t(): strategy_for{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<StrategyFor, Selector &&>::value))
  constexpr deserialize_t(Selector &&s)
      : strategy_for(std::forward<Selector>(s)) {}
#endif
};

/** Render the proto3 schema used by the configured wire mapping. */
template <typename StrategyFor = strategy_for_t>
struct render_proto_t:
    detail::strategy_for_updates<render_proto_t, StrategyFor> {
  using tdm_provider =
    detail::strategy_for_updates<render_proto_t, StrategyFor>;

  // strategy_for :: type<Record> -> message_strategy
  StrategyFor strategy_for OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy_for;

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
  constexpr render_proto_t(): strategy_for{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Selector),
    (std::is_constructible<StrategyFor, Selector &&>::value))
  constexpr render_proto_t(Selector &&s)
      : strategy_for(std::forward<Selector>(s)) {}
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

// TODO: [medium] Support reserved field numbers for deleted schema members.
// TODO: [medium] Define explicit custom wire representations before adding
// byte-mapping callbacks; an opaque callback cannot imply a .proto schema.
