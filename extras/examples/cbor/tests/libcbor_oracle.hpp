#pragma once

#include <omnirefl/extensions/compat.hpp>

#include <cstdint>
#include <string>
#include <vector>

std::vector<std::uint8_t> libcbor_encode_sample();
std::string libcbor_describe(omni::compat::span<const std::uint8_t> bytes);
