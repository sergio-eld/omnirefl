#pragma once

// Functional updates precede the default objects; public owners retain
// designated initialization from C++20.
#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>
#include <type_traits>
#include <utility>

namespace omni {
namespace protobuf {

template <typename RecordPolicy, typename FieldNumbers>
struct message_policy_t;
template <typename SelectPolicy>
struct serialize_t;
template <typename SelectPolicy>
struct deserialize_t;
template <typename SelectPolicy>
struct render_proto_t;

namespace detail {

template <template <typename> class Operation, typename SelectPolicy>
struct select_policy_updates {
  private:
  using owner_t = Operation<SelectPolicy>;

  public:
  /** (QoL) Functional update of .select_policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_select_policy(
    Value &&value) const & -> Operation<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const SelectPolicy &, const owner_t &>>>
  constexpr auto fru_select_policy(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_select_policy(std::declval<Result>())) {
    return this->fru_select_policy(Result(compat::invoke(
      std::move(update.function),
      static_cast<const owner_t &>(*this).select_policy,
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update consuming .select_policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_select_policy(
    Value &&value) && -> Operation<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, SelectPolicy &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_select_policy(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_select_policy(std::declval<Result>())) {
    return std::move(*this).fru_select_policy(Result(compat::invoke(
      std::move(update.function),
      std::move(static_cast<owner_t &>(*this).select_policy),
      static_cast<const owner_t &>(*this))));
  }
};

template <typename RecordPolicy, typename FieldNumbers>
struct message_policy_updates {
  private:
  using owner_t = message_policy_t<RecordPolicy, FieldNumbers>;

  public:
  /** (QoL) Functional update of .record. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FieldNumbers, const FieldNumbers &>::value))
  constexpr auto fru_record(Value &&value)
    const & -> message_policy_t<compat::decay_t<Value>, FieldNumbers> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::forward<Value>(value),
      this->derived().field_numbers,
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const RecordPolicy &, const owner_t &>>>
  constexpr auto fru_record(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_record(std::declval<Result>())) {
    return this->fru_record(Result(compat::invoke(std::move(update.function),
      this->derived().record,
      this->derived())));
  }

  /** (QoL) Functional update consuming .record. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<FieldNumbers, FieldNumbers &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_record(Value &&value)
    && -> message_policy_t<compat::decay_t<Value>, FieldNumbers> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::forward<Value>(value),
      std::move(this->derived().field_numbers),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, RecordPolicy &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_record(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_record(std::declval<Result>())) {
    return std::move(*this).fru_record(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().record),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .field_numbers. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<RecordPolicy, const RecordPolicy &>::value))
  constexpr auto fru_field_numbers(Value &&value)
    const & -> message_policy_t<RecordPolicy, compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      this->derived().record,
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const FieldNumbers &, const owner_t &>>>
  constexpr auto fru_field_numbers(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_field_numbers(std::declval<Result>())) {
    return this->fru_field_numbers(Result(compat::invoke(
      std::move(update.function),
      this->derived().field_numbers,
      this->derived())));
  }

  /** (QoL) Functional update consuming .field_numbers. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_constructible<RecordPolicy, RecordPolicy &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_field_numbers(Value &&value)
    && -> message_policy_t<RecordPolicy, compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
#endif
      std::move(this->derived().record),
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, FieldNumbers &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_field_numbers(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_field_numbers(std::declval<Result>())) {
    return std::move(*this).fru_field_numbers(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().field_numbers),
      static_cast<const owner_t &>(*this))));
  }

  private:
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

} // namespace detail
} // namespace protobuf
} // namespace omni
