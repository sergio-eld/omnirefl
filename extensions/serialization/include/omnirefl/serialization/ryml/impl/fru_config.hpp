#pragma once

/** Functional record update providers; owners remain aggregates from
 * C++17 onward. Definitions precede the public default objects. */

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace ryml {

template <typename TransformDiagnostics>
struct config_t;

namespace detail {

template <typename TransformDiagnostics>
struct fru_for_config {
  private:
  using owner_t = config_t<TransformDiagnostics>;

  public:
  /** (QoL) Replace or transform .transform_diagnostics, preserving the source.
   */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_transform_diagnostics(
    Value &&value) const & -> config_t<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      this->derived().error_policy,
      /*transform_diagnostics=*/
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const TransformDiagnostics &, const owner_t &>>
  constexpr auto fru_transform_diagnostics(omni::fn::over_t<F> update) const
    & -> decltype(this->fru_transform_diagnostics(std::declval<Result>())) {
    return this->fru_transform_diagnostics(compat::invoke(
      std::move(update.function),
      this->derived().transform_diagnostics,
      this->derived()));
  }

  /** Update `.transform_diagnostics`, consuming this configuration. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && (std::is_move_constructible<Value>::value
        || std::is_copy_constructible<Value>::value)))
  // C++11 constexpr member functions are implicitly const, preventing moves.
  OMNI_CPP14_CONSTEXPR auto fru_transform_diagnostics(
    Value value) && -> config_t<Value> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      std::move(this->derived().error_policy),
      /*transform_diagnostics=*/
      std::move_if_noexcept(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, TransformDiagnostics &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_transform_diagnostics(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_transform_diagnostics(std::declval<Result>())) {
    return std::move(*this).fru_transform_diagnostics(compat::invoke(
      std::move(update.function),
      std::move(this->derived().transform_diagnostics),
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
