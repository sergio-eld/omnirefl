#pragma once

// Functional updates precede the default objects; public owners retain
// designated initialization from C++20.
#include <omnirefl/compat.hpp>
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
  /** (QoL) Functional update of .select_policy. */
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

  /** (QoL) Functional update consuming .select_policy. */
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

template <typename RecordPolicy, typename FieldNumbers>
struct message_policy_updates {
  /** (QoL) Functional update of .record. */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename F,
      typename Result = compat::invoke_result_t<F &&, const RecordPolicy &>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FieldNumbers, const FieldNumbers &>::value))
  constexpr auto tdm_record(F &&f)
    const & -> message_policy_t<compat::decay_t<Result>, FieldNumbers> {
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
      typename Result = compat::invoke_result_t<F &&, RecordPolicy &&>),
    (std::is_constructible<compat::decay_t<Result>, Result>::value
      && std::is_constructible<FieldNumbers, FieldNumbers &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_record(
    F &&f) && -> message_policy_t<compat::decay_t<Result>, FieldNumbers> {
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
      && std::is_constructible<RecordPolicy, const RecordPolicy &>::value))
  constexpr auto tdm_field_numbers(F &&f)
    const & -> message_policy_t<RecordPolicy, compat::decay_t<Result>> {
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
      && std::is_constructible<RecordPolicy, RecordPolicy &&>::value))
  OMNI_CPP14_CONSTEXPR auto tdm_field_numbers(
    F &&f) && -> message_policy_t<RecordPolicy, compat::decay_t<Result>> {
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
  constexpr const message_policy_t<RecordPolicy, FieldNumbers> &
    derived() const & {
    return static_cast<
      const message_policy_t<RecordPolicy, FieldNumbers> &>(*this);
  }

  OMNI_CPP14_CONSTEXPR message_policy_t<RecordPolicy, FieldNumbers> &
    derived() & {
    return static_cast<message_policy_t<RecordPolicy, FieldNumbers> &>(
      *this);
  }
};

} // namespace detail
} // namespace protobuf
} // namespace omni
