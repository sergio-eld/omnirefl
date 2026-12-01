#include "model.hpp"
#include "policy_model.hpp"
#include <fstream>
#include <omnirefl/protobuf.hpp>

int main(int argc, char **argv) {
  if (2 != argc)
    return 1;
  std::ofstream output(argv[1]);
  const auto schema =
    omni::protobuf::render_proto(omni::type_t<wire_models::packet>{});
  if (!schema)
    return 1;
  output << *schema;
  const auto custom = omni::protobuf::render_proto.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{})(
    omni::type_t<wire_models::custom_packet>{});
  if (!custom)
    return 1;
  // One file has one syntax declaration; the remaining definitions are
  // distinct types, so the default layout keeps its independent oracle.
  output << custom->substr(custom->find("\n\n") + 2);
  return output ? 0 : 1;
}
