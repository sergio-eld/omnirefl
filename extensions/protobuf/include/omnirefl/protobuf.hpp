// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** Declaration-order Protobuf mapping for reflected C++ records.
 * serialize writes wire bytes; deserialize maps wire fields into a requested
 * record. render_proto describes the same field numbering as a proto3 schema.
 * No Google runtime is required. Compatible with C++11 and later.
 * Guide: extras/extensions/protobuf/guide/main.cpp.
 */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>

namespace omni {
namespace protobuf {
namespace core {

/** Serialize accessible non-static record members into Protobuf wire bytes.
 * Field numbers follow declaration order, starting at one. Reordering fields
 * changes the wire contract. Nested records, enums, vectors, maps, and optional
 * values use the same mapping recursively. */
OMNI_CONSTRAINED_TEMPLATE((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value))
auto serialize(const Record &value)
  -> compat::expected<std::string, std::string>;

/** Deserialize Protobuf bytes into a value-initialized record.
 * Unknown fields are skipped. Later singular values win, repeated values
 * append, and repeated nested messages merge. Missing fields retain Record{}
 * defaults. Input is borrowed for this call; returned values and errors own
 * their storage. Groups and extensions are not supported.
 *
 * Mapping is guided by reflected field types: a length-delimited wire payload
 * alone cannot distinguish a string, nested message, or packed repetition. */
OMNI_CONSTRAINED_TEMPLATE((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value
    && std::is_default_constructible<Record>::value))
auto deserialize(omni::type_t<Record> record_type, compat::string_view bytes)
  -> compat::expected<Record, std::string>;

/** Render the proto3 schema used by this record's declaration-order mapping. */
OMNI_CONSTRAINED_TEMPLATE((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value))
std::string render_proto(omni::type_t<Record> record_type);

} // namespace core

// There are no bound configuration arguments, so the public entry points
// expose the core functions directly rather than adding convenience wrappers.
using core::deserialize;
using core::render_proto;
using core::serialize;

} // namespace protobuf
} // namespace omni

#include <omnirefl/protobuf/impl.hpp>

#if defined(OMNI_TOOL_RUN)
// Compatibility wrappers expose their dependencies through value_type and
// error_type; this mapper does not query their own record metadata.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [high] Provide stable explicit field IDs and reserved field numbers;
// declaration-order numbering is not suitable for evolving published schemas.
// TODO: [high] Define type-mapping customization before extending the supported
// representations. Metadata-dependent adapters belong in reflected_scope.
// TODO: Validate UTF-8 string contents and protobuf schema identifiers.
// TODO: Consider configurable nesting and input-size limits.
