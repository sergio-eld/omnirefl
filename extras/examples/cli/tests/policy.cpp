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
  const int increment = 1; // Filtered state makes the record non-assignable.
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
    -> omni::compat::bool_constant<
      !decltype(secret_key)::equals(omni::data_member_meta_t<_F>{}.name())
      && !decltype(increment_key)::equals(
        omni::data_member_meta_t<_F>{}.name())> {
    return {};
  }
};

} // namespace reflected_scope

const auto input_spellings =
  std::make_tuple(std::make_pair(OMNI_META_STRING("input"),
    std::make_tuple(OMNI_META_STRING("source"), OMNI_META_STRING("in_file"))));

const auto public_policy =
  omni::mapping::record_policy
    .tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{})
    .tdm_aliases_by_name(omni::fn::constant(input_spellings));
const auto public_options = omni::fn::constant(public_policy);

const auto repeated_spellings = std::make_tuple(
  std::make_pair(OMNI_META_STRING("jobs"),
    std::make_tuple(OMNI_META_STRING("workers"),
      OMNI_META_STRING("no-worker"))),
  std::make_pair(OMNI_META_STRING("verbose"),
    std::make_tuple(OMNI_META_STRING("chatty"), OMNI_META_STRING("no-noise"))),
  std::make_pair(OMNI_META_STRING("values"),
    std::make_tuple(OMNI_META_STRING("add"))),
  std::make_pair(OMNI_META_STRING("define"),
    std::make_tuple(OMNI_META_STRING("set"))));

const auto repeated_options =
  omni::fn::constant(omni::mapping::record_policy.tdm_aliases_by_name(
    omni::fn::constant(repeated_spellings)));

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

TEST(cli_policy, aliases_share_required_state_and_filtered_short_names) {
  auto read = omni::cli::deserialize.tdm_policy(public_options);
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

TEST(cli_policy, keeps_explicit_long_aliases_literal) {
  const auto read = omni::cli::deserialize.tdm_policy(public_options);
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

TEST(cli_policy, renders_only_the_selected_canonical_layout) {
  const auto render = omni::cli::render_help.tdm_policy(public_options);
  const auto help = render(omni::type_t<models::filtered_command>{});
  const std::string expected =
    "Options:\n  -h, --help\n      Show this help.\n"
    "  -i, --input VALUE (required; also positional)\n"
    "      Input document.\n";

  EXPECT_EQ(expected, help);
}

TEST(cli_policy, shares_repeated_assignment_between_all_spellings) {
  const auto read = omni::cli::deserialize.tdm_policy(repeated_options);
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

TEST(cli_policy, prefers_literal_names_before_boolean_negation) {
  const auto read = omni::cli::deserialize.tdm_policy(repeated_options);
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

TEST(cli_policy, rejects_alias_colliding_with_normalized_field) {
  const auto aliases = omni::fn::constant(
    std::make_tuple(std::make_pair(OMNI_META_STRING("first_value"),
      std::make_tuple(OMNI_META_STRING("second-value")))));
  const auto configure = omni::fn::constant(
    omni::mapping::record_policy.tdm_aliases_by_name(aliases));
  const auto read = omni::cli::deserialize.tdm_policy(configure);
  const auto render = omni::cli::render_help.tdm_policy(configure);
  const auto result = map_args<models::spelling_targets>(read, {"tool"});
  const auto help = render(omni::type_t<models::spelling_targets>{});

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("CLI alias conflicts with --second-value", result.error());
  }

  EXPECT_FALSE(help);
  if (!help) {
    EXPECT_EQ("CLI alias conflicts with --second-value", help.error());
  }
}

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

const auto bound_checks = omni::mapping::validators_dict(
  std::make_pair(lower_key, nonnegative{}),
  std::make_pair(upper_key, nonnegative{}));

auto ordered(models::validated v)
  -> omni::compat::expected<models::validated, std::string> {
  if (v.upper_bound < v.lower_bound)
    return omni::compat::unexpected<std::string>{
      "lower bound exceeds upper bound"};
  return v;
}

const auto bound_spellings = std::make_tuple(
  std::make_pair(OMNI_META_STRING("lower_bound"),
    std::make_tuple(OMNI_META_STRING("start"))),
  std::make_pair(OMNI_META_STRING("upper_bound"),
    std::make_tuple(OMNI_META_STRING("end"))));

const auto checked_options = omni::fn::constant(omni::mapping::record_policy
    .tdm_filter_fields(
      omni::fn::default_value<reflected_scope::public_fields>{})
    .tdm_aliases_by_name(omni::fn::constant(bound_spellings))
    .tdm_validate_fields(omni::fn::constant(bound_checks))
    .tdm_finalize(omni::fn::constant(&ordered)));

TEST(cli_validation, checks_the_final_value_after_repeated_assignments) {
  const auto read = omni::cli::deserialize.tdm_policy(checked_options);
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
  const auto read = omni::cli::deserialize.tdm_policy(checked_options);
  const auto result = map_args<models::validated>(read,
    {"tool", "--start=bad", "--lower-bound=2", "--end=7"});

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("--start: invalid or out-of-range integer: bad", result.error());
  }
}

TEST(cli_validation, checks_omitted_defaults_without_running_checks_for_help) {
  const auto read = omni::cli::deserialize.tdm_policy(checked_options);
  const auto render = omni::cli::render_help.tdm_policy(checked_options);
  const auto result = map_args<models::validated>(read, {"tool"});

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("--lower-bound: negative bound", result.error());
  }

  EXPECT_TRUE(render(omni::type_t<models::validated>{}));
}

TEST(cli_validation, finalizes_the_completed_record) {
  const auto read = omni::cli::deserialize.tdm_policy(checked_options);
  const auto result =
    map_args<models::validated>(read, {"tool", "--start=9", "--end=2"});

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("lower bound exceeds upper bound", result.error());
  }
}

TEST(cli_policy, overrides_primary_name_and_defaults_only_when_omitted) {
  const auto policy =
    public_policy
      .tdm_name_overrides(omni::fn::constant(std::make_tuple(
        std::make_pair(OMNI_META_STRING("input"), OMNI_META_STRING("1_file")))))
      .tdm_defaults_by_name(omni::fn::constant(omni::mapping::defaults_dict(
        std::make_pair(OMNI_META_STRING("input"), [] {
          return std::string{"stdin"};
        }))));
  const auto read =
    omni::cli::deserialize.tdm_policy(omni::fn::constant(policy));
  const auto help = omni::cli::render_help.tdm_policy(
    omni::fn::constant(policy))(omni::type_t<models::filtered_command>{});

  EXPECT_TRUE(help);
  if (help) {
    EXPECT_NE(std::string::npos, help->find("  --1_file VALUE"));
  }

  const auto omitted = map_args<models::filtered_command>(read, {"tool"});

  EXPECT_TRUE(omitted);
  if (omitted) {
    EXPECT_EQ("stdin", omitted->input);
  }

  const auto supplied = map_args<models::filtered_command>(read,
    {"tool", "--1_file=one", "--source=two"});

  EXPECT_TRUE(supplied);
  if (supplied) {
    EXPECT_EQ("two", supplied->input);
  }

  EXPECT_FALSE(
    map_args<models::filtered_command>(read, {"tool", "--input=old"}));
}

} // namespace
