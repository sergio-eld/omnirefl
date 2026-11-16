// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** CBOR serialization for reflected records and their nested values.
 * The default decoder accepts one definite-length CBOR record map, reporting
 * failures through expected. Encoding preserves floating-point width and
 * distinguishes UTF-8 text from explicit bytes.
 *
 * Compatible with C++11 and later.
 * Guide: extras/extensions/cbor/guide/main.cpp.
 */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>

namespace omni {
namespace cbor {

/// Explicit binary data; std::string maps to UTF-8 text instead.
struct bytes {
  std::string value;
};

namespace core {

/**
 * Encode records as maps keyed by field name. Supports arithmetic, enum values,
 * UTF-8 strings, explicit bytes, optional values, nested records, vectors and
 * maps. Proof of concept: definite-length items, no semantic tags or custom
 * mappings. Floating-point output preserves the C++ width; it is not canonical
 * CBOR.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Value), (std::is_class<Value>::value))
auto serialize(const Value &value)
  -> compat::expected<std::string, std::string>;

/** Decode one CBOR record, rejecting trailing data and invalid UTF-8. Omitted
 * fields retain Value{} defaults, duplicate keys keep the last value, and
 * unknown record fields are skipped. Containers and nesting are checked before
 * reading. Input is borrowed for this call; returned values and errors own
 * their storage.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Value),
  (std::is_class<Value>::value && !std::is_const<Value>::value
    && std::is_default_constructible<Value>::value))
auto deserialize(omni::type_t<Value> type, compat::string_view source)
  -> compat::expected<Value, std::string>;

} // namespace core

/** (QoL) Default CBOR encoder callable for higher-order composition.
 * Unlike the core function template, this object can be passed directly to
 * generic algorithms without a forwarding lambda. */
struct serialize_t {
  template <typename Value>
  auto operator()(const Value &value) const
    -> decltype(core::serialize(value)) {
    return core::serialize(value);
  }
};

constexpr serialize_t serialize{};

/** (QoL) Default CBOR decoder callable for higher-order composition.
 * A type tag selects the destination record. This object can be bound or passed
 * to generic algorithms without naming a function-template specialization. */
struct deserialize_t {
  template <typename Value>
  auto operator()(omni::type_t<Value> type, compat::string_view source) const
    -> decltype(core::deserialize(type, source)) {
    return core::deserialize(type, source);
  }
};

constexpr deserialize_t deserialize{};

} // namespace cbor
} // namespace omni

#include <omnirefl/cbor/impl.hpp>

#if defined(OMNI_TOOL_RUN)
// TU-wide: compatibility wrappers expose value_type/error_type dependencies;
// the mapper does not use their own record metadata.
// Ad hoc: int supplies template arguments because requests currently take
// types. Primary-template matching also skips every other specialization.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [high] Define separate decode/encode customization points and their
// diagnostics/state contracts before exposing custom type mappings.
// TODO: [medium] Consider configurable missing, duplicate, and unknown-key
// policies instead of the proof of concept's fixed mapping behavior.
