#include "policy_model.hpp"
#include "model.pb.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

namespace {

// model.proto is an independent fixture; these are protoc-generated classes.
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

TEST(protobuf_interoperability, google_reads_omnirefl_output) {
  const auto expected = wire_models::sample();
  const auto bytes = omni::protobuf::serialize(expected);
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  wire_models__packet result;
  const bool parsed = result.ParseFromString(*bytes);
  EXPECT_TRUE(parsed);
  if (!parsed)
    return;

  EXPECT_EQ(expected.id, result.id());
  EXPECT_EQ(expected.total, result.total());
  EXPECT_EQ(expected.active, result.active());
  EXPECT_FLOAT_EQ(expected.ratio, result.ratio());
  EXPECT_DOUBLE_EQ(expected.measurement, result.measurement());
  EXPECT_EQ(expected.title, result.title());
  EXPECT_EQ(static_cast<int>(expected.state), result.state());
  EXPECT_EQ(expected.nested.city, result.nested().city());
  EXPECT_EQ(expected.nested.count, result.nested().count());
  const std::vector<int> samples{
    result.samples().begin(), result.samples().end()};
  const std::vector<std::string> labels{
    result.labels().begin(), result.labels().end()};
  const std::map<std::string, int> scores{
    result.scores().begin(), result.scores().end()};
  EXPECT_EQ(expected.samples, samples);
  EXPECT_EQ(expected.labels, labels);
  EXPECT_EQ(expected.scores, scores);
  EXPECT_EQ(static_cast<int>(expected.level), result.level());
}

TEST(protobuf_interoperability, omnirefl_reads_google_output) {
  wire_models__packet message;
  message.set_id(-7);
  message.set_level(wire_models__severity_high);
  message.set_total(9007199254740993ULL);
  message.set_active(true);
  message.set_ratio(1.25f);
  message.set_measurement(-2.5);
  message.set_title("field sample");
  message.set_state(wire_models__status_ready);
  message.mutable_nested()->set_city("Oslo");
  message.mutable_nested()->set_count(4);
  message.add_samples(1);
  message.add_samples(-2);
  message.add_samples(300);
  message.add_labels("first");
  message.add_labels("second");
  (*message.mutable_scores())["alpha"] = 7;
  (*message.mutable_scores())["beta"] = -1;

  const auto result = omni::protobuf::deserialize(
    omni::type<wire_models::packet>, message.SerializeAsString());
  EXPECT_TRUE(result);
  if (!result)
    return;

  const auto expected = wire_models::sample();
  EXPECT_EQ(expected.id, result->id);
  EXPECT_EQ(expected.total, result->total);
  EXPECT_EQ(expected.active, result->active);
  EXPECT_FLOAT_EQ(expected.ratio, result->ratio);
  EXPECT_DOUBLE_EQ(expected.measurement, result->measurement);
  EXPECT_EQ(expected.title, result->title);
  EXPECT_EQ(expected.state, result->state);
  EXPECT_EQ(expected.nested.city, result->nested.city);
  EXPECT_EQ(expected.nested.count, result->nested.count);
  EXPECT_EQ(expected.samples, result->samples);
  EXPECT_EQ(expected.labels, result->labels);
  EXPECT_EQ(expected.scores, result->scores);
  EXPECT_EQ(expected.level, result->level);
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

TEST(protobuf_interoperability, google_reads_configured_output) {
  const auto write = omni::protobuf::serialize.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  const auto bytes = write(wire_models::custom_sample());
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  wire_models__custom_packet result;
  const bool parsed = result.ParseFromString(*bytes);
  EXPECT_TRUE(parsed);
  if (!parsed)
    return;

  EXPECT_EQ(7, result.id());
  EXPECT_EQ("x", result.nested().city());
  EXPECT_EQ(4, result.nested().count());
  EXPECT_EQ(1, result.places_size());
  if (result.places_size() == 1)
    EXPECT_EQ(5, result.places(0).count());
  EXPECT_EQ(1, result.routes_size());
  EXPECT_EQ(1u, result.routes().count("k"));
  if (result.routes().count("k"))
    EXPECT_EQ(6, result.routes().at("k").count());
  EXPECT_TRUE(result.has_fallback());
  if (result.has_fallback())
    EXPECT_EQ(7, result.fallback().count());
}

TEST(protobuf_interoperability, omnirefl_reads_configured_google_output) {
  wire_models__custom_packet message;
  message.set_id(7);
  message.mutable_nested()->set_city("x");
  message.mutable_nested()->set_count(4);
  auto *place = message.add_places();
  place->set_city("y");
  place->set_count(5);
  auto *route = &(*message.mutable_routes())["k"];
  route->set_city("z");
  route->set_count(6);
  message.mutable_fallback()->set_city("f");
  message.mutable_fallback()->set_count(7);

  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  const auto result = read(
    omni::type<wire_models::custom_packet>, message.SerializeAsString());
  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(7, result->id);
  EXPECT_EQ(0, result->hidden);
  EXPECT_EQ("x", result->nested.city);
  EXPECT_EQ(4, result->nested.count);
  EXPECT_EQ(1u, result->places.size());
  if (result->places.size() == 1)
    EXPECT_EQ(5, result->places.front().count);
  EXPECT_EQ(1u, result->routes.size());
  EXPECT_EQ(1u, result->routes.count("k"));
  if (result->routes.count("k"))
    EXPECT_EQ(6, result->routes.at("k").count);
  EXPECT_TRUE(result->fallback);
  if (result->fallback)
    EXPECT_EQ(7, result->fallback->count);
}

} // namespace
