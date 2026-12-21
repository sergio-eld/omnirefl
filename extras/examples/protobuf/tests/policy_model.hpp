#pragma once

// Shared C++11 models let the independent Google oracle exercise a configured
// layout as well as the default layout in model.hpp.
#include "model.hpp"

#include <omnirefl/protobuf.hpp>

#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace wire_models {

enum class priority { standard = 1, high = 2 };
struct alert {
  priority rank;
};

// Before C++20 the string tokens in these selectors have translation-unit
// local provider types. Keep the selectors local to each test source too.
namespace {
namespace reflected_scope {

// Named tokens keep lambda expressions out of C++11 unevaluated contexts.
const auto hidden_key = OMNI_META_STRING("hidden");

struct public_fields {
  // C++11 needs the constant in the return type; a temporary public
  // metadata wrapper avoids using a function parameter there.
  template <typename _F>
  constexpr auto operator()(omni::data_member_meta_t<_F>) const
    -> omni::compat::bool_constant<!decltype(hidden_key)::equals(
      omni::data_member_meta_t<_F>{}.name())> {
    return {};
  }
};

} // namespace reflected_scope

// The shared spelling is legal in JSON. Only the Protobuf selector replaces it.
const auto shared_record =
  omni::mapping::record_policy
    .tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{})
    .tdm_name_overrides(omni::fn::constant(std::make_tuple(
      std::make_pair(OMNI_META_STRING("id"), OMNI_META_STRING("packet-id")))));

const auto public_record = omni::fn::constant(
  shared_record.tdm_name_overrides(omni::fn::constant(std::make_tuple(
    std::make_pair(OMNI_META_STRING("id"), OMNI_META_STRING("packet_id"))))));

inline auto packet_numbers(const std::tuple<> &)
  -> std::tuple<std::pair<omni::compat::string_view, unsigned>> {
  return omni::protobuf::field_numbers_dict(
    std::make_pair(omni::compat::string_view{"id"}, 17u));
}

inline auto location_numbers(const std::tuple<> &)
  -> std::tuple<std::pair<omni::compat::string_view, unsigned>> {
  return omni::protobuf::field_numbers_dict(
    std::make_pair(omni::compat::string_view{"count"}, 9u));
}

const auto count_defaults = omni::fn::constant(omni::mapping::defaults_dict(
  std::make_pair(omni::compat::string_view{"count"}, omni::fn::constant(5))));

// Named functional update keeps this shared oracle fixture usable in C++11.
struct default_record_policy {
  template <typename Policy>
  auto operator()(const Policy &policy) const
    -> decltype(policy.tdm_defaults_by_name(count_defaults)) {
    return policy.tdm_defaults_by_name(count_defaults);
  }
};

// Keep the old spelling as an alias. The synthetic zero must also avoid
// "unspecified", which already denotes the standard priority.
const auto priority_policy =
  omni::mapping::enum_policy
    .tdm_name_overrides(omni::fn::constant(
      std::make_tuple(std::make_pair(OMNI_META_STRING("standard"),
        OMNI_META_STRING("normal")))))
    .tdm_aliases_by_name(omni::fn::constant(std::make_tuple(std::make_pair(
      OMNI_META_STRING("standard"),
      std::make_tuple(OMNI_META_STRING("standard"),
        OMNI_META_STRING("unspecified"))))));

struct custom_select_policy {
  auto operator()(omni::type_t<priority>) const -> decltype(priority_policy) {
    return priority_policy;
  }

  template <typename T>
  constexpr auto operator()(omni::type_t<T> type) const
    -> decltype(omni::protobuf::select_policy(type)) {
    return omni::protobuf::select_policy(type);
  }

  auto operator()(omni::type_t<custom_packet>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(public_record)
        .tdm_field_numbers(packet_numbers)) {
    return omni::protobuf::message_policy.tdm_record(public_record)
      .tdm_field_numbers(packet_numbers);
  }

  auto operator()(omni::type_t<custom_location>) const
    -> decltype(omni::protobuf::message_policy.tdm_field_numbers(
      location_numbers)) {
    return omni::protobuf::message_policy.tdm_field_numbers(location_numbers);
  }

  auto operator()(omni::type_t<defaulted_record>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(
      default_record_policy{})) {
    return omni::protobuf::message_policy.tdm_record(default_record_policy{});
  }
};

} // namespace

inline custom_packet custom_sample() {
  return {7,
    99,
    {"x", 4},
    {{"y", 5}},
    {{"k", {"z", 6}}},
    omni::compat::make_optional<custom_location>(custom_location{"f", 7})};
}

} // namespace wire_models

// Register canonical names once; default wire and schema operations reuse it.
template <>
struct omni::protobuf::cp::field_numbers_t<wire_models::registered_record> {
  auto operator()() const
    -> std::tuple<std::pair<omni::compat::string_view, unsigned>,
      std::pair<omni::compat::string_view, unsigned>> {
    return {{"first", 17u}, {"second", 4u}};
  }
};
