// Compilation must fail: an alias cannot be another supplied primary name.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto aliases = std::make_tuple(
    std::make_pair(OMNI_META_STRING("first"),
      std::make_tuple(OMNI_META_STRING("second"))),
    std::make_pair(OMNI_META_STRING("second"), std::tuple<>{}));
  const auto policy = omni::mapping::record_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
