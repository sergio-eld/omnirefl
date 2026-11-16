#include "model.hpp"
#include <iostream>
#include <omnirefl/cbor.hpp>

int main() {
  const auto bytes = omni::cbor::serialize(cbor_models::sample());
  if (!bytes) {
    std::cerr << bytes.error() << '\n';
    return 1;
  }
  const auto value = omni::cbor::deserialize(
    omni::type_t<cbor_models::document>{},
    *bytes);
  if (!value) {
    std::cerr << value.error() << '\n';
    return 1;
  }
  std::cout << "Encoded " << bytes->size() << " bytes: " << value->label
            << '\n';
}
