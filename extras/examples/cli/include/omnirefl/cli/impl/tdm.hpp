#pragma once

#include <omnirefl/compat.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace cli {

template <typename Policy>
struct deserialize_t;
template <typename Policy>
struct render_help_t;

namespace detail {

// The provider preserves designated initialization for the public bindings.
template <template <typename> class Operation, typename Policy>
struct policy_updates {
  /** (QoL) Return a binding with policy = f(current policy). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const Policy &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  constexpr auto tdm_policy(
    F &&f) const & -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        static_cast<const Operation<Policy> &>(*this).policy),
    };
  }

  /** (QoL) Return a binding with policy = f(moved policy). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F, typename Result = compat::invoke_result_t<F &&, Policy &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_policy(
    F &&f) && -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(static_cast<Operation<Policy> &>(*this).policy)),
    };
  }
};

} // namespace detail

} // namespace cli
} // namespace omni
