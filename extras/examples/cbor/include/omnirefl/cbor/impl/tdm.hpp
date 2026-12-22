#pragma once

#include <omnirefl/compat.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace cbor {

template <typename SelectPolicy>
struct serialize_t;
template <typename SelectPolicy>
struct deserialize_t;

namespace detail {

// The provider keeps callable bindings aggregate-initializable from C++17.
template <template <typename> class Operation, typename SelectPolicy>
struct select_policy_updates {
  /** (QoL) Return a binding with select_policy = f(current selector). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const SelectPolicy &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  constexpr auto tdm_select_policy(
    F &&f) const & -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        static_cast<const Operation<SelectPolicy> &>(*this).select_policy),
    };
  }

  /** (QoL) Return a binding with select_policy = f(moved selector). */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, SelectPolicy &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_select_policy(
    F &&f) && -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(static_cast<Operation<SelectPolicy> &>(*this).select_policy)),
    };
  }
};

} // namespace detail

} // namespace cbor
} // namespace omni
