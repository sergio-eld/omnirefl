// Compilation must fail: one C++ field cannot have two primary names.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto names = omni::mapping::names_dict(
    std::make_pair(OMNI_META_STRING("field"), OMNI_META_STRING("first")),
    std::make_pair(OMNI_META_STRING("field"), OMNI_META_STRING("second")));
  const auto policy =
    omni::mapping::record_policy.tdm_name_overrides(omni::fn::constant(names));
  static_cast<void>(policy);
}
