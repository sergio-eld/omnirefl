#include "defaulted_record.pb.h"
#include "enum_names.pb.h"
#include "packet.pb.h"
#include "policy_model.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

TEST(protobuf_interoperability,
  distinguishes_google_zero_from_missing_default) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  wire_models__defaulted_record message;
  const auto missing = read(omni::type_t<wire_models::defaulted_record>{},
    message.SerializeAsString());
  EXPECT_TRUE(missing);
  if (missing)
    EXPECT_EQ(5, missing->count);

  message.set_count(0);
  const auto zero = read(omni::type_t<wire_models::defaulted_record>{},
    message.SerializeAsString());
  EXPECT_TRUE(zero);
  if (zero)
    EXPECT_EQ(0, zero->count);
}

TEST(protobuf_interoperability, enum_aliases_preserve_the_wire_number) {
  wire_models__alert google;
  google.set_rank(wire_models__priority_standard);
  EXPECT_EQ("wire_models__priority_normal",
    wire_models__priority_Name(google.rank()));

  const auto bytes = omni::protobuf::serialize(
    wire_models::alert{wire_models::priority::standard});
  const auto expected = google.SerializeAsString();
  ASSERT_TRUE(bytes) << bytes.error();
  ASSERT_EQ(expected.size(), bytes->size());
  EXPECT_EQ(0, std::memcmp(expected.data(), bytes->data(), expected.size()));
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
    (std::map<std::string, int>{google.scores().begin(),
      google.scores().end()}));

  const auto result =
    omni::protobuf::deserialize(omni::type_t<wire_models::packet>{}, bytes);
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(7, result->id);
    EXPECT_EQ((std::vector<int>{3, 4}), result->samples);
    EXPECT_EQ((std::map<std::string, int>{{"k", 7}}), result->scores);
  }
}

} // namespace
