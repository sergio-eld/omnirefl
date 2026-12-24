// Selection must diagnose two registrations for the same user-defined type.
#include <omnirefl/serialization/ryml.hpp>

struct counter {
  int value;
};

template <>
struct omni::ryml::cp::to_type_t<counter> {
  template <typename State>
  auto operator()(State state, ::ryml::ConstNodeRef node, counter *into) const
    -> omni::ryml::with_diagnostics_t<omni::compat::monostate> {
    return omni::ryml::map_integer_node(std::move(state), node, &into->value);
  }
};

template <>
constexpr auto omni::ryml::cp::to_type<counter> =
  omni::ryml::cp::to_type_t<counter>{};

int main() {
  (void)omni::ryml::reflected_scope::mapping_to_type(omni::type_t<counter>{});
}
