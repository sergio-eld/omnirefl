// Compilation must fail: binding supplies the other canonical field names.
#include <omnirefl/serialization/ryml.hpp>

struct settings { int first; int second; };

const auto policy = omni::mapping::record_policy.tdm_aliases_by_name(
  omni::fn::constant(std::make_tuple(std::make_pair(OMNI_META_STRING("first"),
    std::make_tuple(OMNI_META_STRING("second"))))));

template <>
struct omni::ryml::cp::to_type_t<settings> {
  OMNI_CONSTRAINED_TEMPLATE((typename State),
    (omni::ryml::is_read_state<State>::value))
  auto operator()(State state, ::ryml::ConstNodeRef node,
    omni::type_t<settings> type) const
    -> omni::ryml::with_diagnostics_t<settings> {
    return omni::ryml::reflected_scope::map_object_node.tdm_policy(
      omni::fn::constant(policy))(std::move(state), node, type);
  }
};

int main() {
  const auto result = omni::ryml::deserialize(omni::type_t<settings>{}, "{}");
  return result.value ? 0 : 1;
}
