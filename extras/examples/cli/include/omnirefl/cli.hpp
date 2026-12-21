// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** Experimental Unix-style command-line mapping for flat C++ records.
 * Names, field types, and declaration comments supply options, conversion,
 * and help. C++11 and later. Guide: extras/examples/cli/guide/main.cpp. */

// FIXME: [high] Diagnostics-bearing validators need a shared reporting
// contract; expected<Record, string> cannot retain successful warnings.

#include <omnirefl/cli/impl/tdm.hpp>
#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>
#include <utility>

namespace omni {
namespace cli {

/** Read command-line arguments into a flat record. */
template <typename Policy = mapping::record_policy_t<>>
struct deserialize_t final: detail::policy_updates<deserialize_t, Policy> {
  using tdm_provider = detail::policy_updates<deserialize_t, Policy>;

  Policy policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_policy;

  /** deserialize :: (type<Record>, argc, argv) -> expected<Record, string>
   * argc/argv follow C main: argv[0] is the program name. Input is borrowed
   * during this call; returned records and diagnostic strings own storage.
   * Selected fields must be writable and support the built-in conversions.
   *
   * By default, canonical names replace C++ underscores with hyphens. Unique
   * initials supply short names. Overrides and aliases are literal long-option
   * spellings without leading --. -h/--help remain reserved. Literal long
   * names are tried before synthesized --no- negation of Boolean flags.
   *
   * Required scalars accept declaration-order positionals; a trailing vector
   * collects remaining positionals. Vectors append repeated values; later
   * scalars and duplicate map keys replace prior values. Omitted optional and
   * defaulted fields retain initialized state unless defaults_by_name supplies
   * a replacement. -- ends option recognition.
   *
   * Conversion failures stop parsing. Shared value-preserving field validators
   * and finalizers check the completed record and return expected<T, Error>
   * with string-like errors or fn::expect::error. Failure returns one error
   * without a partial value.
   * A standalone help request can use render_help for a successful exit. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record>, int argc, const char *const *argv) const
    -> compat::expected<Record, std::string>;

  static_assert(mapping::is_record_policy<Policy>::value,
    "CLI bindings require mapping::record_policy_t");

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr deserialize_t(): policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Config),
    (std::is_constructible<Policy, Config &&>::value))
  constexpr deserialize_t(Config &&s): policy(std::forward<Config>(s)) {}
#endif
};

/** Render canonical option names and declaration comments as help text. */
template <typename Policy = mapping::record_policy_t<>>
struct render_help_t final: detail::policy_updates<render_help_t, Policy> {
  using tdm_provider = detail::policy_updates<render_help_t, Policy>;

  Policy policy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_policy;

  /** render_help :: type<Record> -> expected<string, string>
   * Uses the same selected option layout and alias checks as deserialize.
   * Help shows canonical names only; aliases do not create additional options,
   * short names, or positional slots. Validators and finalizers are not run.
   * Invalid spellings return configuration errors. Default producers are
   * never invoked by help. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record>) const
    -> compat::expected<std::string, std::string>;

  static_assert(mapping::is_record_policy<Policy>::value,
    "CLI bindings require mapping::record_policy_t");

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr render_help_t(): policy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Config),
    (std::is_constructible<Policy, Config &&>::value))
  constexpr render_help_t(Config &&s): policy(std::forward<Config>(s)) {}
#endif
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr deserialize_t<> deserialize{};
inline constexpr render_help_t<> render_help{};
#else
static constexpr const deserialize_t<> &deserialize =
  compat::detail::shared_state<deserialize_t<>>::value;
static constexpr const render_help_t<> &render_help =
  compat::detail::shared_state<render_help_t<>>::value;
#endif

} // namespace cli
} // namespace omni

#include <omnirefl/cli/impl.hpp>

#if defined(OMNI_TOOL_RUN)
// Compatibility wrappers expose value_type/error_type dependencies without
// requiring their own record metadata.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [high] Define per-type scalar conversion customization before exposing
// it; keep default conversion available as a non-recursive implementation.
// TODO: Define a structured result for successful help handling at arbitrary
// argument positions; applications can handle standalone help before mapping.
