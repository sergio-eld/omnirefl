/** CBOR distinguishes text from binary data even when the bytes are identical.
 * This example uses C++11, the minimum standard for the CBOR mapper. */

#include <omnirefl/cbor.hpp>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

struct message {
  std::string text;
  std::vector<std::uint8_t> data;
};

void print_bytes(const char *label,
  omni::compat::span<const std::uint8_t> bytes) {
  std::printf("%s", label);
  for (const auto b : bytes)
    std::printf(" %02x", static_cast<unsigned>(b));
  std::printf("\n");
}

int main() {
  const message source{"Hi", {0x48, 0x69}};
  const auto encoded = omni::cbor::serialize(source);

  if (!encoded) {
    std::fprintf(stderr, "%s\n", encoded.error().c_str());
    return 1;
  }

  // The field names become map keys. Look for the two encodings of "Hi":
  // 62 48 69 is a two-byte UTF-8 string, 42 48 69 a two-byte binary string.
  print_bytes("CBOR", *encoded);

  const auto decoded =
    omni::cbor::deserialize(omni::type_t<message>{}, *encoded);

  if (!decoded) {
    std::fprintf(stderr, "%s\n", decoded.error().c_str());
    return 1;
  }

  std::printf("Text %s\n", decoded->text.c_str());
  print_bytes("Data", decoded->data);
}
