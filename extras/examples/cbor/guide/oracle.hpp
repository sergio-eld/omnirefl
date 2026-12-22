#pragma once

#include <omnirefl/extensions/compat.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace oracle {

std::vector<std::uint8_t> to_cbor(omni::compat::string_view json);

std::string from_cbor(omni::compat::span<const std::uint8_t> bytes);

bool matches_measurement(omni::compat::span<const std::uint8_t> bytes,
  omni::compat::string_view fields,
  omni::compat::span<const std::uint8_t> payload);

void save_cddl_examples(omni::compat::string_view input,
  omni::compat::string_view output,
  omni::compat::string_view open,
  omni::compat::span<const std::uint8_t> encoded);

} // namespace oracle
