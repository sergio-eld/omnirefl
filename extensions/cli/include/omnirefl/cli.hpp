// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik

#pragma once

/** Unix-style command-line mapping for flat C++ records.
 * Field names, types, and declaration comments supply option names, conversion,
 * and help text. Conventional long options, short-option groups, positional
 * arguments, and -- termination are supported.
 *
 * Compatible with C++11 and later. Guide: extras/extensions/cli/guide/main.cpp.
 */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>

namespace omni {
namespace cli {
namespace core {

/** Read command-line arguments into a default-constructible record.
 * Underscores in field names become hyphens. Unique initial letters supply
 * short aliases; -h and --help are reserved. Required scalars also accept
 * declaration-order positional values, with a trailing vector collecting the
 * remaining positionals. Vectors collect repeated values; later scalar and
 * map values replace earlier ones. Omitted optional/defaulted fields retain
 * their initialized state. Boolean flags accept --flag, --no-flag, and
 * --flag=false. Failure returns one diagnostic without a partial record.
 *
 * @details argc/argv follow the C main convention: argv[0] is the program name.
 * A standalone -h/--help request can use render_help for a successful exit.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value
    && std::is_default_constructible<Record>::value))
auto deserialize(omni::type_t<Record> record_type, int argc,
  const char *const *argv) -> compat::expected<Record, std::string>;

/** Render option names and declaration comments as command-line help text. */
OMNI_CONSTRAINED_TEMPLATE((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value
    && std::is_default_constructible<Record>::value))
std::string render_help(omni::type_t<Record> record_type);

} // namespace core

using core::deserialize;
using core::render_help;

} // namespace cli
} // namespace omni

#include <omnirefl/cli/impl.hpp>

#if defined(OMNI_TOOL_RUN)
// Compatibility wrappers expose value_type/error_type dependencies without
// requiring their own record metadata. Primary-template matching skips every
// specialization; int supplies the currently required concrete type argument.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [high] Define per-type conversion customization before exposing it.
// Preserve default scalar conversion as a direct, non-recursive operation.
// TODO: Separate tokenization from mapping through an explicit option grammar
// if runtime-only option processing or alternate record mappings require it.
// TODO: Define a structured help-request result before supporting successful
// arity-aware help handling at arbitrary argument positions.
