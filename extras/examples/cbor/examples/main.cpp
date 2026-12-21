/** This example uses C++11, the minimum standard for the CBOR mapper. */

// Reflection works with the model defined here in main.cpp. The header lets
// the tests reuse this example's document type and sample data.
#include "model.hpp"

#include <omnirefl/cbor.hpp>

#include <iostream>

int main() {
  const auto bytes = omni::cbor::serialize(cbor_models::sample());
  if (!bytes) {
    std::cerr << bytes.error() << '\n';
    return 1;
  }

  const auto value =
    omni::cbor::deserialize(omni::type_t<cbor_models::document>{}, *bytes);
  if (!value) {
    std::cerr << value.error() << '\n';
    return 1;
  }

  std::cout
    << "Encoded " << bytes->size() << " bytes: " << value->label << '\n';
}
