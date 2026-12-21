#pragma once

/** C++11 model shared by the standalone example and interoperability tests. */

#include <map>
#include <string>
#include <vector>

namespace cbor_models {

enum class phase { waiting = 0, complete = 3 };

struct position {
  int row;
  int column;
};

struct document {
  int id;
  std::string label;
  bool active;
  double reading;
  phase state;
  position origin;
  std::vector<int> samples;
  std::map<std::string, int> counts;
};

inline document sample() {
  return {-7,
    "CBOR sample",
    true,
    1.5,
    phase::complete,
    {4, -2},
    {1, -2, 300},
    {{"x", 2}, {"y", -3}}};
}

} // namespace cbor_models
