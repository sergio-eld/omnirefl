#include "policy_model.hpp"

// Rendering the shared "packet-id" spelling without the local Protobuf override
// must fail because a hyphen cannot appear in a field identifier.
struct shared_selector: wire_models::custom_select_policy {
  using wire_models::custom_select_policy::operator();

  auto operator()(omni::type_t<wire_models::custom_packet>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(
      omni::fn::constant(wire_models::shared_record))) {
    return omni::protobuf::message_policy.tdm_record(
      omni::fn::constant(wire_models::shared_record));
  }
};

int main() {
  omni::protobuf::render_proto.tdm_select_policy(
    omni::fn::default_value<shared_selector>{})(
    omni::type_t<wire_models::custom_packet>{});
}
