#pragma once
#include <string>

// This boundary keeps Google headers and their language requirements out of the
// C++11 mapping tests. Only the independent oracle links the Google runtime.
std::string google_encode_sample();
bool google_accepts_sample(const std::string &bytes);
