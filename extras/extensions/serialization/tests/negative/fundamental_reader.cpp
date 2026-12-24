#include <omnirefl/serialization/ryml.hpp>

// Exercise both registration forms across the supported language modes.
#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
template <>
constexpr auto omni::ryml::cp::to_type<int> = omni::ryml::map_integer_node;
#else
template <>
struct omni::ryml::cp::to_type_t<int> {};
#endif

int main() {
  (void)omni::ryml::reflected_scope::mapping_to_type(omni::type_t<int>{});
}
