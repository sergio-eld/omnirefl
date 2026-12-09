// Compilation must fail: policy names require library static-string tokens.
// must be available during constant evaluation.
#include <omnirefl/extensions/mapping_policy.hpp>

struct runtime_alias {
  static omni::compat::string_view str() { return "working"; }
};

int main() {
  const auto aliases = std::make_tuple(std::make_pair(OMNI_META_STRING("busy"),
    std::make_tuple(runtime_alias{})));
  const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
