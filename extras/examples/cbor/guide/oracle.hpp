#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oracle {

std::vector<std::uint8_t> to_cbor(std::string_view json);

std::string from_cbor(const std::vector<std::uint8_t> &bytes);

std::vector<std::uint8_t> binary_value(const std::vector<std::uint8_t> &bytes);

void save_cddl_examples(const std::string &input,
  const std::string &output,
  const std::string &open,
  const std::vector<std::uint8_t> &encoded);

} // namespace oracle
