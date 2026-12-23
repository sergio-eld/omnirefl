#pragma once

#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/protobuf/impl/fru.hpp>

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
 * See \ref mapping::record_policy_t for field filtering and validation. */
template <typename RecordPolicy = mapping::record_policy_t<>,
  typename FieldNumbers = std::tuple<>>
struct message_policy_t final:
    detail::message_policy_updates<RecordPolicy, FieldNumbers> {
  using fru_provider =
    detail::message_policy_updates<RecordPolicy, FieldNumbers>;

  // record :: mapping::record_policy_t
  RecordPolicy record OMNI_CPP14_DEFAULT_INIT();
  using fru_provider::fru_record;

  // field_numbers :: {C++ field name: number}; omitted names retain defaults.
  FieldNumbers field_numbers OMNI_CPP14_DEFAULT_INIT();
  using fru_provider::fru_field_numbers;

  static_assert(mapping::is_record_policy<RecordPolicy>::value,
    "message_policy_t requires mapping::record_policy_t");

// Before C++17, aggregate bases need constructors for constexpr fru_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr message_policy_t(): record{}, field_numbers{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Numbers),
    (std::is_constructible<RecordPolicy, Record &&>::value
      && std::is_constructible<FieldNumbers, Numbers &&>::value))
  constexpr message_policy_t(Record &&r, Numbers &&numbers)
      : record(std::forward<Record>(r))
      , field_numbers(std::forward<Numbers>(numbers)) {}
#endif
};

/** Whether T specializes message_policy_t. */
template <typename T>
struct is_message_policy:
    compat::bool_constant<
      traits::is_specialization_of<message_policy_t, T>()> {};

#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
template <typename T>
constexpr bool is_message_policy_v = is_message_policy<T>::value;
#endif

#if defined(__cpp_concepts) && 201907L <= __cpp_concepts
template <typename T>
concept message_policy_like = is_message_policy<T>::value;
#endif

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr message_policy_t<> message_policy{};
#else
static constexpr const message_policy_t<> &message_policy =
  compat::detail::shared_state<message_policy_t<>>::value;
#endif

/** Canonical field-name/number pairs for a message policy or registration. */
template <typename... Pairs>
constexpr auto field_numbers_dict(Pairs &&...pairs)
  -> std::tuple<compat::decay_t<Pairs>...> {
  return {std::forward<Pairs>(pairs)...};
}

namespace cp {

/** C++11 field-number customization. Specialize with a nullary callable
 * returning canonical-name/number pairs; the default table is empty. */
template <typename Record>
struct field_numbers_t {
  constexpr std::tuple<> operator()() const { return {}; }
};

#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
/** Per-record number table. Specialize this variable or field_numbers_t;
 * the default evaluates field_numbers_t<Record>. Omitted fields retain
 * their accessible non-static data-member positions, starting at one.
 * Header specializations use inline in C++17+; C++11/14 headers specialize
 * field_numbers_t to avoid multiple external definitions. */
#  if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
template <typename Record>
inline const auto field_numbers = field_numbers_t<Record>{}();
#  else
template <typename Record>
const auto field_numbers = field_numbers_t<Record>{}();
#  endif
#endif

} // namespace cp

/** Default policy selection.
 * Uses cp::field_numbers when available; otherwise declaration-order numbers.
 * select_policy :: type<Record> -> message_policy
 * select_policy :: type<Enum> -> enum_policy */
struct select_policy_t final {
  OMNI_CONSTRAINED_TEMPLATE((typename T), (std::is_enum<T>::value))
  constexpr mapping::enum_policy_t<> operator()(omni::type_t<T>) const {
    return {};
  }

  OMNI_CONSTRAINED_TEMPLATE((typename T), (!std::is_enum<T>::value))
  constexpr auto operator()(omni::type_t<T>) const
    -> message_policy_t<mapping::record_policy_t<>, compat::decay_t<decltype(
#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
      cp::field_numbers<T>
#else
      cp::field_numbers_t<T>{}()
#endif
    )>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*base=*/{},
#endif
      /*record=*/mapping::record_policy_t<>{},
#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
      /*field_numbers=*/cp::field_numbers<T>,
#else
      /*field_numbers=*/cp::field_numbers_t<T>{}(),
#endif
    };
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr select_policy_t select_policy{};
#else
static constexpr const select_policy_t &select_policy =
  compat::detail::shared_state<select_policy_t>::value;
#endif

} // namespace protobuf
} // namespace omni
