// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** Unix-style command-line mapping for flat C++ records.
 * Names, field types, and declaration comments supply options, conversion,
 * and help. C++11 and later. Guide: extras/extensions/cli/guide/main.cpp. */

// FIXME: [high] Diagnostics-bearing validators need a shared reporting
// contract; expected<Record, string> cannot retain successful warnings.

#include <omnirefl/extensions/mapping_strategy.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <type_traits>
#include <utility>

namespace omni {
namespace cli {

template <typename Strategy>
struct deserialize_t;
template <typename Strategy>
struct render_help_t;

namespace detail {

// The provider preserves designated initialization for the public bindings.
template <template <typename> class Operation, typename Strategy>
struct strategy_updates {
  /** (QoL) Return a binding with strategy = f(current strategy). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const Strategy &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  constexpr auto tdm_strategy(
    F &&f) const & -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        static_cast<const Operation<Strategy> &>(*this).strategy),
    };
  }

  /** (QoL) Return a binding with strategy = f(moved strategy). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F, typename Result = compat::invoke_result_t<F &&, Strategy &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_strategy(
    F &&f) && -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(static_cast<Operation<Strategy> &>(*this).strategy)),
    };
  }
};

} // namespace detail

/** Read command-line arguments into a flat record. */
template <typename Strategy = mapping::record_strategy_t<>>
struct deserialize_t: detail::strategy_updates<deserialize_t, Strategy> {
  using tdm_provider = detail::strategy_updates<deserialize_t, Strategy>;

  static_assert(mapping::is_record_strategy<Strategy>::value,
    "CLI bindings require mapping::record_strategy_t");

  Strategy strategy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy;

  /** deserialize :: (type<Record>, argc, argv) -> expected<Record, string>
   * argc/argv follow C main: argv[0] is the program name. Input is borrowed
   * during this call; returned records and diagnostic strings own storage.
   * Selected fields must be writable and support the built-in conversions.
   *
   * Canonical names replace C++ underscores with hyphens; unique initial
   * letters supply short names. Explicit aliases are literal long-option
   * spellings without leading --. -h/--help remain reserved. Literal long
   * names are tried before synthesized --no- negation of Boolean flags.
   *
   * Required scalars accept declaration-order positionals; a trailing vector
   * collects remaining positionals. Vectors append repeated values; later
   * scalars and duplicate map keys replace prior values. Omitted optional and
   * defaulted fields retain initialized state. -- ends option recognition.
   *
   * Conversion failures stop parsing. Shared value-preserving field validators
   * and finalizers check the completed record and return expected<T, Error>
   * with string-like errors. Failure returns one error without a partial value.
   * A standalone help request can use render_help for a successful exit. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record>, int argc, const char *const *argv) const
    -> compat::expected<Record, std::string>;

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr deserialize_t(): strategy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Config),
    (std::is_constructible<Strategy, Config &&>::value))
  constexpr deserialize_t(Config &&s): strategy(std::forward<Config>(s)) {}
#endif
};

/** Render canonical option names and declaration comments as help text. */
template <typename Strategy = mapping::record_strategy_t<>>
struct render_help_t: detail::strategy_updates<render_help_t, Strategy> {
  using tdm_provider = detail::strategy_updates<render_help_t, Strategy>;

  static_assert(mapping::is_record_strategy<Strategy>::value,
    "CLI bindings require mapping::record_strategy_t");

  Strategy strategy OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_strategy;

  /** render_help :: type<Record> -> expected<string, string>
   * Uses the same selected option layout and alias checks as deserialize.
   * Help shows canonical names only; aliases do not create additional options,
   * short names, or positional slots. Validators and finalizers are not run.
   * Invalid enumerable spelling tables return configuration errors. Opaque
   * alias resolvers retain responsibility for their accepted spellings. */
  OMNI_CONSTRAINED_TEMPLATE((typename Record),
    (std::is_class<Record>::value && !std::is_const<Record>::value
      && std::is_default_constructible<Record>::value))
  auto operator()(omni::type_t<Record>) const
    -> compat::expected<std::string, std::string>;

// Before C++17, aggregate bases need constructors for functional updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr render_help_t(): strategy{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Config),
    (std::is_constructible<Strategy, Config &&>::value))
  constexpr render_help_t(Config &&s): strategy(std::forward<Config>(s)) {}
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
