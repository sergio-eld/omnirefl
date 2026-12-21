/** Reflect declarations produced by a build-time generator.
 * This guide uses C++20. The reflection API supports C++11 and later.
 * CMakeLists.txt generates this header before reflection and compilation.
 * Register the generating target with add_dependencies before calling
 * omni_reflected_target; the same ordering applies to .omni.force.
 */
#include "generated_model.hpp"

#include <gtest/gtest.h>
#include <omnirefl/reflected_scope.hpp>

#include <string_view>
#include <tuple>
#include <vector>

TEST(advanced, generated_headers) {
  using namespace std::string_view_literals;

  const auto names = omni::reflected_call(
    [](omni::record_meta auto record) -> std::vector<std::string_view> {
      return std::apply(
        [](omni::data_member_meta auto... m) {
          return std::vector<std::string_view>{m.name()...};
        },
        record.accessible_data_members());
    },
    omni::type<generated::settings>);

  const std::vector expected{"retries"sv, "enabled"sv};
  EXPECT_EQ(expected, names);
}
