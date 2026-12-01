/** Shared member-initializer defaults, using a plain string map as input.
 * Missing retries must become its declared 3, independently of JSON mapping.
 * Named visitors keep the same public reflection example usable in C++11. */
#include <omnirefl/extensions/mapping_policy.hpp>
#include <omnirefl/reflected_scope.hpp>
#include <gtest/gtest.h>

#include <map>
#include <string>

namespace {

struct settings {
  int port = 8080;
  int retries = 3;
};

// Convert supplied integer fields; absent fields use their member initializer.
struct read_integer_field {
  const std::map<std::string, std::string> &input;

  template <typename Field>
  void operator()(Field field) const {
    const auto source = this->input.find(field.name());
    field.set_value(source != this->input.end()
      ? std::stoi(source->second)
      : omni::reflected_scope::fn::from_member_initializer(field.as_meta()));
  }
};

struct read_settings {
  const std::map<std::string, std::string> &input;

  template <typename Record>
  void operator()(omni::record_binding_t<Record> record) const {
    record.accessible_data_members()
      | omni::fn::each(read_integer_field{this->input});
  }
};

TEST(mapping_policy, reads_a_string_map_with_declared_field_defaults) {
  const std::map<std::string, std::string> input{{"port", "9000"}};
  settings result{};
  // Distinguish applying the initializer from leaving the destination alone.
  result.port = -1;
  result.retries = -1;

  omni::reflected_call(read_settings{input}, result);

  EXPECT_EQ(9000, result.port);
  EXPECT_EQ(3, result.retries);
}

} // namespace
