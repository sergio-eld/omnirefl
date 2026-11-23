#include <omnirefl/cli.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace {

namespace models {

struct filtered_command {
  /// Input document.
  std::string input;
  int increment = 1;
  int *secret; // Intentionally unsupported; filtering must precede conversion.
};

struct repeated {
  int jobs = 1;
  bool verbose = false;
  std::vector<int> values;
  std::map<std::string, int> define;
  bool cache = true;
  bool no_cache = false;
};

struct spelling_targets {
  int first_value = 1;
  int second_value = 2;
};

struct validated {
  int lower_bound = -1; // An omitted default is checked by the field validator.
  int upper_bound = 10;
  std::vector<int> samples;
};

} // namespace models

namespace reflected_scope {

const auto secret_key = OMNI_META_STRING("secret");
const auto increment_key = OMNI_META_STRING("increment");

struct public_fields {
  // A temporary public wrapper supplies the constant name in C++11.
  template <typename _F>
  constexpr auto operator()(omni::data_member_meta_t<_F>) const
    -> omni::compat::bool_constant<!decltype(secret_key)::equals(
                                     omni::data_member_meta_t<_F>{}.name())
      && !decltype(increment_key)::equals(
        omni::data_member_meta_t<_F>{}.name())> {
    return {};
  }
};

} // namespace reflected_scope

const auto input_spellings = omni::mapping::aliases_dict(
  std::make_tuple(omni::compat::string_view{"input"},
    omni::compat::string_view{"source"},
    omni::compat::string_view{"in_file"}));

auto input_aliases(const std::tuple<> &) -> decltype(input_spellings) {
  return input_spellings;
}

auto public_options(const omni::mapping::record_strategy_t<> &s) -> decltype(s
    .tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{})
    .tdm_aliases_by_name(input_aliases)) {
  return s
    .tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{})
    .tdm_aliases_by_name(input_aliases);
}

const auto repeated_spellings =
  omni::mapping::aliases_dict(std::make_tuple(omni::compat::string_view{"jobs"},
                                omni::compat::string_view{"workers"},
                                omni::compat::string_view{"no-worker"}),
    std::make_tuple(omni::compat::string_view{"verbose"},
      omni::compat::string_view{"chatty"},
      omni::compat::string_view{"no-noise"}),
    std::make_tuple(omni::compat::string_view{"values"},
      omni::compat::string_view{"add"}),
    std::make_tuple(omni::compat::string_view{"define"},
      omni::compat::string_view{"set"}));

auto repeated_aliases(const std::tuple<> &) -> decltype(repeated_spellings) {
  return repeated_spellings;
}

auto repeated_options(const omni::mapping::record_strategy_t<> &s)
  -> decltype(s.tdm_aliases_by_name(repeated_aliases)) {
  return s.tdm_aliases_by_name(repeated_aliases);
}

// Adapt owned test arguments at the public C argc/argv boundary.
template <typename Record, typename Parser>
auto map_args(const Parser &parse, const std::vector<std::string> &args)
  -> omni::compat::expected<Record, std::string> {
  std::vector<const char *> argv;
  std::transform(args.begin(),
    args.end(),
    std::back_inserter(argv),
    [](const std::string &arg) { return arg.c_str(); });
  return parse(omni::type_t<Record>{},
    static_cast<int>(argv.size()),
    argv.data());
}

TEST(cli_strategy, aliases_share_required_state_and_filtered_short_names) {
  auto read = omni::cli::deserialize.tdm_strategy(public_options);
  const auto copied = read;
  const auto result = map_args<models::filtered_command>(copied,
    {"tool", "--source", "report.txt"});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("report.txt", result->input);
    EXPECT_EQ(1, result->increment);
    EXPECT_EQ(nullptr, result->secret);
  }
  const auto short_form =
    map_args<models::filtered_command>(read, {"tool", "-i", "short.txt"});
  EXPECT_TRUE(short_form);
  if (short_form) {
    EXPECT_EQ("short.txt", short_form->input);
  }
  const auto alias_short =
    map_args<models::filtered_command>(read, {"tool", "-s", "report.txt"});
  EXPECT_FALSE(alias_short);
  if (!alias_short) {
    EXPECT_EQ("unknown short option: -s", alias_short.error());
  }
}

TEST(cli_strategy, keeps_explicit_long_aliases_literal) {
  const auto read = omni::cli::deserialize.tdm_strategy(public_options);
  const auto literal =
    map_args<models::filtered_command>(read, {"tool", "--in_file=report.txt"});
  EXPECT_TRUE(literal);
  if (literal) {
    EXPECT_EQ("report.txt", literal->input);
  }
  const auto normalized =
    map_args<models::filtered_command>(read, {"tool", "--in-file=report.txt"});
  EXPECT_FALSE(normalized);
  if (!normalized) {
    EXPECT_EQ("unknown option: --in-file=report.txt", normalized.error());
  }
}

TEST(cli_strategy, renders_only_the_selected_canonical_layout) {
  const auto render = omni::cli::render_help.tdm_strategy(public_options);
  const auto help = render(omni::type_t<models::filtered_command>{});
  const std::string expected =
    "Options:\n  -h, --help\n      Show this help.\n"
    "  -i, --input VALUE (required; also positional)\n"
    "      Input document.\n";
  EXPECT_EQ(expected, help);
}

TEST(cli_strategy, shares_repeated_assignment_between_all_spellings) {
  const auto read = omni::cli::deserialize.tdm_strategy(repeated_options);
  const auto result = map_args<models::repeated>(read,
    {"tool",
      "--workers=2",
      "--jobs=3",
      "--add=1",
      "--values=2",
      "--add=3",
      "--set=x=2",
      "--define=x=3"});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(3, result->jobs);
    EXPECT_EQ((std::vector<int>{1, 2, 3}), result->values);
    EXPECT_EQ((std::map<std::string, int>{{"x", 3}}), result->define);
  }
}

TEST(cli_strategy, prefers_literal_names_before_boolean_negation) {
  const auto read = omni::cli::deserialize.tdm_strategy(repeated_options);
  const auto result = map_args<models::repeated>(read,
    {"tool", "--no-cache", "--no-noise", "--no-chatty", "--no-worker=6"});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_TRUE(result->no_cache);
    EXPECT_TRUE(result->cache);
    EXPECT_FALSE(result->verbose);
    EXPECT_EQ(6, result->jobs);
  }
}

struct alias_entry {
  std::string key;
  std::string alias;

  auto operator()(const std::tuple<> &) const
    -> std::tuple<std::tuple<std::string, std::string>> {
    return {std::make_tuple(this->key, this->alias)};
  }
};

struct alias_options {
  std::string key;
  std::string alias;

  template <typename Strategy>
  auto operator()(const Strategy &s) const
    -> decltype(s.tdm_aliases_by_name(alias_entry{this->key, this->alias})) {
    return s.tdm_aliases_by_name(alias_entry{this->key, this->alias});
  }
};

struct invalid_alias {
  std::string name; // Individually launchable table condition.
  std::string key; // Original C++ member name.
  std::string alias; // Literal accepted long-option spelling.
  std::string error; // Reported configuration error in parsing and help.
};

class cli_alias_layout: public testing::TestWithParam<invalid_alias> {};

TEST_P(cli_alias_layout, rejects_invalid_tables_in_parsing_and_help) {
  const auto &row = GetParam();
  const auto read =
    omni::cli::deserialize.tdm_strategy(alias_options{row.key, row.alias});
  const auto render =
    omni::cli::render_help.tdm_strategy(alias_options{row.key, row.alias});
  const auto result = map_args<models::spelling_targets>(read, {"tool"});
  const auto help = render(omni::type_t<models::spelling_targets>{});
  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ(row.error, result.error());
  }
  EXPECT_FALSE(help);
  if (!help) {
    EXPECT_EQ(row.error, help.error());
  }
}

INSTANTIATE_TEST_SUITE_P(configuration,
  cli_alias_layout,
  testing::Values(
    invalid_alias{"Empty", "first_value", "", "invalid CLI alias name"},
    invalid_alias{"LeadingDashes",
      "first_value",
      "--legacy",
      "invalid CLI alias name"},
    invalid_alias{"Equals",
      "first_value",
      "legacy=value",
      "invalid CLI alias name"},
    invalid_alias{"Whitespace",
      "first_value",
      "old value",
      "invalid CLI alias name"},
    invalid_alias{"EmbeddedNull",
      "first_value",
      std::string{"old\0name", 8},
      "invalid CLI alias name"},
    invalid_alias{"ReservedHelp",
      "first_value",
      "help",
      "reserved CLI alias name: help"},
    invalid_alias{"OtherDisplayedName",
      "first_value",
      "second-value",
      "CLI alias conflicts with a canonical option name"},
    invalid_alias{"OwnDisplayedName",
      "first_value",
      "first-value",
      "CLI alias conflicts with a canonical option name"},
    invalid_alias{"UnknownField",
      "missing",
      "legacy",
      "invalid record strategy names"},
    invalid_alias{"CanonicalCppName",
      "first_value",
      "second_value",
      "invalid record strategy names"}),
  [](const testing::TestParamInfo<invalid_alias> &row) {
    return row.param.name;
  });

struct nonnegative {
  template <typename T>
  auto operator()(T v) const -> omni::compat::expected<T, std::string> {
    if (v < 0)
      return omni::compat::unexpected<std::string>{"negative bound"};
    return v;
  }
};

const auto lower_key = OMNI_META_STRING("lower_bound");
const auto upper_key = OMNI_META_STRING("upper_bound");

auto bound_checks(const std::tuple<> &)
  -> decltype(std::make_tuple(std::make_tuple(lower_key, nonnegative{}),
    std::make_tuple(upper_key, nonnegative{}))) {
  return std::make_tuple(std::make_tuple(lower_key, nonnegative{}),
    std::make_tuple(upper_key, nonnegative{}));
}

auto ordered(models::validated v)
  -> omni::compat::expected<models::validated, std::string> {
  if (v.upper_bound < v.lower_bound)
    return omni::compat::unexpected<std::string>{
      "lower bound exceeds upper bound"};
  return v;
}

auto bound_finalizer(const omni::fn::identity &) -> decltype(&ordered) {
  return &ordered;
}

const auto bound_spellings = omni::mapping::aliases_dict(
  std::make_tuple(omni::compat::string_view{"lower_bound"},
    omni::compat::string_view{"start"}),
  std::make_tuple(omni::compat::string_view{"upper_bound"},
    omni::compat::string_view{"end"}));

auto bound_aliases(const std::tuple<> &) -> decltype(bound_spellings) {
  return bound_spellings;
}

auto checked_options(const omni::mapping::record_strategy_t<> &s)
  -> decltype(s.tdm_aliases_by_name(bound_aliases)
      .tdm_validate_fields(bound_checks)
      .tdm_finalize(bound_finalizer)) {
  return s.tdm_aliases_by_name(bound_aliases)
    .tdm_validate_fields(bound_checks)
    .tdm_finalize(bound_finalizer);
}

TEST(cli_validation, checks_the_final_value_after_repeated_assignments) {
  const auto read = omni::cli::deserialize.tdm_strategy(checked_options);
  const auto result = map_args<models::validated>(read,
    {"tool", "--start=-1", "--lower-bound=2", "--end=7"});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(2, result->lower_bound);
    EXPECT_EQ(7, result->upper_bound);
    EXPECT_TRUE(result->samples.empty());
  }
}

TEST(cli_validation, keeps_conversion_errors_immediate) {
  const auto read = omni::cli::deserialize.tdm_strategy(checked_options);
  const auto result = map_args<models::validated>(read,
    {"tool", "--start=bad", "--lower-bound=2", "--end=7"});
  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("--start: invalid or out-of-range integer: bad", result.error());
  }
}

TEST(cli_validation, checks_omitted_defaults_without_running_checks_for_help) {
  const auto read = omni::cli::deserialize.tdm_strategy(checked_options);
  const auto render = omni::cli::render_help.tdm_strategy(checked_options);
  const auto result = map_args<models::validated>(read, {"tool"});
  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("--lower-bound: negative bound", result.error());
  }
  EXPECT_TRUE(render(omni::type_t<models::validated>{}));
}

TEST(cli_validation, finalizes_the_completed_record) {
  const auto read = omni::cli::deserialize.tdm_strategy(checked_options);
  const auto result =
    map_args<models::validated>(read, {"tool", "--start=9", "--end=2"});
  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("lower bound exceeds upper bound", result.error());
  }
}

auto legacy_name(omni::compat::string_view name)
  -> omni::compat::optional<omni::compat::string_view> {
  if ("old" == name)
    return omni::compat::string_view{"jobs"};
  return omni::compat::nullopt;
}

auto opaque_aliases(const std::tuple<> &) -> decltype(&legacy_name) {
  return &legacy_name;
}

auto opaque_options(const omni::mapping::record_strategy_t<> &s)
  -> decltype(s.tdm_aliases_by_name(opaque_aliases)) {
  return s.tdm_aliases_by_name(opaque_aliases);
}

TEST(cli_strategy, accepts_an_opaque_resolver_without_inventing_help_rows) {
  const auto read = omni::cli::deserialize.tdm_strategy(opaque_options);
  const auto render = omni::cli::render_help.tdm_strategy(opaque_options);
  const auto result = map_args<models::repeated>(read, {"tool", "--old=4"});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(4, result->jobs);
  }
  const auto help = render(omni::type_t<models::repeated>{});
  EXPECT_TRUE(help);
  if (help) {
    EXPECT_NE(std::string::npos, help->find("--jobs VALUE"));
    EXPECT_EQ(std::string::npos, help->find("--old"));
  }
}

} // namespace
