// Compilation must fail: two fields cannot share a primary input/output name.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto names = std::make_tuple(
    std::make_pair(OMNI_META_STRING("first"), OMNI_META_STRING("external")),
    std::make_pair(OMNI_META_STRING("second"), OMNI_META_STRING("external")));
  const auto policy = omni::mapping::record_policy.fru_name_overrides(names);
  static_cast<void>(policy);
}
