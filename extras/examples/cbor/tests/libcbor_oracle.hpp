#pragma once

#include <cstdint>
#include <string>
#include <vector>

std::vector<std::uint8_t> libcbor_encode_sample();
std::string libcbor_describe(const std::vector<std::uint8_t> &bytes);
