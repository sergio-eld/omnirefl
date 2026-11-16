#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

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
inline packet sample() {
  return {-7,
    9007199254740993ULL,
    true,
    1.25f,
    -2.5,
    "field sample",
    status::ready,
    {"Oslo", 4},
    {1, -2, 300},
    {"first", "second"},
    {{"alpha", 7}, {"beta", -1}},
    severity::high,
  };
}
} // namespace wire_models
