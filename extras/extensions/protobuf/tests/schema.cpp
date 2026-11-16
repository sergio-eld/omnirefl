#include "../model.hpp"
#include <fstream>
#include <omnirefl/protobuf.hpp>

int main(int argc, char **argv) {
  if (2 != argc)
    return 1;
  std::ofstream output(argv[1]);
  output << omni::protobuf::render_proto(omni::type_t<wire_models::packet>{});
  return output ? 0 : 1;
}
