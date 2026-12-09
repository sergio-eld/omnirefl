// Compilation must fail: policy names require library static-string tokens.
#include <omnirefl/extensions/mapping_policy.hpp>

struct runtime_name {
  static omni::compat::string_view str() {
    return "external";
  }
};

int main() {
  // Construct directly to check the policy, rather than names_dict's
  // constraint.
  const auto names =
    std::make_tuple(std::make_pair(OMNI_META_STRING("field"), runtime_name{}));
  const auto policy =
    omni::mapping::record_policy.tdm_name_overrides(omni::fn::constant(names));
  static_cast<void>(policy);
}
