#pragma once

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace cli {

namespace detail {

// The provider keeps callable bindings aggregate-initializable from C++17.
template <template <typename> class Operation, typename Policy>
struct policy_updates {
  private:
  using owner_t = Operation<Policy>;

  public:
  /** (QoL) Return a binding with a new policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_policy(
    Value &&value) const & -> Operation<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::invoke_result_t<F, const Policy &, const owner_t &>>
  constexpr auto fru_policy(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_policy(std::declval<Result>())) {
    return this->fru_policy(compat::invoke(std::move(update.function),
      static_cast<const owner_t &>(*this).policy,
      static_cast<const owner_t &>(*this)));
  }

  /** (QoL) Return a binding with a new policy, consuming the source. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_policy(
    Value &&value) && -> Operation<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::invoke_result_t<F, Policy &&, const owner_t &>>
  OMNI_CPP14_CONSTEXPR auto fru_policy(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_policy(std::declval<Result>())) {
    return std::move(*this).fru_policy(compat::invoke(
      std::move(update.function),
      std::move(static_cast<owner_t &>(*this).policy),
      static_cast<const owner_t &>(*this)));
  }
};

} // namespace detail

} // namespace cli
} // namespace omni
