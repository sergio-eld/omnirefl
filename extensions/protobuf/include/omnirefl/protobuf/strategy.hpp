#pragma once

#include <omnirefl/extensions/mapping_strategy.hpp>
#include <omnirefl/protobuf/impl/tdm.hpp>

#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace protobuf {

/** Shared record properties and Protobuf field numbers.
 * Numbers default to the original accessible non-static data-member order,
 * starting at one. Filtering leaves gaps. Explicit numbers must be unique,
 * in 1..536870911, and outside 19000..19999, including filtered fields.
 * Use explicit numbers for schemas that must survive C++ member reordering.
 * Canonical C++ names identify fields; aliases do not change binary numbering.
 * Borrowed names must outlive the configured operations.
 * See \ref mapping::record_strategy_t for field filtering and validation. */
template <typename RecordStrategy = mapping::record_strategy_t<>,
  typename FieldNumbers = std::tuple<>>
struct message_strategy_t:
    detail::message_strategy_updates<RecordStrategy, FieldNumbers> {
  using tdm_provider =
    detail::message_strategy_updates<RecordStrategy, FieldNumbers>;

  static_assert(mapping::is_record_strategy<RecordStrategy>::value,
    "message_strategy_t requires mapping::record_strategy_t");

  // record :: mapping::record_strategy_t
  RecordStrategy record OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_record;

  // field_numbers :: {C++ field name: number}; omitted names retain defaults.
  FieldNumbers field_numbers OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_field_numbers;

// Before C++17, aggregate bases need constructors for constexpr tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr message_strategy_t(): record{}, field_numbers{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Numbers),
    (std::is_constructible<RecordStrategy, Record &&>::value
      && std::is_constructible<FieldNumbers, Numbers &&>::value))
  constexpr message_strategy_t(Record &&r, Numbers &&numbers)
      : record(std::forward<Record>(r))
      , field_numbers(std::forward<Numbers>(numbers)) {}
#endif
};

/** Whether T specializes message_strategy_t. */
template <typename T>
struct is_message_strategy:
    compat::bool_constant<
      traits::is_specialization_of<message_strategy_t, T>()> {};

#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
template <typename T>
constexpr bool is_message_strategy_v = is_message_strategy<T>::value;
#endif

#if defined(__cpp_concepts) && 201907L <= __cpp_concepts
template <typename T>
concept message_strategy_like = is_message_strategy<T>::value;
#endif

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr message_strategy_t<> message_strategy{};
#else
static constexpr const message_strategy_t<> &message_strategy =
  compat::detail::shared_state<message_strategy_t<>>::value;
#endif

/** Default per-record strategy selection.
 * strategy_for :: type<Record> -> message_strategy */
struct strategy_for_t {
  template <typename T>
  constexpr message_strategy_t<> operator()(omni::type_t<T>) const {
    return {};
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr strategy_for_t strategy_for{};
#else
static constexpr const strategy_for_t &strategy_for =
  compat::detail::shared_state<strategy_for_t>::value;
#endif

} // namespace protobuf
} // namespace omni
