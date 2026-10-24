// Standalone CLI: names, enum choices and help come from this record.
#include <iostream>
#include <map>
#include <omnirefl/cli.hpp>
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
  // Help is a successful action; parse errors remain expected's error channel.
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if ("--" == arg)
      break;
    if ("--help" == arg || "-h" == arg) {
      std::cout << "Usage: cli_mapping INPUT [PATHS...] [OPTIONS]\n"
                << omni::cli::render_help<file_cli::arguments>();
      return 0;
    }
  }
  const auto args = omni::cli::parse_cli<file_cli::arguments>(argc, argv);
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
