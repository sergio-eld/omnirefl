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

struct public_record {
  template <typename Strategy>
  constexpr auto operator()(const Strategy &s) const
    -> decltype(s.tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{})) {
    return s.tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{});
  }
};

inline auto packet_numbers(const std::tuple<> &)
  -> std::tuple<std::tuple<omni::compat::string_view, unsigned>> {
  return {std::make_tuple(omni::compat::string_view{"id"}, 17u)};
}

inline auto location_numbers(const std::tuple<> &)
  -> std::tuple<std::tuple<omni::compat::string_view, unsigned>> {
  return {std::make_tuple(omni::compat::string_view{"count"}, 9u)};
}

struct custom_strategy_for: omni::protobuf::strategy_for_t {
  using omni::protobuf::strategy_for_t::operator();

  auto operator()(omni::type_t<custom_packet>) const
    -> decltype(omni::protobuf::message_strategy.tdm_record(public_record{})
        .tdm_field_numbers(packet_numbers)) {
    return omni::protobuf::message_strategy.tdm_record(public_record{})
      .tdm_field_numbers(packet_numbers);
  }

  auto operator()(omni::type_t<custom_location>) const
    -> decltype(omni::protobuf::message_strategy.tdm_field_numbers(
      location_numbers)) {
    return omni::protobuf::message_strategy.tdm_field_numbers(location_numbers);
  }
};

inline custom_packet custom_sample() {
  return {7,
    99,
    {"x", 4},
    {{"y", 5}},
    {{"k", {"z", 6}}},
    omni::compat::make_optional<custom_location>(custom_location{"f", 7})};
}

} // namespace wire_models
