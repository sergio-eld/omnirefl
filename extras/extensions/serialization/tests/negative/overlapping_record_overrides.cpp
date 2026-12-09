// Compilation must fail: two fields cannot share a primary input/output name.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto names = omni::mapping::names_dict(
    std::make_pair(OMNI_META_STRING("first"), OMNI_META_STRING("external")),
    std::make_pair(OMNI_META_STRING("second"), OMNI_META_STRING("external")));
  const auto policy =
    omni::mapping::record_policy.tdm_name_overrides(omni::fn::constant(names));
  static_cast<void>(policy);
}
