#pragma once

// Functional updates precede the default objects; public owners retain
// designated initialization from C++20.
#include <omnirefl/compat.hpp>
#include <type_traits>
#include <utility>

namespace omni {
namespace protobuf {

template <typename RecordStrategy, typename FieldNumbers>
struct message_strategy_t;
template <typename StrategyFor>
struct serialize_t;
template <typename StrategyFor>
struct deserialize_t;
template <typename StrategyFor>
struct render_proto_t;

namespace detail {

template <template <typename> class Operation, typename StrategyFor>
struct strategy_for_updates {
  /** (QoL) Functional update of .strategy_for. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const StrategyFor &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  constexpr auto tdm_strategy_for(
    F &&f) const & -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        static_cast<const Operation<StrategyFor> &>(*this).strategy_for),
    };
  }

  /** (QoL) Functional update consuming .strategy_for. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, StrategyFor &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_strategy_for(
    F &&f) && -> Operation<compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f),
        std::move(static_cast<Operation<StrategyFor> &>(*this).strategy_for)),
    };
  }
};

template <typename RecordStrategy, typename FieldNumbers>
struct message_strategy_updates {
  /** (QoL) Functional update of .record. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const RecordStrategy &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FieldNumbers, const FieldNumbers &>::value))
  constexpr auto tdm_record(F &&f)
    const & -> message_strategy_t<compat::decay_t<Result>, FieldNumbers> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f), this->derived().record),
      this->derived().field_numbers,
    };
  }

  /** (QoL) Functional update consuming .record. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, RecordStrategy &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FieldNumbers, FieldNumbers &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_record(
    F &&f) && -> message_strategy_t<compat::decay_t<Result>, FieldNumbers> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      compat::invoke(std::forward<F>(f), std::move(this->derived().record)),
      std::move(this->derived().field_numbers),
    };
  }

  /** (QoL) Functional update of .field_numbers. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const FieldNumbers &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<RecordStrategy, const RecordStrategy &>::value))
  constexpr auto tdm_field_numbers(F &&f)
    const & -> message_strategy_t<RecordStrategy, compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      this->derived().record,
      compat::invoke(std::forward<F>(f), this->derived().field_numbers),
    };
  }

  /** (QoL) Functional update consuming .field_numbers. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, FieldNumbers &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<RecordStrategy, RecordStrategy &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_field_numbers(
    F &&f) && -> message_strategy_t<RecordStrategy, compat::decay_t<Result>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*tdm_base=*/{},
#endif
      std::move(this->derived().record),
      compat::invoke(std::forward<F>(f),
        std::move(this->derived().field_numbers)),
    };
  }

  private:
  constexpr const message_strategy_t<RecordStrategy, FieldNumbers> &
    derived() const & {
    return static_cast<
      const message_strategy_t<RecordStrategy, FieldNumbers> &>(*this);
  }

  OMNI_CPP14_CONSTEXPR message_strategy_t<RecordStrategy, FieldNumbers> &
    derived() & {
    return static_cast<message_strategy_t<RecordStrategy, FieldNumbers> &>(
      *this);
  }
};

} // namespace detail
} // namespace protobuf
} // namespace omni
