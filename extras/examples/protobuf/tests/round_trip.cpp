// Positive round trips: inline C++ models, external protoc schemas, and one
// shared scenario. Each model registers its independent Google setup below.
// Google and protoc are test dependencies; the mapper itself needs neither.
#include "custom_packet.pb.h"
#include "defaulted_record.pb.h"
#include "packet.pb.h"

#include <google/protobuf/message_lite.h>
#include <gtest/gtest.h>
#include <omnirefl/protobuf.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

template <typename Record>
struct setup_for_t;

#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
template <typename Record>
const setup_for_t<Record> setup_for{};
#endif

} // namespace cp

// Core interoperability also runs in C++11, without std::filesystem.
auto read_schema_file(const std::string &path)
  -> omni::compat::expected<std::string, std::string> {
  std::ifstream input{path, std::ios::binary};
  if (!input)
    return omni::compat::unexpected<std::string>{"Cannot open " + path};
  const std::string text(std::istreambuf_iterator<char>{input},
    std::istreambuf_iterator<char>{});
  if (input.bad())
    return omni::compat::unexpected<std::string>{"Cannot read " + path};
  return text;
}

// Google's parser exposes only a Boolean; retain the concrete message or error.
OMNI_CONSTRAINED_TEMPLATE((typename Message),
  (std::is_base_of<::google::protobuf::MessageLite, Message>::value))
auto read_google(omni::compat::span<const std::uint8_t> bytes)
  -> omni::compat::expected<Message, std::string> {
  Message message;
  if (!message.ParseFromArray(bytes.data(), static_cast<int>(bytes.size()))) {
    // Google versions return either an owning string or a string view.
    const auto name = message.GetTypeName();
    return omni::compat::unexpected<std::string>{
      std::string{name.data(), name.size()}
      + ": Google rejected the wire data"};
  }
  return message;
}

template <typename Record>
struct round_trip_case {
  std::string name;
  Record source;
};

template <typename Record>
struct protobuf_round_trip: ::testing::TestWithParam<round_trip_case<Record>> {
  using record_t = Record;
  using google_t = typename cp::setup_for_t<Record>::google_t;

  static const cp::setup_for_t<Record> &setup() {
#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
    return cp::setup_for<Record>;
#else
    static const cp::setup_for_t<Record> value{};
    return value;
#endif
  }

  static void SetUpTestSuite() {
    const auto &setup = protobuf_round_trip::setup();
    const auto external_schema = read_schema_file(setup.path);

    ASSERT_TRUE(external_schema) << external_schema.error();
    ASSERT_EQ(setup.expected_schema, *external_schema) << setup.path;
  }
};

// TEST_P requires concrete fixture types; keep the actual scenario here.
template <typename Suite>
void expect_round_trip(const typename Suite::record_t &source) {
  using Record = typename Suite::record_t;
  const auto &setup = Suite::setup();
  const auto configure_policy = omni::fn::constant(setup.select_policy);
  const auto render =
    omni::protobuf::render_proto.tdm_select_policy(configure_policy);
  const auto write =
    omni::protobuf::serialize.tdm_select_policy(configure_policy);
  const auto read =
    omni::protobuf::deserialize.tdm_select_policy(configure_policy);

  const auto schema = render(omni::type_t<Record>{});

  EXPECT_TRUE(schema);
  if (schema)
    EXPECT_EQ(setup.expected_schema, *schema);

  const auto bytes = write(source);
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  const omni::compat::expected<typename Suite::google_t, std::string>
    intermediary = setup.factory(*bytes);

  EXPECT_TRUE(intermediary);
  if (!intermediary)
    return;

  setup.comp(source, *intermediary);

  const auto result =
    read(omni::type_t<Record>{}, intermediary->SerializeAsString());
  EXPECT_TRUE(result);
  if (result)
    setup.comp(source, *result);
}

namespace wire_models {

enum class status { unspecified = 0, ready = 2, also_ready = 2 };
enum class severity { low = 1, high = 2 };

struct location {
  std::string city;
  int count;
};

struct packet {
  int id;
  std::uint64_t total;
  bool active;
  float ratio;
  double measurement;
  std::string title;
  status state;
  location nested;
  std::vector<int> samples;
  std::vector<std::string> labels;
  std::map<std::string, int> scores;
  severity level;
};

} // namespace wire_models

struct compare_packet {
  using record_t = wire_models::packet;
  using google_t = wire_models__packet;

  void operator()(const record_t &expected, const google_t &result) const {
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
  }

  void operator()(const record_t &expected, const record_t &result) const {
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
  }
};

namespace cp {

template <>
struct setup_for_t<wire_models::packet> {
  using google_t = wire_models__packet;

  std::string path{"packet.proto"};
  decltype(&read_google<google_t>) factory = &read_google<google_t>;
  compare_packet comp{};
  std::string expected_schema{R"proto(syntax = "proto3";

enum wire_models__status {
  option allow_alias = true;
  wire_models__status_unspecified = 0;
  wire_models__status_ready = 2;
  wire_models__status_also_ready = 2;
}
message wire_models__location {
  string city = 1;
  int32 count = 2;
}
enum wire_models__severity {
  wire_models__severity_unspecified = 0;
  wire_models__severity_low = 1;
  wire_models__severity_high = 2;
}
message wire_models__packet {
  int32 id = 1;
  uint64 total = 2;
  bool active = 3;
  float ratio = 4;
  double measurement = 5;
  string title = 6;
  wire_models__status state = 7;
  wire_models__location nested = 8;
  repeated int32 samples = 9;
  repeated string labels = 10;
  map<string, int32> scores = 11;
  wire_models__severity level = 12;
}
)proto"};
  omni::protobuf::select_policy_t select_policy{};
};

} // namespace cp

namespace wire_models {

struct custom_location {
  std::string city;
  int count;
};

struct custom_packet {
  int id;
  int hidden;
  custom_location nested;
  std::vector<custom_location> places;
  std::map<std::string, custom_location> routes;
  omni::compat::optional<custom_location> fallback;
};

} // namespace wire_models

struct compare_custom_packet {
  using record_t = wire_models::custom_packet;
  using google_t = wire_models__custom_packet;

  void operator()(const record_t &expected, const google_t &result) const {
    EXPECT_EQ(expected.id, result.packet_id());
    EXPECT_EQ(expected.nested.city, result.nested().city());
    EXPECT_EQ(expected.nested.count, result.nested().count());
    EXPECT_EQ(expected.places.size(),
      static_cast<std::size_t>(result.places_size()));
    for (std::size_t i = 0; i
      != std::min(expected.places.size(),
        static_cast<std::size_t>(result.places_size()));
      ++i) {
      SCOPED_TRACE("places/" + std::to_string(i));
      EXPECT_EQ(expected.places[i].city,
        result.places(static_cast<int>(i)).city());
      EXPECT_EQ(expected.places[i].count,
        result.places(static_cast<int>(i)).count());
    }
    EXPECT_EQ(expected.routes.size(), result.routes().size());
    for (const auto &r : expected.routes) {
      SCOPED_TRACE("routes/" + r.first);
      const auto found = result.routes().find(r.first);

      EXPECT_EQ(1u, result.routes().count(r.first));
      if (found != result.routes().end()) {
        EXPECT_EQ(r.second.city, found->second.city());
        EXPECT_EQ(r.second.count, found->second.count());
      }
    }
    EXPECT_EQ(bool(expected.fallback), result.has_fallback());
    if (expected.fallback && result.has_fallback()) {
      EXPECT_EQ(expected.fallback->city, result.fallback().city());
      EXPECT_EQ(expected.fallback->count, result.fallback().count());
    }
  }

  void operator()(const record_t &expected, const record_t &result) const {
    EXPECT_EQ(expected.id, result.id);
    EXPECT_EQ(0, result.hidden); // The configured policy excludes this field.
    EXPECT_EQ(expected.nested.city, result.nested.city);
    EXPECT_EQ(expected.nested.count, result.nested.count);
    EXPECT_EQ(expected.places.size(), result.places.size());
    for (std::size_t i = 0;
      i != std::min(expected.places.size(), result.places.size());
      ++i) {
      SCOPED_TRACE("places/" + std::to_string(i));
      EXPECT_EQ(expected.places[i].city, result.places[i].city);
      EXPECT_EQ(expected.places[i].count, result.places[i].count);
    }
    EXPECT_EQ(expected.routes.size(), result.routes.size());
    for (const auto &r : expected.routes) {
      SCOPED_TRACE("routes/" + r.first);
      const auto found = result.routes.find(r.first);

      EXPECT_EQ(1u, result.routes.count(r.first));
      if (found != result.routes.end()) {
        EXPECT_EQ(r.second.city, found->second.city);
        EXPECT_EQ(r.second.count, found->second.count);
      }
    }
    EXPECT_EQ(bool(expected.fallback), bool(result.fallback));
    if (expected.fallback && result.fallback) {
      EXPECT_EQ(expected.fallback->city, result.fallback->city);
      EXPECT_EQ(expected.fallback->count, result.fallback->count);
    }
  }
};

// Named tokens and updaters keep lambdas out of C++11 return types.
const auto hidden_name = OMNI_META_STRING("hidden");

struct public_fields {
  template <typename Meta>
  constexpr auto operator()(omni::data_member_meta_t<Meta>) const
    -> omni::compat::bool_constant<!decltype(hidden_name)::equals(
      omni::data_member_meta_t<Meta>::name())> {
    return {};
  }
};

const auto public_record = omni::fn::constant(omni::mapping::record_policy
    .tdm_filter_fields(omni::fn::default_value<public_fields>{})
    .tdm_name_overrides(omni::fn::constant(std::make_tuple(
      std::make_pair(OMNI_META_STRING("id"), OMNI_META_STRING("packet_id"))))));

using number_table = std::tuple<std::pair<omni::compat::string_view, unsigned>>;

auto packet_numbers(const std::tuple<> &) -> number_table {
  return omni::protobuf::field_numbers_dict(
    std::make_pair(omni::compat::string_view{"id"}, 17u));
}

auto location_numbers(const std::tuple<> &) -> number_table {
  return omni::protobuf::field_numbers_dict(
    std::make_pair(omni::compat::string_view{"count"}, 9u));
}

struct custom_select_policy {
  template <typename T>
  auto operator()(omni::type_t<T> type) const
    -> decltype(omni::protobuf::select_policy(type)) {
    return omni::protobuf::select_policy(type);
  }

  auto operator()(omni::type_t<wire_models::custom_packet>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(public_record)
        .tdm_field_numbers(packet_numbers)) {
    return omni::protobuf::message_policy.tdm_record(public_record)
      .tdm_field_numbers(packet_numbers);
  }

  auto operator()(omni::type_t<wire_models::custom_location>) const
    -> decltype(omni::protobuf::message_policy.tdm_field_numbers(
      location_numbers)) {
    return omni::protobuf::message_policy.tdm_field_numbers(location_numbers);
  }
};

namespace cp {

template <>
struct setup_for_t<wire_models::custom_packet> {
  using google_t = wire_models__custom_packet;

  std::string path{"custom_packet.proto"};
  decltype(&read_google<google_t>) factory = &read_google<google_t>;
  compare_custom_packet comp{};
  std::string expected_schema{R"proto(syntax = "proto3";

message wire_models__custom_location {
  string city = 1;
  int32 count = 9;
}
message wire_models__custom_packet {
  int32 packet_id = 17;
  wire_models__custom_location nested = 3;
  repeated wire_models__custom_location places = 4;
  map<string, wire_models__custom_location> routes = 5;
  optional wire_models__custom_location fallback = 6;
}
)proto"};
  custom_select_policy select_policy{};
};

} // namespace cp

namespace wire_models {

struct defaulted_record {
  int count;
};

} // namespace wire_models

struct compare_defaulted_record {
  void operator()(const wire_models::defaulted_record &expected,
    const wire_models__defaulted_record &result) const {
    EXPECT_EQ(expected.count, result.count());
  }

  void operator()(const wire_models::defaulted_record &expected,
    const wire_models::defaulted_record &result) const {
    EXPECT_EQ(expected.count, result.count);
  }
};

const auto count_defaults = omni::fn::constant(omni::mapping::defaults_dict(
  std::make_pair(omni::compat::string_view{"count"}, omni::fn::constant(5))));

struct default_record_policy {
  template <typename Policy>
  auto operator()(const Policy &policy) const
    -> decltype(policy.tdm_defaults_by_name(count_defaults)) {
    return policy.tdm_defaults_by_name(count_defaults);
  }
};

struct defaulted_select_policy {
  template <typename T>
  auto operator()(omni::type_t<T> type) const
    -> decltype(omni::protobuf::select_policy(type)) {
    return omni::protobuf::select_policy(type);
  }

  auto operator()(omni::type_t<wire_models::defaulted_record>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(
      default_record_policy{})) {
    return omni::protobuf::message_policy.tdm_record(default_record_policy{});
  }
};

namespace cp {

template <>
struct setup_for_t<wire_models::defaulted_record> {
  using google_t = wire_models__defaulted_record;

  std::string path{"defaulted_record.proto"};
  decltype(&read_google<google_t>) factory = &read_google<google_t>;
  compare_defaulted_record comp{};
  std::string expected_schema{R"proto(syntax = "proto3";

message wire_models__defaulted_record {
  optional int32 count = 1;
}
)proto"};
  defaulted_select_policy select_policy{};
};

} // namespace cp

template <typename Record>
std::string round_trip_name(
  const ::testing::TestParamInfo<round_trip_case<Record>> &info) {
  return info.param.name;
}

using default_layout = protobuf_round_trip<wire_models::packet>;
TEST_P(default_layout, matches_schema_and_exchanges_google_messages) {
  expect_round_trip<default_layout>(GetParam().source);
}
INSTANTIATE_TEST_SUITE_P(values,
  default_layout,
  ::testing::Values(
    round_trip_case<wire_models::packet>{"mixed",
      wire_models::packet{-7,
        9007199254740993ULL,
        true,
        1.25f,
        -2.5,
        "field sample",
        wire_models::status::ready,
        {"Oslo", 4},
        {1, -2, 300},
        {"first", "second"},
        {{"alpha", 7}, {"beta", -1}},
        wire_models::severity::high}},
    round_trip_case<wire_models::packet>{"empty", {}}),
  round_trip_name<wire_models::packet>);

using configured_layout = protobuf_round_trip<wire_models::custom_packet>;
TEST_P(configured_layout, matches_schema_and_exchanges_google_messages) {
  expect_round_trip<configured_layout>(GetParam().source);
}
INSTANTIATE_TEST_SUITE_P(values,
  configured_layout,
  ::testing::Values(
    round_trip_case<wire_models::custom_packet>{"mixed",
      wire_models::custom_packet{7,
        99,
        {"x", 4},
        {{"y", 5}},
        {{"k", {"z", 6}}},
        omni::compat::make_optional<wire_models::custom_location>(
          wire_models::custom_location{"f", 7})}},
    round_trip_case<wire_models::custom_packet>{"empty", {}},
    round_trip_case<wire_models::custom_packet>{"multiple_entries",
      {42,
        99,
        {"Oslo", 4},
        {{"Rome", 5}, {"Paris", 6}},
        {{"first", {"Lyon", 7}}, {"second", {"Prague", 8}}},
        {}}}),
  round_trip_name<wire_models::custom_packet>);

using explicit_presence = protobuf_round_trip<wire_models::defaulted_record>;
TEST_P(explicit_presence, matches_schema_and_exchanges_google_messages) {
  expect_round_trip<explicit_presence>(GetParam().source);
}
INSTANTIATE_TEST_SUITE_P(values,
  explicit_presence,
  ::testing::Values(round_trip_case<wire_models::defaulted_record>{"zero", {0}},
    round_trip_case<wire_models::defaulted_record>{"nonzero", {12}}),
  round_trip_name<wire_models::defaulted_record>);
