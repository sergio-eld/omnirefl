/** Executable command-line mapping guide.
 * This guide uses C++20. The mapper supports C++11 and later.
 * Search for TEST(suite, topic), or use --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.deserialize_record - argc/argv input and owned results
 *   basics.flags_and_termination - flags and positionals after --
 *   basics.optional_values - optional arguments retain absence
 *   basics.diagnostics - one error without a partial record
 *   basics.help - fallible help from names and declaration comments
 *
 * Advanced
 *   advanced.rename_option - rename --input while accepting older commands
 *   advanced.repeated_options - append paths and replace map entries
 *   advanced.defaults_and_filtering - supply a worker count and hide a secret
 *   advanced.validation - check individual bounds and their order
 *
 * Records are flat and default-constructible; selected fields must be writable
 * and supported by the built-in converters. Nested records, subcommands, and
 * custom converters are not implemented. Default initializer discovery has
 * the reflection core's existing limitations. Warning-bearing validator results
 * need a shared reporting contract; expected-returning checks are supported.
 */

#include <omnirefl/cli.hpp>

#include <gtest/gtest.h>

#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace models {

struct command {
  /// Input document path.
  std::string input;
  /// Number of workers.
  unsigned jobs = 1;
  /// Print progress information.
  bool verbose = false;
  /// Additional input paths.
  std::vector<std::string> paths;
};

struct optional_limit {
  /// Maximum number of items, when specified.
  omni::compat::optional<int> limit;
};

} // namespace models

/** Run `tool data.json --jobs=4 --verbose`. The first argument is the program
 * name. The required input field takes the first positional argument. Member
 * names supply long options, and each field type determines its conversion.
 *
 * In main, pass argc and argv directly. The examples below use arrays so
 * each command is visible beside its result. Before C++17, replace std::size
 * with the argument count. Before C++14, use omni::type_t<T>{}. */
TEST(basics, deserialize_record) {
  const char *argv[]{"tool", "data.json", "--jobs=4", "--verbose"};

  const omni::compat::expected result =
    omni::cli::deserialize(omni::type<models::command>, std::size(argv), argv);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("data.json", result->input);
    EXPECT_EQ(4U, result->jobs);
    EXPECT_TRUE(result->verbose);
    EXPECT_TRUE(result->paths.empty());
  }
}

/** --flag and --no-flag select Boolean values. -- ends option recognition;
 * later tokens are positional values even when prefixed with a hyphen. */
TEST(basics, flags_and_termination) {
  const char *argv[]{
    "tool",
    "data.json",
    "--verbose",
    "--no-verbose",
    "--",
    "--literal",
  };

  const omni::compat::expected result =
    omni::cli::deserialize(omni::type<models::command>, std::size(argv), argv);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_FALSE(result->verbose);
    EXPECT_EQ((std::vector<std::string>{"--literal"}), result->paths);
  }
}

/** Omitted optional fields remain empty; a supplied scalar engages them. */
TEST(basics, optional_values) {
  const char *absent_argv[]{"tool"};
  const char *present_argv[]{"tool", "--limit=7"};

  const omni::compat::expected absent = omni::cli::deserialize(
    omni::type<models::optional_limit>,
    std::size(absent_argv),
    absent_argv);
  const omni::compat::expected present = omni::cli::deserialize(
    omni::type<models::optional_limit>,
    std::size(present_argv),
    present_argv);

  EXPECT_TRUE(absent);
  EXPECT_TRUE(present);
  if (absent) {
    EXPECT_FALSE(absent->limit);
  }

  if (present) {
    EXPECT_EQ(omni::compat::make_optional(7), present->limit);
  }
}

/** Conversion errors stop parsing and return an option-qualified message.
 * The result owns either the complete record or the error string. */
TEST(basics, diagnostics) {
  const char *argv[]{"tool", "data.json", "--jobs=bad"};

  const omni::compat::expected result =
    omni::cli::deserialize(omni::type<models::command>, std::size(argv), argv);

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("--jobs: invalid or out-of-range integer: bad", result.error());
  }
}

/** For `tool --help`, render_help lists each primary option and its member
 * comment. A unique initial letter supplies a short option such as -j.
 * The application in ../main.cpp handles this request before parsing. */
TEST(basics, help) {
  const omni::compat::expected help =
    omni::cli::render_help(omni::type<models::command>);

  EXPECT_TRUE(help);
  if (!help)
    return;

  EXPECT_NE(std::string::npos, help->find("--input VALUE"));
  EXPECT_NE(std::string::npos, help->find("Input document path."));
  EXPECT_NE(std::string::npos, help->find("-j, --jobs VALUE"));
}

/** Suppose the command changes from `tool --input=data.json` to
 * `tool --document=data.json`. Existing scripts should keep working, and
 * --help should teach the new spelling.
 *
 * A record policy describes how command-line arguments map to the fields of
 * one C++ record. Use the same policy for parsing and help. The default
 * operations above still use the original field names. */
TEST(advanced, rename_option) {
  // Both tables use the C++ member name as the key. Spellings omit the
  // leading --. Before C++20, use OMNI_META_STRING("input") for the token.
  constexpr auto input = omni::nttp_string<"input">{};

  // std::tuple{pair} deduces a two-element tuple from the pair.
  // std::make_tuple keeps the pair as one element.
  constexpr auto policy = omni::mapping::record_policy_t{
    // Replace the primary name. This also changes the short option to -d.
    .name_overrides =
      std::make_tuple(std::pair{input, omni::nttp_string<"document">{}}),
    // An alias accepts an additional spelling on input only.
    .aliases_by_name = std::make_tuple(std::pair{input, std::tuple{input}}),
  };

  const omni::cli::deserialize_t read{.policy = policy};
  const omni::cli::render_help_t render{.policy = policy};

  // From C++11, use deserialize.fru_policy(policy) and
  // render_help.fru_policy(policy) instead of designated initialization.
  const char *legacy[]{"tool", "--input=data.json"};
  const char *current[]{"tool", "--document=data.json"};

  const omni::compat::expected old_result =
    read(omni::type<models::command>, std::size(legacy), legacy);

  const omni::compat::expected result =
    read(omni::type<models::command>, std::size(current), current);

  EXPECT_TRUE(old_result);
  if (old_result) {
    EXPECT_EQ("data.json", old_result->input);
  }

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("data.json", result->input);
  }

  const omni::compat::expected help = render(omni::type<models::command>);

  EXPECT_TRUE(help);
  if (help) {
    EXPECT_NE(std::string::npos, help->find("-d, --document VALUE"));
    EXPECT_EQ(std::string::npos, help->find("--input"));
  }
}

struct build_options {
  std::vector<std::string> paths;
  std::map<std::string, int> define;
  int jobs = 1;
};

/** Repeat --paths to append files. A map option takes KEY=VALUE, and a later
 * assignment replaces the same key. The last scalar value wins too, even
 * when the user switches from an alias to the primary spelling. */
TEST(advanced, repeated_options) {
  constexpr auto policy = omni::mapping::record_policy_t{
    .aliases_by_name = std::make_tuple(std::pair{omni::nttp_string<"jobs">{},
      std::tuple{omni::nttp_string<"workers">{}}}),
  };
  const omni::cli::deserialize_t read{.policy = policy};
  const char *argv[]{
    "tool",
    "--paths=one",
    "--paths=two",
    "--define=x=2",
    "--define=x=3",
    "--workers=4",
    "--jobs=5",
  };

  const omni::compat::expected result =
    read(omni::type<build_options>, std::size(argv), argv);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ((std::vector<std::string>{"one", "two"}), result->paths);
    EXPECT_EQ((std::map<std::string, int>{{"x", 3}}), result->define);
    EXPECT_EQ(5, result->jobs);
  }
}

struct worker_options {
  int jobs = 1;
  std::string secret;
};

/** Run `tool` with four workers unless the caller supplies --jobs. Keep
 * secret for the application to populate privately. A filtered field keeps
 * its initial value and has no command-line option or help entry. */
TEST(advanced, defaults_and_filtering) {
  constexpr auto policy = omni::mapping::record_policy_t{
    // Match the C++ field name. Negation keeps every field except secret.
    .filter_fields =
      !omni::fn::field_name.equals(omni::nttp_string<"secret">{}),
    // The producer runs only for an omitted option, before validation.
    .defaults_by_name =
      std::make_tuple(std::pair{omni::nttp_string<"jobs">{}, [] { return 4; }}),
  };
  const omni::cli::deserialize_t read{.policy = policy};
  const char *argv[]{"tool"};

  const omni::compat::expected result =
    read(omni::type<worker_options>, std::size(argv), argv);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(4, result->jobs);
    EXPECT_TRUE(result->secret.empty());
  }

  const char *hidden[]{"tool", "--secret=external"};

  const omni::compat::expected rejected =
    read(omni::type<worker_options>, std::size(hidden), hidden);

  EXPECT_FALSE(rejected);
  if (!rejected) {
    EXPECT_EQ("unknown option: --secret=external", rejected.error());
  }
}

struct bounds {
  int lower_bound = 0;
  int upper_bound = 10;
};

// A finalizer sees both bounds and can explain why the pair is invalid.
auto ordered(bounds v) -> omni::compat::expected<bounds, std::string> {
  if (v.upper_bound < v.lower_bound)
    return omni::compat::unexpected<std::string>{"lower exceeds upper"};
  return v;
}

/** Both bounds must be non-negative, with lower_bound <= upper_bound.
 * Validators run after parsing, so they see the last value of a repeated
 * option and any defaults. The finalizer then checks the completed record. */
TEST(advanced, validation) {
  constexpr auto policy = omni::mapping::record_policy_t{
    .validate_fields =
      std::tuple{
        std::pair{omni::nttp_string<"lower_bound">{},
          omni::fn::expect::non_negative},
        std::pair{omni::nttp_string<"upper_bound">{},
          omni::fn::expect::non_negative},
      },
    .finalize = &ordered,
  };
  const omni::cli::deserialize_t read{.policy = policy};

  // The second --lower-bound replaces -1 before non_negative runs.
  const char *argv[]{
    "tool",
    "--lower-bound=-1",
    "--lower-bound=3",
    "--upper-bound=7",
  };

  const omni::compat::expected result =
    read(omni::type<bounds>, std::size(argv), argv);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(3, result->lower_bound);
    EXPECT_EQ(7, result->upper_bound);
  }

  const char *negative[]{"tool", "--lower-bound=-1"};

  const omni::compat::expected failed =
    read(omni::type<bounds>, std::size(negative), negative);

  EXPECT_FALSE(failed);
  if (!failed) {
    EXPECT_EQ("--lower-bound: value is below the minimum", failed.error());
  }

  const char *reversed[]{"tool", "--lower-bound=9", "--upper-bound=2"};

  const omni::compat::expected invalid =
    read(omni::type<bounds>, std::size(reversed), reversed);

  EXPECT_FALSE(invalid);
  if (!invalid) {
    EXPECT_EQ("lower exceeds upper", invalid.error());
  }
}
