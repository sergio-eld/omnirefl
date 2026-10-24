#include "../model.hpp"
#include <iostream>
#include <omnirefl/protobuf.hpp>

int main() {
  // The same public record defines the wire mapping and its proto3 schema.
  std::cout << omni::protobuf::render_proto<wire_models::packet>();
  const auto bytes = omni::protobuf::serialize(wire_models::sample());
  if (!bytes) {
    std::cerr << bytes.error() << '\n';
    return 1;
  }
  const auto value = omni::protobuf::deserialize<wire_models::packet>(*bytes);
  if (!value) {
    std::cerr << value.error() << '\n';
    return 1;
  }
  std::cout << "Encoded " << bytes->size() << " bytes: " << value->title
            << '\n';
}
