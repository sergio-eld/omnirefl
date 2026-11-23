/** Executable command-line mapping guide.
 * Examples use C++20; the public interface supports C++11 and later.
 * Search for TEST(suite, topic), or use --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.deserialize_record - argc/argv input and owned results
 *   basics.flags_and_termination - flags and positionals after --
 *   basics.optional_values - optional arguments retain absence
 *   basics.diagnostics - one error without a partial record
 *   basics.help - fallible help from names and declaration comments
 * Advanced
 *   advanced.shared_strategy - filtering and literal long-option aliases
 *   advanced.aliases_and_repetition - shared assignment and positional state
 *   advanced.validation - final field values and record relationships
 *
 * Records are flat and default-constructible; selected fields must be writable
 * and supported by the built-in converters. Nested records, subcommands, and
 * custom converters are not implemented. Default initializer discovery has
 * the reflection core's existing limitations. Warning-bearing validator results
 * need a shared reporting contract; expected-returning checks are supported.
 */

#include <omnirefl/cli.hpp>

#include <gtest/gtest.h>

#include <array>
#include <map>
#include <string>
#include <string_view>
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

/** deserialize accepts C main's argc/argv representation and returns an owned
 * record or diagnostic string. Input argument storage is borrowed only during
 * the call. Before C++14, replace omni::type<T> with omni::type_t<T>{}. */
TEST(basics, deserialize_record) {
  const std::array argv{"tool", "data.json", "--jobs=4", "--verbose"};
  // Before C++17: std::array<const char *, 4>{{...}}.
  const auto result = omni::cli::deserialize(omni::type<models::command>,
    static_cast<int>(argv.size()),
    argv.data());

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
  const std::array argv{
    "tool",
    "data.json",
    "--verbose",
    "--no-verbose",
    "--",
    "--literal",
  };
  const auto result = omni::cli::deserialize(omni::type<models::command>,
    static_cast<int>(argv.size()),
    argv.data());

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_FALSE(result->verbose);
    EXPECT_EQ((std::vector<std::string>{"--literal"}), result->paths);
  }
}

/** Omitted optional fields remain empty; a supplied scalar engages them. */
TEST(basics, optional_values) {
  const std::array absent_argv{"tool"};
  const std::array present_argv{"tool", "--limit=7"};
  const auto absent = omni::cli::deserialize(omni::type<models::optional_limit>,
    static_cast<int>(absent_argv.size()),
    absent_argv.data());
  const auto present =
    omni::cli::deserialize(omni::type<models::optional_limit>,
      static_cast<int>(present_argv.size()),
      present_argv.data());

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
 * A later occurrence does not repair malformed input. The mapper does not use
 * JSON's warning or multi-error policies. */
TEST(basics, diagnostics) {
  const std::array argv{"tool", "data.json", "--jobs=bad"};
  const auto result = omni::cli::deserialize(omni::type<models::command>,
    static_cast<int>(argv.size()),
    argv.data());

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("--jobs: invalid or out-of-range integer: bad", result.error());
  }
}

/** render_help returns expected<string, string> and checks the same option
 * layout as deserialization. Applications can handle standalone -h/--help
 * requests before mapping, as shown in examples/main.cpp. */
TEST(basics, help) {
  const auto help = omni::cli::render_help(omni::type<models::command>);
  EXPECT_TRUE(help);
  if (!help)
    return;

  EXPECT_NE(std::string::npos, help->find("--input VALUE"));
  EXPECT_NE(std::string::npos, help->find("Input document path."));
  EXPECT_NE(std::string::npos, help->find("-j, --jobs VALUE"));
}

namespace public_view {

using namespace std::string_view_literals;

struct command {
  std::string input_path;
  std::string token;
  std::vector<std::string> paths;
  std::map<std::string, int> define;
  int jobs = 1;
};

namespace reflected_scope {

constexpr auto public_fields = //
  []<typename _F>(omni::data_member_meta_t<_F>) {
    return std::bool_constant< //
      std::string_view{omni::data_member_meta_t<_F>{}.name()} != "token">{};
  };

} // namespace reflected_scope

constexpr auto strategy =
  omni::mapping::record_strategy
    .tdm_filter_fields([](auto) { return reflected_scope::public_fields; })
    .tdm_aliases_by_name([](auto) {
      // Before C++17, use std::make_tuple and compat::string_view.
      return omni::mapping::aliases_dict(
        std::tuple{"input_path"sv, "source"sv, "in_file"sv},
        std::tuple{"paths"sv, "files"sv},
        std::tuple{"define"sv, "set"sv},
        std::tuple{"jobs"sv, "workers"sv});
    });

} // namespace public_view

/** Flat CLI mapping binds the shared record strategy directly in .strategy.
 * C++20 designated initialization configures both operations below.
 * .tdm_strategy(updater) supplies the functional form across C++11 and later:
 *
 * struct use_public_strategy {
 *   auto operator()(const omni::mapping::record_strategy_t<> &) const
 *     -> decltype(public_view::strategy) { return public_view::strategy; }
 * };
 * const auto read = omni::cli::deserialize.tdm_strategy(use_public_strategy{});
 *
 * Before C++14, use named filter/updater structs too; tests/strategy.cpp has
 * complete C++11 equivalents with typed name tokens for constant predicates.
 * Alias groups identify fields by original C++ names. Explicit spellings stay
 * literal, without leading --; only canonical names convert underscores to
 * hyphens. Borrowed strategy names must outlive their configured operations.
 * Help stays canonical-only, and filtering precedes short-name selection. */
TEST(advanced, shared_strategy) {
  const omni::cli::deserialize_t read{.strategy = public_view::strategy};
  const omni::cli::render_help_t render{.strategy = public_view::strategy};
  const std::array argv{"tool", "--in_file=report.txt", "--workers=3"};
  const auto result = read(omni::type<public_view::command>,
    static_cast<int>(argv.size()),
    argv.data());

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("report.txt", result->input_path);
    EXPECT_EQ("", result->token);
    EXPECT_EQ(3, result->jobs);
  }
  const auto help = render(omni::type<public_view::command>);
  EXPECT_TRUE(help);
  if (help) {
    EXPECT_NE(std::string::npos, help->find("--input-path VALUE"));
    EXPECT_EQ(std::string::npos, help->find("--in_file"));
    EXPECT_EQ(std::string::npos, help->find("--token"));
  }
}

/** All accepted spellings address the same option row: requiredness and
 * positional slots are unchanged. Scalar values use the last occurrence,
 * vectors append, and duplicate map keys replace their earlier values.
 * Explicit aliases do not create additional one-letter options.
 * Literal long spellings are tried before synthesized --no- flag negation. */
TEST(advanced, aliases_and_repetition) {
  const auto read = omni::cli::deserialize.tdm_strategy(
    [](auto) { return public_view::strategy; });
  const std::array argv{"tool",
    "report.txt",
    "--files=one",
    "--paths=two",
    "--set=x=2",
    "--define=x=3",
    "--workers=4",
    "--jobs=5"};
  const auto result = read(omni::type<public_view::command>,
    static_cast<int>(argv.size()),
    argv.data());

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("report.txt", result->input_path);
    EXPECT_EQ((std::vector<std::string>{"one", "two"}), result->paths);
    EXPECT_EQ((std::map<std::string, int>{{"x", 3}}), result->define);
    EXPECT_EQ(5, result->jobs);
  }
}

namespace validation {

using namespace std::string_view_literals;

struct bounds {
  int lower_bound = 0;
  int upper_bound = 10;
};

auto nonnegative(int v) -> omni::compat::expected<int, std::string> {
  if (v < 0)
    return omni::compat::unexpected<std::string>{"negative bound"};
  return v;
}

auto ordered(bounds v) -> omni::compat::expected<bounds, std::string> {
  if (v.upper_bound < v.lower_bound)
    return omni::compat::unexpected<std::string>{"lower exceeds upper"};
  return v;
}

constexpr auto strategy = omni::mapping::record_strategy
                            .tdm_validate_fields([](auto) {
                              return std::tuple{
                                std::tuple{"lower_bound"sv, &nonnegative},
                                std::tuple{"upper_bound"sv, &nonnegative},
                              };
                            })
                            .tdm_finalize([](auto) { return ordered; });

} // namespace validation

/** Shared value-preserving validators return expected<T, Error>; string-like
 * errors become owned diagnostics. They see final values and omitted defaults
 * after successful parsing, so a replaced value does not fail a predicate.
 * Finalizers check relationships in the completed record. Missing-required and
 * conversion errors still stop parsing first. Help does not run these checks.
 */
TEST(advanced, validation) {
  const auto read = omni::cli::deserialize.tdm_strategy(
    [](auto) { return validation::strategy; });
  const std::array argv{"tool",
    "--lower-bound=-1",
    "--lower-bound=3",
    "--upper-bound=7"};
  const auto result = read(omni::type<validation::bounds>,
    static_cast<int>(argv.size()),
    argv.data());
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(3, result->lower_bound);
    EXPECT_EQ(7, result->upper_bound);
  }

  const std::array reversed{"tool", "--lower-bound=9", "--upper-bound=2"};
  const auto invalid = read(omni::type<validation::bounds>,
    static_cast<int>(reversed.size()),
    reversed.data());
  EXPECT_FALSE(invalid);
  if (!invalid) {
    EXPECT_EQ("lower exceeds upper", invalid.error());
  }
}
