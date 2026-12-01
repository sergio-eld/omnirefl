#include <omnirefl/serialization/ryml.hpp>

struct first_record { int value; };
struct second_record { int other; };

// Both alternatives use an object representation. Default mapping must reject
// this ambiguity until a discriminator policy can define the wire format.
int main() {
  const auto result = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<first_record, second_record>>{}, "{}");
  return result.value ? 0 : 1;
}
