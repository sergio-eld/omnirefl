#include <omnirefl/cli.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace {
namespace cli_models {

enum class action { inspect, copy };

struct arguments {
  /// Input path.
  std::string input;
  /// Worker count.
  unsigned jobs = 1;
  /// Verbose output.
  bool verbose = false;
  /// Quiet output.
  bool quiet = false;
  /// Operation: inspect or copy.
  action operation = action::inspect;
  /// Additional input paths.
  std::vector<std::string> paths;
  /// Named integer settings.
  std::map<std::string, int> define;
};

struct signed_number {
  int value;
};

struct optional_number {
  omni::compat::optional<int> limit;
};

struct bits {
  unsigned level : 2;
};

struct real_number {
  float value;
};

struct invalid_name {
  int _value;
};

struct reserved_name {
  bool help;
};

struct ambiguous {
  int limit = 1;
  int load = 2;
};

} // namespace cli_models

template <typename Record>
omni::compat::expected<Record, std::string> parse(
  const std::vector<std::string> &args) {
  std::vector<const char *> argv;
  std::transform(args.begin(),
    args.end(),
    std::back_inserter(argv),
    [](const std::string &arg) { return arg.c_str(); });
  return omni::cli::deserialize(omni::type_t<Record>{},
    static_cast<int>(argv.size()),
    argv.data());
}

TEST(cli_mapping, maps_named_values_flags_and_enum_names) {
  const auto result = parse<cli_models::arguments>(
    {"tool", "input.txt", "--jobs=3", "--verbose", "--operation", "copy"});

  EXPECT_TRUE(result) << (result ? "" : result.error());
  if (result) {
    EXPECT_EQ("input.txt", result->input);
    EXPECT_EQ(3U, result->jobs);
    EXPECT_TRUE(result->verbose);
    EXPECT_EQ(cli_models::action::copy, result->operation);
  }
}

TEST(cli_mapping, preserves_defaults_and_collects_a_positional_tail) {
  const auto result =
    parse<cli_models::arguments>({"tool", "first", "second", "third"});

  EXPECT_TRUE(result) << (result ? "" : result.error());
  if (result) {
    EXPECT_EQ("first", result->input);
    EXPECT_EQ(1U, result->jobs);
    EXPECT_EQ(cli_models::action::inspect, result->operation);
    EXPECT_FALSE(result->verbose);
    EXPECT_EQ((std::vector<std::string>{"second", "third"}), result->paths);
  }
}

TEST(cli_mapping, accepts_grouped_short_flags_and_attached_values) {
  const auto result = parse<cli_models::arguments>({"tool", "input", "-qvj4"});

  EXPECT_TRUE(result) << (result ? "" : result.error());
  if (result) {
    EXPECT_TRUE(result->quiet);
    EXPECT_TRUE(result->verbose);
    EXPECT_EQ(4U, result->jobs);
  }
}

TEST(cli_mapping, appends_vectors_and_replaces_repeated_map_keys) {
  const auto result = parse<cli_models::arguments>({"tool",
    "input",
    "--paths",
    "one",
    "-p",
    "two",
    "--define",
    "x=2",
    "--define",
    "x=3",
    "--define",
    "y=-4"});

  EXPECT_TRUE(result) << (result ? "" : result.error());
  if (result) {
    EXPECT_EQ((std::vector<std::string>{"one", "two"}), result->paths);
    EXPECT_EQ((std::map<std::string, int>{{"x", 3}, {"y", -4}}),
      result->define);
  }
}

TEST(cli_mapping, supports_explicit_false_and_option_termination) {
  const auto result = parse<cli_models::arguments>(
    {"tool", "--verbose", "--no-verbose", "--verbose=false", "--", "--input"});

  EXPECT_TRUE(result) << (result ? "" : result.error());
  if (result) {
    EXPECT_FALSE(result->verbose);
    EXPECT_EQ("--input", result->input);
  }
}

TEST(cli_mapping, accepts_negative_positionals_and_signed_limits) {
  const auto low = parse<cli_models::signed_number>(
    {"tool", std::to_string((std::numeric_limits<int>::min)())});
  const auto high = parse<cli_models::signed_number>(
    {"tool", std::to_string((std::numeric_limits<int>::max)())});

  EXPECT_TRUE(low);
  EXPECT_TRUE(high);
  if (low) {
    EXPECT_EQ((std::numeric_limits<int>::min)(), low->value);
  }

  if (high) {
    EXPECT_EQ((std::numeric_limits<int>::max)(), high->value);
  }
}

TEST(cli_mapping, maps_optional_values_without_making_them_required) {
  const auto empty = parse<cli_models::optional_number>({"tool"});
  const auto present =
    parse<cli_models::optional_number>({"tool", "--limit=7"});

  EXPECT_TRUE(empty);
  EXPECT_TRUE(present);
  if (empty) {
    EXPECT_FALSE(empty->limit);
  }

  if (present) {
    EXPECT_EQ(omni::compat::make_optional(7), present->limit);
  }
}

TEST(cli_mapping, rejects_ambiguous_short_aliases_but_accepts_long_names) {
  const auto short_form = parse<cli_models::ambiguous>({"tool", "-l3"});
  const auto long_form = parse<cli_models::ambiguous>({"tool", "--limit=3"});

  EXPECT_FALSE(short_form);
  EXPECT_TRUE(long_form);
  if (long_form) {
    EXPECT_EQ(3, long_form->limit);
  }
}

TEST(cli_mapping, help_uses_declaration_documentation) {
  const auto help =
    omni::cli::render_help(omni::type_t<cli_models::arguments>{});

  EXPECT_TRUE(help);
  if (!help)
    return;

  EXPECT_NE(std::string::npos, help->find("--input VALUE"));
  EXPECT_NE(std::string::npos, help->find("Input path."));
  EXPECT_NE(std::string::npos, help->find("-j, --jobs VALUE"));
  EXPECT_NE(std::string::npos, help->find("--help"));
}

TEST(cli_mapping, rejects_bitfield_truncation) {
  const auto valid = parse<cli_models::bits>({"tool", "3"});
  const auto invalid = parse<cli_models::bits>({"tool", "4"});

  EXPECT_TRUE(valid);
  if (!valid)
    return;

  EXPECT_EQ(3U, valid->level);
  EXPECT_FALSE(invalid);
  if (!invalid) {
    EXPECT_EQ("level: cannot represent 4 in 2 bits", invalid.error());
  }

  const auto policy = omni::mapping::record_policy.tdm_defaults_by_name(
    omni::fn::constant(std::make_tuple(
      std::make_pair(OMNI_META_STRING("level"), [] { return 4U; }))));
  const auto read =
    omni::cli::deserialize.tdm_policy(omni::fn::constant(policy));
  const auto omitted = read(omni::type_t<cli_models::bits>{}, 0, nullptr);

  EXPECT_FALSE(omitted);
  if (!omitted) {
    EXPECT_EQ("--level: cannot represent 4 in 2 bits", omitted.error());
  }
}

TEST(cli_mapping, validates_floating_values) {
  const auto valid = parse<cli_models::real_number>({"tool", "-2.5"});

  EXPECT_TRUE(valid);
  if (!valid)
    return;

  EXPECT_FLOAT_EQ(-2.5, valid->value);
  EXPECT_FALSE(parse<cli_models::real_number>({"tool", "nan"}));
  EXPECT_FALSE(parse<cli_models::real_number>({"tool", "1e9999"}));
  EXPECT_FALSE(parse<cli_models::real_number>({"tool", "1e-100"}));
  EXPECT_FALSE(parse<cli_models::real_number>({"tool", "1.5x"}));
}

TEST(cli_mapping, rejects_invalid_argv) {
  const auto type = omni::type_t<cli_models::signed_number>{};
  const auto missing = omni::cli::deserialize(type, 1, nullptr);

  EXPECT_FALSE(missing);
  if (!missing) {
    EXPECT_EQ("invalid argc/argv", missing.error());
  }

  const char *args[] = {"tool", nullptr};
  const auto null_arg = omni::cli::deserialize(type, 2, args);

  EXPECT_FALSE(null_arg);
  if (!null_arg) {
    EXPECT_EQ("null argument", null_arg.error());
  }
}

TEST(cli_mapping, rejects_names_that_conflict_with_unix_option_syntax) {
  const auto invalid =
    omni::cli::render_help(omni::type_t<cli_models::invalid_name>{});

  EXPECT_FALSE(invalid);
  if (!invalid) {
    EXPECT_EQ("invalid CLI field name: -value", invalid.error());
  }

  const auto reserved =
    omni::cli::render_help(omni::type_t<cli_models::reserved_name>{});

  EXPECT_FALSE(reserved);
  if (!reserved) {
    EXPECT_EQ("reserved CLI field name: help", reserved.error());
  }
}

struct invalid_cli {
  std::vector<std::string> args;
  std::string error;
};
class cli_rejections: public testing::TestWithParam<invalid_cli> {};
TEST_P(cli_rejections, reports_invalid_input_without_a_partial_record) {
  const auto result = parse<cli_models::arguments>(GetParam().args);

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_NE(std::string::npos, result.error().find(GetParam().error))
      << result.error();
  }
}

INSTANTIATE_TEST_SUITE_P(unix_arguments,
  cli_rejections,
  testing::Values(invalid_cli{{"tool"}, "missing required argument: --input"},
    invalid_cli{{"tool", "input", "--unknown"}, "unknown option"},
    invalid_cli{{"tool", "input", "--jobs"}, "missing value"},
    invalid_cli{{"tool", "input", "--jobs=-1"}, "out-of-range integer"},
    invalid_cli{{"tool", "input", "--jobs=429496729600"},
      "out-of-range integer"},
    invalid_cli{{"tool", "input", "--jobs=3oops"}, "out-of-range integer"},
    invalid_cli{{"tool", "input", "--jobs="}, "expected an integer"},
    invalid_cli{{"tool", "input", "--operation=unknown"}, "unknown enum value"},
    invalid_cli{{"tool", "input", "--define=bad"}, "KEY=VALUE"},
    invalid_cli{{"tool", "input", "--verbose=perhaps"}, "true or false"},
    invalid_cli{{"tool", "input", "--no-verbose=1"},
      "negated flag takes no value: --no-verbose=1"},
    invalid_cli{{"tool", "input", "--no-jobs"}, "unknown option"}));

} // namespace
