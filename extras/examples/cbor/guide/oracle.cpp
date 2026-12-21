// Independent encoder and decoder for the C++20 guide to the C++11 mapper.
#include "oracle.hpp"

#include <nlohmann/json.hpp>

namespace oracle {

std::vector<std::uint8_t> to_cbor(std::string_view json) {
  return nlohmann::json::to_cbor(nlohmann::json::parse(json));
}

std::string from_cbor(const std::vector<std::uint8_t> &bytes) {
  return nlohmann::json::from_cbor(bytes).dump();
}

// JSON text cannot distinguish a CBOR byte string from an integer array.
std::vector<std::uint8_t> binary_value(const std::vector<std::uint8_t> &bytes) {
  return nlohmann::json::from_cbor(bytes).at("value").get_binary();
}

} // namespace oracle
