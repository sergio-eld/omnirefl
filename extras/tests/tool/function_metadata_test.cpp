#include <gtest/gtest.h>

#include <omnirefl/functional.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace function_metadata_test {

struct request {
  int id;
};

struct response {
  int id;
};

struct opaque;

/** Create a response from a request.
 * \param[in] input Request to copy.
 * @param audited Records whether the call is audited.
 * \param context Optional opaque context.
 * \returns The created response.
 */
response create(const request &input, bool audited, opaque *context) {
  return {input.id + (audited && context ? 1 : 0)};
}

int undocumented(int) {
  return 0;
}

/**
 * @brief Read @p input.
 * @details Preserve the detailed operation documentation.
 * @param input Value to return.
 * @return The supplied value.
 */
int command_documented(int input) {
  return input;
}

template <int Value>
int specialized_operation() {
  return Value;
}

#if defined(_MSC_VER) && _MSC_VER == 1943 && !defined(__clang__) \
  && _MSVC_LANG < 202002L
// FIXME: [high] MSVC 19.43 crashes with C1001 when the function tag is
// the only use of an implicit specialization in C++14 or C++17. Remove
// these explicit instantiations once that compiler no longer needs them.
template int specialized_operation<1>();
template int specialized_operation<2>();
#endif

int inaccessible_owner_only() {
  return 0;
}

int public_dependency_only() {
  return 0;
}

#if defined(__cpp_nontype_template_parameter_auto)
using create_function = omni::function_t<create>;
using undocumented_function = omni::function_t<undocumented>;

static_assert( //
  omni::traits::is<create_function,
    omni::compat::decay_t<decltype(OMNI_FUNCTION(&create))>>(),
  "the compatibility tag must preserve the modern function tag type");
#else
using create_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&create))>;
using undocumented_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&undocumented))>;
#endif

static_assert(std::is_same<decltype(OMNI_FUNCTION(create)),
  decltype(OMNI_FUNCTION(&create))>::value,
  "function names and addresses must produce the same function tag");

using command_documented_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&command_documented))>;
using first_specialization_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&specialized_operation<1>))>;
using second_specialization_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&specialized_operation<2>))>;
using inaccessible_owner_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&inaccessible_owner_only))>;
using public_dependency_function = omni::compat::decay_t<decltype(
  OMNI_FUNCTION(&public_dependency_only))>;

static_assert(std::is_empty<create_function>::value,
  "a function tag must not carry metadata");

struct routes {
  create_function create;
};

struct qualified_routes {
  const create_function create;
};

struct undocumented_routes {
  undocumented_function operation;
};

struct command_documented_routes {
  command_documented_function operation;
};

struct specialized_routes {
  first_specialization_function first;
  second_specialization_function second;
};

struct inaccessible_routes_owner {
private:
  struct routes {
    inaccessible_owner_function operation;
  };

public:
  routes value;
};

struct public_dependency_routes {
  public_dependency_function operation;
};

struct public_dependency_owner {
  public_dependency_routes value;
};

struct method_routes {
  int offset;

  /** Read a response.
   * @param input Request to read.
   * @param audited Adds the audit offset.
   * @return The routed response.
   */
  response read(const request &input, bool audited) const {
    return {input.id + (audited ? offset : 0)};
  }

  int overloaded(int) const { return 0; }
  int overloaded(bool) const { return 0; }
  static int static_function() { return 0; }
};

#if 202002L <= OMNI_CPLUSPLUS
struct immediate_method {
  consteval int constant() const { return 815; }
};
#endif

struct method_base {
  int inherited() const { return 815; }
};

struct inherited_methods: method_base {};

struct hidden_inherited_method: method_base {
  int inherited;
};

struct method_name_collision {
  int method_read;

  int read_t() const { return 815; }
};

struct conversion_method {
  struct result {};

  operator result() const { return {}; }
};

struct call_operator_method {
  int operator()() const { return 815; }
};

template <typename... T>
struct packed_method {
  void call(T...) const {}
};

template <typename Function>
struct dependent_function_routes {
  Function operation;
};

template <typename Function>
struct reversed_dependent_function_routes {
  Function operation;
};

template <typename T>
struct stable_function_routes {
  create_function create;
};

struct callable_object {
  int operator()() const { return 815; }
};

struct mixed_fields {
  create_function operation;
  int value;
  callable_object functor;
};

struct inherited_fields: mixed_fields {};

template <typename Field, typename = void>
struct has_callable_accessor: std::false_type {};

template <typename Field>
struct has_callable_accessor<Field,
  omni::compat::void_t<decltype(std::declval<Field>().callable_metadata())>>:
    std::true_type {};

struct callable_field_queries {
  std::vector<std::pair<std::string, bool>> has_callable_metadata;
  std::vector<std::pair<std::string, bool>> callable_accessor_available;
};

struct inspect_field_metadata {
  template <typename... _F>
  callable_field_queries operator()(
    omni::data_member_meta_t<_F>... field) const {
#if defined(__cpp_concepts)
    static_assert((omni::data_member_meta<decltype(field)> && ...));
#endif
    return {
      /*has_callable_metadata=*/{
        {field.name(), field.has_callable_metadata()}...,
      },
      /*callable_accessor_available=*/{
        {field.name(), has_callable_accessor<decltype(field)>::value}...,
      },
    };
  }
};

struct inspect_field_bindings {
  template <typename Record, typename... _F>
  callable_field_queries operator()(
    omni::data_member_binding_t<Record, _F>... field) const {
#if defined(__cpp_concepts)
    static_assert((omni::data_member_binding<decltype(field)> && ...));
#endif
    return {
      /*has_callable_metadata=*/{
        {field.name(), field.has_callable_metadata()}...,
      },
      /*callable_accessor_available=*/{
        {field.name(), has_callable_accessor<decltype(field)>::value}...,
      },
    };
  }
};

struct inspect_field_contract {
  template <typename _M>
  callable_field_queries operator()(omni::record_meta_t<_M> record) const {
    return omni::compat::apply(inspect_field_metadata{},
      record.accessible_data_members());
  }

  template <typename T>
  callable_field_queries operator()(omni::record_binding_t<T> record) const {
    return omni::compat::apply(inspect_field_bindings{},
      record.accessible_data_members());
  }
};

struct callable_type_queries {
  bool preserves_field_type;
  int invoked_result;
};

struct inspect_callable_type {
  template <typename _M>
  callable_type_queries operator()(omni::record_meta_t<_M> record) const {
    return omni::compat::apply(*this, record.accessible_data_members());
  }

  template <typename Field, typename... Other>
  callable_type_queries operator()(Field field, Other...) const {
    constexpr auto callable = field.callable_metadata();
#if defined(__cpp_concepts)
    static_assert(omni::function_meta<decltype(callable)>);
#endif
    return {
      /*preserves_field_type=*/
      std::is_same<create_function, typename Field::type>::value,
      /*invoked_result=*/
      omni::compat::invoke(callable.pointer(), request{815}, false, nullptr).id,
    };
  }
};

struct parameter_observation {
  std::string first_name;
  std::string first_documentation;
  std::string first_type;
  std::string first_qualified_type;
  std::string second_name;
  std::string second_documentation;
  std::string third_name;
  std::string third_documentation;
  bool first_actual_type;
  bool second_actual_type;
  bool third_actual_type;
};

struct inspect_parameters {
  template <typename First, typename Second, typename Third>
  parameter_observation operator()(First first, Second second,
    Third third) const {
    return {
      /*first_name=*/first.name(),
      /*first_documentation=*/first.documentation(),
      /*first_type=*/first.spelled_type_name(),
      /*first_qualified_type=*/first.spelled_qualified_type_name(),
      /*second_name=*/second.name(),
      /*second_documentation=*/second.documentation(),
      /*third_name=*/third.name(),
      /*third_documentation=*/third.documentation(),
      /*first_actual_type=*/
      std::is_same<const request &, typename First::type>::value,
      /*second_actual_type=*/std::is_same<bool, typename Second::type>::value,
      /*third_actual_type=*/
      std::is_same<opaque *, typename Third::type>::value,
    };
  }
};

struct observation {
  std::string documentation;
  std::size_t arity;
  parameter_observation parameters;
  std::string return_documentation;
  std::string return_type;
  std::string return_qualified_type;
  bool return_actual_type;
  bool request_reflected;
  bool response_reflected;
  int invoked_id;
};

struct inspect_function_field {
  template <typename Field>
  observation operator()(Field field) const {
    constexpr auto metadata = field.callable_metadata();
    static_assert(field.has_callable_metadata(),
      "fixed function tags must expose callable metadata");
    static_assert(omni::traits::is<omni::function_meta_t, decltype(metadata)>(),
      "callable_metadata must return function metadata");

    return {
      /*documentation=*/metadata.documentation(),
      /*arity=*/metadata.arity(),
      /*parameters=*/
      omni::compat::apply(inspect_parameters{}, metadata.parameters()),
      /*return_documentation=*/metadata.returns().documentation(),
      /*return_type=*/metadata.returns().spelled_type_name(),
      /*return_qualified_type=*/
      metadata.returns().spelled_qualified_type_name(),
      /*return_actual_type=*/
      std::is_same<response, typename decltype(metadata)::return_type>::value,
      // Test-only ad hoc: concrete request/response queries are non-dependent.
#if defined(OMNI_TOOL_RUN)
      // Generated dependency metadata is available only after discovery.
      /*request_reflected=*/false,
      /*response_reflected=*/false,
#else
      /*request_reflected=*/omni::is_reflected<request>::value,
      /*response_reflected=*/omni::is_reflected<response>::value,
#endif
      /*invoked_id=*/
      omni::compat::invoke(metadata.pointer(), request{815}, true, nullptr).id,
    };
  }
};

struct inspect_routes {
#if defined(__cpp_concepts)
  template <omni::record_binding Binding>
  observation operator()(Binding binding) const {
#else
  template <typename T>
  observation operator()(omni::record_binding_t<T> binding) const {
#endif
    return omni::compat::apply(inspect_function_field{},
      binding.accessible_data_members());
  }
};

struct documentation_observation {
  std::string function;
  std::string parameter_name;
  std::string parameter;
  std::string result;
};

struct parameter_documentation {
  std::string name;
  std::string documentation;
};

struct inspect_parameter_documentation {
  template <typename Parameter>
  parameter_documentation operator()(Parameter parameter) const {
    return {
      /*name=*/parameter.name(),
      /*documentation=*/parameter.documentation(),
    };
  }
};

struct inspect_documentation_field {
  template <typename Field>
  documentation_observation operator()(Field field) const {
    constexpr auto metadata = field.callable_metadata();
    static_assert(field.has_callable_metadata(),
      "fixed function tags must expose callable metadata");
    static_assert(omni::traits::is<omni::function_meta_t, decltype(metadata)>(),
      "callable_metadata must return function metadata");
    const parameter_documentation parameter = omni::compat::apply(
      inspect_parameter_documentation{},
      metadata.parameters());

    return {
      /*function=*/metadata.documentation(),
      /*parameter_name=*/parameter.name,
      /*parameter=*/parameter.documentation,
      /*result=*/metadata.returns().documentation(),
    };
  }
};

struct inspect_documentation_routes {
#if defined(__cpp_concepts)
  template <omni::record_binding Binding>
  documentation_observation operator()(Binding binding) const {
#else
  template <typename T>
  documentation_observation operator()(
    omni::record_binding_t<T> binding) const {
#endif
    return omni::compat::apply(inspect_documentation_field{},
      binding.accessible_data_members());
  }
};

struct inspect_specialized_fields {
  template <typename First, typename Second>
  std::pair<int, int> operator()(First first, Second second) const {
    return {
      omni::compat::invoke(first.callable_metadata().pointer()),
      omni::compat::invoke(second.callable_metadata().pointer()),
    };
  }
};

struct inspect_specialized_routes {
#if defined(__cpp_concepts)
  template <omni::record_binding Binding>
  std::pair<int, int> operator()(Binding binding) const {
#else
  template <typename T>
  std::pair<int, int> operator()(omni::record_binding_t<T> binding) const {
#endif
    return omni::compat::apply(inspect_specialized_fields{},
      binding.accessible_data_members());
  }
};

struct inspect_nested_function {
  template <typename Function>
  int operator()(Function function) const {
    return omni::compat::invoke(function.callable_metadata().pointer());
  }
};

struct inspect_nested_routes {
  template <typename Field>
  int operator()(Field) const {
    using meta = omni::meta_for<typename Field::type>;

    return omni::compat::apply(inspect_nested_function{},
      meta::accessible_data_members());
  }
};

struct inspect_nested_owner {
#if defined(__cpp_concepts)
  template <omni::record_binding Binding>
  int operator()(Binding binding) const {
#else
  template <typename T>
  int operator()(omni::record_binding_t<T> binding) const {
#endif
    return omni::compat::apply(inspect_nested_routes{},
      binding.accessible_data_members());
  }
};

struct method_observation {
  std::string name;
  std::string documentation;
  std::string first_parameter;
  std::string return_documentation;
  std::size_t arity;
  bool member_pointer;
  int invoked_id;
};

struct inspect_method_parameters {
  template <typename First, typename Second>
  std::string operator()(First first, Second) const {
    static_assert(std::is_same<const request &, typename First::type>::value,
      "the first method parameter type must be preserved");
    static_assert(std::is_same<bool, typename Second::type>::value,
      "the second method parameter type must be preserved");

    return first.name();
  }
};

struct inspect_method {
  template <typename Method>
  method_observation operator()(Method method) const {
    return {
      /*name=*/method.name(),
      /*documentation=*/method.documentation(),
      /*first_parameter=*/omni::compat::apply(inspect_method_parameters{},
        method.parameters()),
      /*return_documentation=*/method.returns().documentation(),
      /*arity=*/method.arity(),
      /*member_pointer=*/
      std::is_member_function_pointer<typename Method::pointer_type>::value,
      /*invoked_id=*/method(request{800}, true).id,
    };
  }
};

struct inspect_methods {
  template <typename Binding>
  method_observation operator()(Binding binding) const {
    return omni::compat::apply(inspect_method{},
      binding.accessible_member_functions()
        | omni::fn::filter(omni::fn::is_non_static));
  }
};

struct inspect_inherited_method {
  template <typename Method>
  std::pair<std::string, int> operator()(Method method) const {
    return {method.name(), method()};
  }
};

struct inspect_inherited_methods {
  template <typename Binding>
  std::pair<std::string, int> operator()(Binding binding) const {
    return omni::compat::apply(inspect_inherited_method{},
      binding.accessible_member_functions());
  }
};

struct inspect_method_count {
  template <typename Binding>
  std::size_t operator()(Binding binding) const {
    return std::tuple_size<
      decltype(binding.accessible_member_functions())>::value;
  }
};

struct inspect_field_count {
  template <typename Binding>
  std::size_t operator()(Binding binding) const {
    return std::tuple_size<decltype(binding.accessible_data_members())>::value;
  }
};

} // namespace function_metadata_test

template <typename T>
class callable_field_contract: public testing::Test {};

using callable_field_routes = testing::Types<
  omni::type_t<function_metadata_test::mixed_fields>,
  function_metadata_test::mixed_fields,
  omni::type_t<function_metadata_test::inherited_fields>,
  function_metadata_test::inherited_fields>;
TYPED_TEST_SUITE(callable_field_contract, callable_field_routes);

TYPED_TEST(callable_field_contract, callable_tags_remain_fields) {
  namespace fm = function_metadata_test;
  const auto result = omni::reflected_call(fm::inspect_field_contract{},
    TypeParam{});
  const std::vector<std::pair<std::string, bool>> expected{
    {"operation", true},
    {"value", false},
    {"functor", false},
  };

  EXPECT_EQ(expected, result.has_callable_metadata);
  EXPECT_EQ(expected, result.callable_accessor_available);
}

TEST(function_metadata, callable_field_preserves_type_and_function_access) {
  namespace fm = function_metadata_test;

  const auto result = omni::reflected_call(fm::inspect_callable_type{},
    omni::type_t<fm::mixed_fields>{});

  EXPECT_TRUE(result.preserves_field_type);
  EXPECT_EQ(815, result.invoked_result);
}

TEST(function_metadata, binds_accessible_non_overloaded_member_functions) {
  namespace fm = function_metadata_test;

  const fm::method_observation result = omni::reflected_call(
    fm::inspect_methods{},
    fm::method_routes{/*offset=*/15});

  EXPECT_EQ("read", result.name);
  EXPECT_EQ("Read a response.", result.documentation);
  EXPECT_EQ("input", result.first_parameter);
  EXPECT_EQ("The routed response.", result.return_documentation);
  EXPECT_EQ(std::size_t{2}, result.arity);
  EXPECT_TRUE(result.member_pointer);
  EXPECT_EQ(815, result.invoked_id);
}

#if 202002L <= OMNI_CPLUSPLUS
TEST(function_metadata, omits_immediate_methods) {
  namespace fm = function_metadata_test;

  const std::size_t count = omni::reflected_call(
    [](auto meta) -> std::size_t {
      return std::tuple_size<
        decltype(meta.accessible_member_functions())>::value;
    },
    omni::type<fm::immediate_method>);

  EXPECT_EQ(0u, count);
}
#endif

TEST(function_metadata, binds_visible_inherited_methods) {
  namespace fm = function_metadata_test;

  const std::pair<std::string, int> result = omni::reflected_call(
    fm::inspect_inherited_methods{},
    fm::inherited_methods{});

  EXPECT_EQ("inherited", result.first);
  EXPECT_EQ(815, result.second);
}

TEST(function_metadata, omits_hidden_inherited_methods) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(std::size_t{0},
    omni::reflected_call(fm::inspect_method_count{},
      fm::hidden_inherited_method{}));
}

TEST(function_metadata, method_names_do_not_collide_with_field_names) {
  namespace fm = function_metadata_test;

  fm::method_name_collision value{/*method_read=*/0};

  EXPECT_EQ(std::size_t{1},
    omni::reflected_call(fm::inspect_field_count{}, value));
  EXPECT_EQ(std::size_t{1},
    omni::reflected_call(fm::inspect_method_count{}, value));
}

TEST(function_metadata, omits_conversion_operators) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(std::size_t{0},
    omni::reflected_call(fm::inspect_method_count{}, fm::conversion_method{}));
}

TEST(function_metadata, names_and_binds_call_operators) {
  namespace fm = function_metadata_test;

  const std::pair<std::string, int> result = omni::reflected_call(
    fm::inspect_inherited_methods{},
    fm::call_operator_method{});

  EXPECT_EQ("operator()", result.first);
  EXPECT_EQ(815, result.second);
}

TEST(function_metadata, omits_parameter_pack_methods) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(std::size_t{0},
    omni::reflected_call(fm::inspect_method_count{}, fm::packed_method<int>{}));
  EXPECT_EQ(std::size_t{0},
    omni::reflected_call(fm::inspect_method_count{},
      fm::packed_method<int, int>{}));
}

TEST(function_metadata, treats_dependent_function_tags_as_ordinary_fields) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(std::size_t{1},
    omni::reflected_call(fm::inspect_field_count{},
      fm::dependent_function_routes<fm::create_function>{}));
  EXPECT_EQ(std::size_t{1},
    omni::reflected_call(fm::inspect_field_count{},
      fm::dependent_function_routes<int>{}));
}

TEST(function_metadata,
  treats_dependent_function_tags_as_fields_in_reverse_order) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(std::size_t{1},
    omni::reflected_call(fm::inspect_field_count{},
      fm::reversed_dependent_function_routes<int>{}));
  EXPECT_EQ(std::size_t{1},
    omni::reflected_call(fm::inspect_field_count{},
      fm::reversed_dependent_function_routes<fm::create_function>{}));
}

TEST(function_metadata, keeps_non_dependent_function_tags_in_templates) {
  namespace fm = function_metadata_test;

  const fm::observation result = omni::reflected_call(fm::inspect_routes{},
    fm::stable_function_routes<int>{});

  EXPECT_EQ(std::size_t{3}, result.arity);
  EXPECT_EQ(815, result.invoked_id);
}

TEST(function_metadata, exposes_signature_documentation_and_pointer) {
  namespace fm = function_metadata_test;

  const fm::observation result =
    omni::reflected_call(fm::inspect_routes{}, fm::routes{});

  EXPECT_EQ("Create a response from a request.", result.documentation);
  EXPECT_EQ(std::size_t{3}, result.arity);

  EXPECT_EQ("input", result.parameters.first_name);
  EXPECT_EQ("Request to copy.", result.parameters.first_documentation);
  EXPECT_EQ("const request &", result.parameters.first_type);
  EXPECT_EQ("const function_metadata_test::request &",
    result.parameters.first_qualified_type);
  EXPECT_EQ("audited", result.parameters.second_name);
  EXPECT_EQ("Records whether the call is audited.",
    result.parameters.second_documentation);
  EXPECT_EQ("context", result.parameters.third_name);
  EXPECT_EQ("Optional opaque context.",
    result.parameters.third_documentation);
  EXPECT_TRUE(result.parameters.first_actual_type);
  EXPECT_TRUE(result.parameters.second_actual_type);
  EXPECT_TRUE(result.parameters.third_actual_type);

  EXPECT_EQ("The created response.", result.return_documentation);
  EXPECT_EQ("response", result.return_type);
  EXPECT_EQ("function_metadata_test::response",
    result.return_qualified_type);
  EXPECT_TRUE(result.return_actual_type);
  EXPECT_TRUE(result.request_reflected);
  EXPECT_TRUE(result.response_reflected);
  EXPECT_EQ(815, result.invoked_id);
}

TEST(function_metadata, treats_qualified_fields_as_the_same_function_tag) {
  namespace fm = function_metadata_test;

  const fm::observation result = omni::reflected_call(fm::inspect_routes{},
    fm::qualified_routes{fm::create_function{}});

  EXPECT_EQ(815, result.invoked_id);
}

TEST(function_metadata, undocumented_signature_has_empty_documentation) {
  namespace fm = function_metadata_test;

  const fm::documentation_observation result = omni::reflected_call(
    fm::inspect_documentation_routes{},
    fm::undocumented_routes{});

  EXPECT_TRUE(result.function.empty());
  EXPECT_TRUE(result.parameter_name.empty());
  EXPECT_TRUE(result.parameter.empty());
  EXPECT_TRUE(result.result.empty());
}

TEST(function_metadata, preserves_block_and_inline_commands) {
  namespace fm = function_metadata_test;

  const fm::documentation_observation result = omni::reflected_call(
    fm::inspect_documentation_routes{},
    fm::command_documented_routes{});

  EXPECT_EQ("Read input.\nPreserve the detailed operation documentation.",
    result.function);
  EXPECT_EQ("input", result.parameter_name);
  EXPECT_EQ("Value to return.", result.parameter);
  EXPECT_EQ("The supplied value.", result.result);
}

TEST(function_metadata, keeps_distinct_function_template_specializations) {
  namespace fm = function_metadata_test;

  const std::pair<int, int> result = omni::reflected_call(
    fm::inspect_specialized_routes{},
    fm::specialized_routes{});

  EXPECT_EQ(1, result.first);
  EXPECT_EQ(2, result.second);
}

TEST(function_metadata, resolves_a_function_through_a_private_nested_owner) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(0,
    omni::reflected_call(fm::inspect_nested_owner{},
      fm::inaccessible_routes_owner{}));
}

TEST(function_metadata, resolves_a_function_through_a_public_dependency) {
  namespace fm = function_metadata_test;

  EXPECT_EQ(0,
    omni::reflected_call(fm::inspect_nested_owner{},
      fm::public_dependency_owner{}));
}

#if defined(__cpp_return_type_deduction)
namespace maker_return_dependency {

struct inferred_payload {
  int value;
};

struct explicit_payload {
  int value;
};

template <typename T>
struct maker {
  auto make() { return T{}; }
};

template <typename T>
struct explicit_maker {
  T make() { return T{}; }
};

struct inspect_function {
  template <typename Function>
  bool operator()(Function) const {
    return omni::is_reflected<typename Function::return_type>::value;
  }
};

struct inspect {
  template <typename _M>
  bool operator()(omni::record_meta_t<_M> meta) const {
    return omni::compat::apply(inspect_function{},
      meta.accessible_member_functions());
  }
};

} // namespace maker_return_dependency

TEST(function_metadata, discovers_deduced_member_return_dependencies) {
  namespace maker = maker_return_dependency;

  EXPECT_TRUE(omni::reflected_call(maker::inspect{},
    omni::type_t<maker::maker<maker::inferred_payload>>{}));
  EXPECT_TRUE(omni::reflected_call(maker::inspect{},
    omni::type_t<maker::explicit_maker<maker::explicit_payload>>{}));
}
#endif
