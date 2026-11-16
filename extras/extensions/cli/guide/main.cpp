/** Executable command-line mapping guide.
 * Examples use C++20 syntax for brevity; the public API supports C++11.
 * Search for TEST(suite, topic) to find each topic, or select one with
 * --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.deserialize_record - conventional argc/argv input and typed results
 *   basics.flags_and_termination - flags and positional values after --
 *   basics.optional_values - optional arguments retain absence
 *   basics.diagnostics - one error and no partial returned record
 *   basics.help - names and declaration comments as help text
 */

#include <gtest/gtest.h>

#include <omnirefl/cli.hpp>

#include <array>
#include <string>
#include <vector>

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about GTest's internal conditionals in unbraced assertion guards.
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-else"
#endif

namespace {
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

/** deserialize accepts the same argc/argv representation as main and returns
 * expected<Record, string>. A successful result owns the completed record;
 * an error result contains a diagnostic instead of a partial record. */
TEST(basics, deserialize_record) {
  const std::array argv{"tool", "data.json", "--jobs=4", "--verbose"};
  const auto result = omni::cli::deserialize(omni::type<models::command>,
    static_cast<int>(argv.size()), argv.data());
  // C++11: omni::type_t<models::command>{} replaces omni::type<...>.

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("data.json", result->input);
    EXPECT_EQ(4U, result->jobs);
    EXPECT_TRUE(result->verbose);
    EXPECT_TRUE(result->paths.empty());
  }
}

/** --flag and --no-flag select Boolean values. The -- token ends option
 * recognition; subsequent tokens are positional values even when prefixed -. */
TEST(basics, flags_and_termination) {
  const std::array argv{
    "tool", "data.json", "--verbose", "--no-verbose", "--", "--literal",
  };

  const auto result = omni::cli::deserialize(omni::type<models::command>,
    static_cast<int>(argv.size()), argv.data());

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
    static_cast<int>(absent_argv.size()), absent_argv.data());
  const auto present = omni::cli::deserialize(
    omni::type<models::optional_limit>,
    static_cast<int>(present_argv.size()), present_argv.data());

  EXPECT_TRUE(absent);
  EXPECT_TRUE(present);
  if (absent)
    EXPECT_FALSE(absent->limit);
  if (present)
    EXPECT_EQ(omni::compat::make_optional(7), present->limit);
}

/** CLI mapping stops at the first error and returns its option-qualified
 * message. It does not use JSON's warning or multi-error policies. */
TEST(basics, diagnostics) {
  const std::array argv{"tool", "data.json", "--jobs=bad"};
  const auto result = omni::cli::deserialize(omni::type<models::command>,
    static_cast<int>(argv.size()), argv.data());

  EXPECT_FALSE(result);
  if (!result)
    EXPECT_EQ("--jobs: invalid or out-of-range integer: bad", result.error());
}

/** render_help describes reflected options without consuming arguments.
 * Applications may handle a standalone -h/--help request successfully
 * before mapping. */
TEST(basics, help) {
  const auto help = omni::cli::render_help(omni::type<models::command>);

  EXPECT_NE(std::string::npos, help.find("--input VALUE"));
  EXPECT_NE(std::string::npos, help.find("Input document path."));
  EXPECT_NE(std::string::npos, help.find("-j, --jobs VALUE"));
}

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
