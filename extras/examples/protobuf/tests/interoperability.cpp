#include "custom_packet.pb.h"
#include "defaulted_record.pb.h"
#include "expected_schemas.hpp"
#include "packet.pb.h"
#include "policy_model.hpp"

#include <google/protobuf/message_lite.h>
#include <gtest/gtest.h>

#include <map>
#include <string>
#include <type_traits>
#include <vector>

namespace {

// Google's parser exposes only a Boolean; retain the concrete message or error.
OMNI_CONSTRAINED_TEMPLATE((typename Message),
  (std::is_base_of<::google::protobuf::MessageLite, Message>::value))
auto read_google(const std::string &bytes)
  -> omni::compat::expected<Message, std::string> {
  Message message;
  if (!message.ParseFromString(bytes)) {
    // Google versions return either an owning string or a string view.
    const auto name = message.GetTypeName();
    return omni::compat::unexpected<std::string>{
      std::string{name.data(), name.size()}
      + ": Google rejected the wire data"};
  }
  return message;
}

// Typed parameters keep the C++ and generated Google message types concrete.
// Each supplies its expected schema, source, policy, and property comparators.
struct default_layout {
  using record_t = wire_models::packet;
  using google_t = wire_models__packet;
  using selector_t = omni::protobuf::select_policy_t;

  inline static const auto source = wire_models::sample();
  inline static const auto expected_schema = expected_schemas::packet;

  inline static const auto expect_google =
    [](const record_t &expected, const google_t &result) {
      EXPECT_EQ(expected.id, result.id());
      EXPECT_EQ(expected.total, result.total());
      EXPECT_EQ(expected.active, result.active());
      EXPECT_FLOAT_EQ(expected.ratio, result.ratio());
      EXPECT_DOUBLE_EQ(expected.measurement, result.measurement());
      EXPECT_EQ(expected.title, result.title());
      EXPECT_EQ(static_cast<int>(expected.state), result.state());
      EXPECT_EQ(expected.nested.city, result.nested().city());
      EXPECT_EQ(expected.nested.count, result.nested().count());
      const std::vector<int> samples{result.samples().begin(),
        result.samples().end()};
      const std::vector<std::string> labels{result.labels().begin(),
        result.labels().end()};
      const std::map<std::string, int> scores{result.scores().begin(),
        result.scores().end()};
      EXPECT_EQ(expected.samples, samples);
      EXPECT_EQ(expected.labels, labels);
      EXPECT_EQ(expected.scores, scores);
      EXPECT_EQ(static_cast<int>(expected.level), result.level());
    };

  inline static const auto expect_result =
    [](const record_t &expected, const record_t &result) {
      EXPECT_EQ(expected.id, result.id);
      EXPECT_EQ(expected.total, result.total);
      EXPECT_EQ(expected.active, result.active);
      EXPECT_FLOAT_EQ(expected.ratio, result.ratio);
      EXPECT_DOUBLE_EQ(expected.measurement, result.measurement);
      EXPECT_EQ(expected.title, result.title);
      EXPECT_EQ(expected.state, result.state);
      EXPECT_EQ(expected.nested.city, result.nested.city);
      EXPECT_EQ(expected.nested.count, result.nested.count);
      EXPECT_EQ(expected.samples, result.samples);
      EXPECT_EQ(expected.labels, result.labels);
      EXPECT_EQ(expected.scores, result.scores);
      EXPECT_EQ(expected.level, result.level);
    };
};

struct configured_layout {
  using record_t = wire_models::custom_packet;
  using google_t = wire_models__custom_packet;
  using selector_t = wire_models::custom_select_policy;

  inline static const auto source = wire_models::custom_sample();
  inline static const auto expected_schema = expected_schemas::custom_packet;

  inline static const auto expect_google =
    [](const record_t &expected, const google_t &result) {
      EXPECT_EQ(expected.id, result.id());
      EXPECT_EQ(expected.nested.city, result.nested().city());
      EXPECT_EQ(expected.nested.count, result.nested().count());
      EXPECT_EQ(expected.places.size(),
        static_cast<std::size_t>(result.places_size()));
      if (result.places_size() == 1) {
        EXPECT_EQ(expected.places.front().city, result.places(0).city());
        EXPECT_EQ(expected.places.front().count, result.places(0).count());
      }
      EXPECT_EQ(expected.routes.size(), result.routes().size());
      EXPECT_EQ(1u, result.routes().count("k"));
      if (result.routes().count("k")) {
        EXPECT_EQ(expected.routes.at("k").city, result.routes().at("k").city());
        EXPECT_EQ(expected.routes.at("k").count,
          result.routes().at("k").count());
      }
      EXPECT_EQ(bool(expected.fallback), result.has_fallback());
      if (expected.fallback && result.has_fallback()) {
        EXPECT_EQ(expected.fallback->city, result.fallback().city());
        EXPECT_EQ(expected.fallback->count, result.fallback().count());
      }
    };

  inline static const auto expect_result =
    [](const record_t &expected, const record_t &result) {
      EXPECT_EQ(expected.id, result.id);
      EXPECT_EQ(0, result.hidden); // The configured policy excludes this field.
      EXPECT_EQ(expected.nested.city, result.nested.city);
      EXPECT_EQ(expected.nested.count, result.nested.count);
      EXPECT_EQ(expected.places.size(), result.places.size());
      if (result.places.size() == 1) {
        EXPECT_EQ(expected.places.front().city, result.places.front().city);
        EXPECT_EQ(expected.places.front().count, result.places.front().count);
      }
      EXPECT_EQ(expected.routes.size(), result.routes.size());
      EXPECT_EQ(1u, result.routes.count("k"));
      if (result.routes.count("k")) {
        EXPECT_EQ(expected.routes.at("k").city, result.routes.at("k").city);
        EXPECT_EQ(expected.routes.at("k").count, result.routes.at("k").count);
      }
      EXPECT_EQ(bool(expected.fallback), bool(result.fallback));
      if (expected.fallback && result.fallback) {
        EXPECT_EQ(expected.fallback->city, result.fallback->city);
        EXPECT_EQ(expected.fallback->count, result.fallback->count);
      }
    };
};

template <typename Case>
class protobuf_round_trip: public ::testing::Test {};
using layouts = ::testing::Types<default_layout, configured_layout>;
TYPED_TEST_SUITE(protobuf_round_trip, layouts);

TYPED_TEST(protobuf_round_trip, matches_schema_and_exchanges_google_messages) {
  // Explicit callable types keep these cases compatible with C++17.
  const omni::protobuf::render_proto_t<typename TypeParam::selector_t> render{};
  const omni::protobuf::serialize_t<typename TypeParam::selector_t> write{};
  const omni::protobuf::deserialize_t<typename TypeParam::selector_t> read{};
  EXPECT_EQ(TypeParam::expected_schema,
    render(omni::type<typename TypeParam::record_t>));

  const auto bytes = write(TypeParam::source);
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  const auto intermediary = read_google<typename TypeParam::google_t>(*bytes);
  EXPECT_TRUE(intermediary);
  if (!intermediary)
    return;
  TypeParam::expect_google(TypeParam::source, *intermediary);

  const auto result = read(omni::type<typename TypeParam::record_t>,
    intermediary->SerializeAsString());
  EXPECT_TRUE(result);
  if (result)
    TypeParam::expect_result(TypeParam::source, *result);
}

TEST(protobuf_interoperability,
  distinguishes_google_zero_from_missing_default) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  wire_models__defaulted_record message;
  const auto missing = read(omni::type<wire_models::defaulted_record>,
    message.SerializeAsString());
  EXPECT_TRUE(missing);
  if (missing)
    EXPECT_EQ(5, missing->count);

  message.set_count(0);
  const auto zero = read(omni::type<wire_models::defaulted_record>,
    message.SerializeAsString());
  EXPECT_TRUE(zero);
  if (zero)
    EXPECT_EQ(0, zero->count);
}

TEST(protobuf_interoperability, skips_incompatible_wire_occurrences) {
  const std::string bytes{
    "\x0a\x01x\x08\x07" // id: wrong string occurrence, then integer 7.
    "\x4d\x01\x02\x03\x04\x4a\x01\x03\x48\x04" // samples: skip fixed32.
    "\x5a\x0a\x08\x01\x0a\x01k\x12\x01x\x10\x07", // Map key/value likewise.
    27};
  wire_models__packet google;
  EXPECT_TRUE(google.ParseFromString(bytes));
  EXPECT_EQ(7, google.id());
  EXPECT_EQ((std::vector<int>{3, 4}),
    (std::vector<int>{google.samples().begin(), google.samples().end()}));
  EXPECT_EQ((std::map<std::string, int>{{"k", 7}}),
    (std::map<std::string, int>{google.scores().begin(), google.scores().end()}));

  const auto result = omni::protobuf::deserialize(
    omni::type<wire_models::packet>, bytes);
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(7, result->id);
    EXPECT_EQ((std::vector<int>{3, 4}), result->samples);
    EXPECT_EQ((std::map<std::string, int>{{"k", 7}}), result->scores);
  }
}

} // namespace
