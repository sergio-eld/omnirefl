// Independent encoder and decoder for the C++20 guide to the C++11 mapper.
// The guide only reads its environment before starting the oracle.
#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
#  define _CRT_SECURE_NO_WARNINGS
#endif
#include "oracle.hpp"

#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>

namespace oracle {

std::vector<std::uint8_t> to_cbor(omni::compat::string_view json) {
  return nlohmann::json::to_cbor(nlohmann::json::parse(json));
}

std::string from_cbor(omni::compat::span<const std::uint8_t> bytes) {
  return nlohmann::json::from_cbor(bytes).dump();
}

// JSON text cannot distinguish a CBOR byte string from an integer array.
bool matches_measurement(omni::compat::span<const std::uint8_t> bytes,
  omni::compat::string_view fields,
  omni::compat::span<const std::uint8_t> payload) {
  auto expected = nlohmann::json::parse(fields);
  expected["payload"] =
    nlohmann::json::binary({payload.begin(), payload.end()});
  return nlohmann::json::from_cbor(bytes) == expected;
}

// The optional CTest oracle runs the guide in a dedicated working directory.
void save_cddl_examples(omni::compat::string_view input,
  omni::compat::string_view output,
  omni::compat::string_view open,
  omni::compat::span<const std::uint8_t> encoded) {
  if (!std::getenv("OMNI_CBOR_CDDL_EXAMPLES"))
    return;

  const auto save = [](const char *path, const auto &bytes) {
    std::ofstream file{path, std::ios::binary};
    file.exceptions(std::ios::failbit | std::ios::badbit);
    for (const auto byte : bytes)
      file.put(static_cast<char>(byte));
    file.close();
  };

  save("input.cddl", input);
  save("output.cddl", output);
  save("open.cddl", open);
  save("written.cbor", encoded);
  save("legacy.cbor", to_cbor(R"({"value":42})"));
  save("missing.cbor", to_cbor("{}"));
  save("conflict.cbor", to_cbor(R"({"value":42,"reading":42})"));
  save("extra.cbor", to_cbor(R"({"reading":42,"other":0})"));
  save("invalid.cbor", to_cbor(R"({"reading":"42"})"));
}

} // namespace oracle
