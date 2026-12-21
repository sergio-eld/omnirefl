/** This example uses C++11, the minimum standard for the CLI mapper. */

// Option names, enum choices and help come from the reflected record.
#include <omnirefl/cli.hpp>

#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace file_cli {

enum class operation { inspect, copy };

struct arguments {
  /// Input path to inspect or copy.
  std::string input;
  /// Number of parallel workers.
  unsigned jobs = 1;
  /// Print additional progress.
  bool verbose = false;
  /// Select inspect or copy.
  operation action = operation::inspect;
  /// Additional paths, accepted as a positional tail or repeated --paths.
  std::vector<std::string> paths;
  /// Named integer settings, repeated as --define KEY=VALUE.
  std::map<std::string, int> define;
};

} // namespace file_cli

int main(int argc, char **argv) {
  // A standalone help request is an application action. Other tokens are
  // interpreted by the mapper, so a value such as --input --help stays a value.
  if (2 == argc) {
    const std::string option = argv[1];
    if ("--help" == option || "-h" == option) {
      const auto help =
        omni::cli::render_help(omni::type_t<file_cli::arguments>{});
      if (!help) {
        std::cerr << help.error() << '\n';
        return 2;
      }

      std::cout << "Usage: cli_example INPUT [PATHS...] [OPTIONS]\n" << *help;
      return 0;
    }
  }

  const auto args =
    omni::cli::deserialize(omni::type_t<file_cli::arguments>{}, argc, argv);
  if (!args) {
    std::cerr << args.error() << '\n';
    return 2;
  }

  std::cout << args->input << ": " << args->jobs << " worker(s), "
            << args->paths.size() << " additional path(s)\n";

  if (args->verbose)
    std::cout << "verbose enabled\n";

  return 0;
}
