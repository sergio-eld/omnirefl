#pragma once
#include "../model.hpp"
#include <omnirefl/extensions/compat.hpp>
#include <string>

// This boundary keeps Google headers and their language requirements out of the
// C++11 mapping tests. Only the independent oracle links the Google runtime.
std::string google_encode_sample();
omni::compat::expected<wire_models::packet, std::string> google_decode(
  const std::string &bytes);

std::string google_encode_custom();
omni::compat::expected<wire_models::custom_packet, std::string>
  google_decode_custom(const std::string &bytes);
