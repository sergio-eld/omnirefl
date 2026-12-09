#pragma push_macro("_FORTIFY_SOURCE")
#ifdef _FORTIFY_SOURCE
#  undef _FORTIFY_SOURCE
#endif
#define _FORTIFY_SOURCE 0

#pragma GCC diagnostic push
// GCC 14 reports false null-this warnings in Clang's LazyOffsetPtr at -O2.
#pragma GCC diagnostic ignored "-Wnonnull"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wdeprecated-enum-enum-conversion"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include <clang/AST/ASTContext.h>
#include <clang/AST/ASTTypeTraits.h>
#include <clang/AST/CXXInheritance.h>
#include <clang/AST/Comment.h>
#include <clang/AST/Decl.h>
#include <clang/AST/DeclBase.h>
#include <clang/AST/DeclCXX.h>
#include <clang/AST/DeclLookups.h>
#include <clang/AST/DeclTemplate.h>
#include <clang/AST/RawCommentList.h>
#include <clang/AST/Type.h>
#include <clang/ASTMatchers/ASTMatchFinder.h>
#include <clang/ASTMatchers/ASTMatchers.h>
#include <clang/ASTMatchers/ASTMatchersInternal.h>
#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Basic/FileManager.h>
#include <clang/Basic/LangStandard.h>
#include <clang/Basic/SourceLocation.h>
#include <clang/Driver/Compilation.h>
#include <clang/Driver/Driver.h>
#include <clang/Driver/Job.h>
#include <clang/Frontend/ASTUnit.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/CompilerInvocation.h>
#include <clang/Frontend/FrontendActions.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>
#include <clang/Frontend/Utils.h>
#include <clang/Lex/Lexer.h>
#include <clang/Lex/PreprocessorOptions.h>
#include <clang/Options/Options.h>
#include <clang/Sema/EnterExpressionEvaluationContext.h>
#include <clang/Sema/Lookup.h>
#include <clang/Sema/Sema.h>
#include <clang/Sema/TemplateInstCallback.h>
#include <clang/Serialization/PCHContainerOperations.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/IntrusiveRefCntPtr.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Config/llvm-config.h>
#include <llvm/Option/Arg.h>
#include <llvm/Option/ArgList.h>
#include <llvm/Option/Option.h>
#include <llvm/Support/Allocator.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/VirtualFileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>
#pragma GCC diagnostic pop

#pragma pop_macro("_FORTIFY_SOURCE")

#include <CLI/CLI.hpp>
#include <CLI/Error.hpp>
#include <CLI/Validators.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <compare>
#include <concepts>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <regex>
#include <span>
#include <sstream>
#include <stack>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <omnirefl/functional.hpp>

#include "std_compat.h"

#if defined(__COSMOPOLITAN__)
#  include <cosmo.h>
#endif

namespace fs = std::filesystem;
using namespace std::string_view_literals;

namespace fn {

template <typename F>
constexpr auto with(F &&f) {
  return [f = std::decay_t<F>(std::forward<F>(f))]<typename T>(T &&value)
    requires std::invocable<decltype(f) &, T &>
  {
    std::invoke(f, value);
    return std::forward<T>(value);
  };
}

template <typename T>
constexpr std::optional<std::remove_cvref_t<T>> maybe(T &&value) {
  if (true == static_cast<bool>(value))
    return std::forward<T>(value);

  return std::nullopt;
}

template <typename T, typename E>
constexpr std::expected<std::remove_cvref_t<T>, std::remove_cvref_t<E>>
  expect(T &&value, E &&error) {
  if (true == static_cast<bool>(value))
    return std::forward<T>(value);

  return std::unexpected(std::forward<E>(error));
}

} // namespace fn

namespace util {

std::expected<std::ofstream, std::string> create_file_for_writing(
  const fs::path &file) {
  if (const fs::path parent = file.parent_path(); !parent.empty()) {
    if (std::error_code ec; (fs::create_directories(parent, ec), ec)) {
      return std::unexpected(
        std::format("invalid parent path: {}", parent.generic_string()));
    }
  }

  std::ofstream out{file, std::ios::binary};
  if (!out) {
    return std::unexpected(
      std::format("failed to open file {} for writing", file.generic_string()));
  }

  return out;
}

template <typename R, typename T>
concept viewable_range_of = std::ranges::viewable_range<R>
  && requires(std::ranges::range_reference_t<R> v) { T{v}; };

bool is_subpath(const std::filesystem::path &path,
  const std::filesystem::path &base) {
  return base.end() == std::ranges::mismatch(path, base).in2;
}

template <typename V, typename CharT = char>
struct format_range_t {
  V rng;
};

struct format_range_adaptor {
  template <std::ranges::viewable_range R>
    requires std::ranges::input_range<std::views::all_t<R>>
  constexpr auto operator()(R &&r) const {
    return format_range_t<std::views::all_t<R>, char>{
      std::views::all(std::forward<R>(r))};
  }

  template <std::ranges::viewable_range R>
    requires std::ranges::input_range<std::views::all_t<R>>
  friend constexpr auto operator|(R &&r, format_range_adaptor self) {
    return self(std::forward<R>(r));
  }
};

constexpr format_range_adaptor format_range{};

} // namespace util

template <std::ranges::input_range V, typename CharT>
struct std::formatter<util::format_range_t<V, CharT>, CharT> {
  template <typename ParseContext>
  static constexpr auto parse(ParseContext &pc) {
    return std::formatter<std::basic_string_view<CharT>, CharT>{}.parse(pc);
  }

  template <typename FormatContext>
  static constexpr auto format(util::format_range_t<V, CharT> &x,
    FormatContext &ctx) {
    return std::ranges::fold_left(x.rng, ctx.out(), [&](auto out, auto &&e) {
      return std::format_to(out, "{}", e);
    });
  }
};

namespace {

enum class log_level {
  silent,
  error,
  warning,
  info,
  debug,
};

constexpr std::array log_levels{
  std::pair{log_level::silent, "silent"sv},
  std::pair{log_level::error, "error"sv},
  std::pair{log_level::warning, "warning"sv},
  std::pair{log_level::info, "info"sv},
  std::pair{log_level::debug, "debug"sv},
};

struct app_error {
  int code;
  std::string message;
};

struct diagnostics {
  log_level level;

  std::shared_ptr<clang::DiagnosticOptions> clang_options;
  llvm::IntrusiveRefCntPtr<clang::DiagnosticsEngine> clang_engine;

  void operator()(log_level requested, std::string_view text) const {
    if (log_level::silent == level || level < requested)
      return;

    llvm::errs() << text;
  }

  template <typename F>
    requires std::invocable<const F &>
  void operator()(log_level requested, F &&format) const {
    if (log_level::silent == level || level < requested)
      return;

    llvm::errs() << std::invoke(std::forward<F>(format));
  }

  static diagnostics from(log_level level) {
    std::shared_ptr options = std::make_shared<clang::DiagnosticOptions>();
    llvm::IntrusiveRefCntPtr engine =
      new clang::DiagnosticsEngine(new clang::DiagnosticIDs(),
        *options,
        new clang::TextDiagnosticPrinter(llvm::errs(), *options));

    return {
      .level = level,
      .clang_options = std::move(options),
      .clang_engine = std::move(engine),
    };
  }
};

namespace cli {

// parsed cli args (in correct state)
struct options {
  // .cpp source
  fs::path source;
  std::vector<std::string> flags;

  // output dir or generated header path
  fs::path out;
  fs::path resource_dir;

  // todo: implement parsing
  bool generate_dep_file = true;
  bool annotations = true;
  log_level level = log_level::info;
  bool timings = true;
};

std::expected<options, app_error> parse(int argc,
  const char *const *argv) noexcept;

} // namespace cli

/// configure ast-related compiler invocation parameters
// todo: this is a candidate for reusability (in a separate header)
namespace ast {

// Completeness checks may need to follow nested template callers:
//   template <typename T> void inner() { reflected_call(..., type<T>); }
//   template <typename T> void outer() { inner<T>(); }
//   struct model {}; // outer<model>() is valid after this definition.
// inner's instantiation location can point into outer's earlier definition;
// follow callers to check completeness at the outer instantiation site. Cache
// caller lists by canonical function declaration for this fold, rather than
// scanning the whole AST for each wrapper and type. Empty means unbuilt:
// reflected_call guarantees a direct call. Sema synthesis invalidates the
// index; the next query rebuilds it from the updated AST.
using caller_cache = std::map<const clang::FunctionDecl *,
  std::vector<const clang::CallExpr *>>;

template <typename Match, typename Node>
struct pattern_t {
  std::type_identity<Node> node_type;
  Match match;
};

template <typename Node, typename... Filter>
constexpr auto pattern(
  const clang::ast_matchers::internal::VariadicAllOfMatcher<Node> &m,
  Filter... f) {
  return pattern_t{
    .node_type = std::type_identity<Node>{},
    .match = m(f...),
  };
}

template <typename Node, typename Base, typename... Filter>
constexpr auto pattern(
  const clang::ast_matchers::internal::VariadicDynCastAllOfMatcher<Base, Node>
    &m,
  Filter... f) {
  return pattern_t{
    .node_type = std::type_identity<Node>{},
    .match = m(f...),
  };
}

template <typename Match, typename Node, typename Fold>
struct rule {
  pattern_t<Match, Node> pattern;
  Fold fold;
  clang::TraversalKind traversal_kind = clang::TraversalKind::TK_AsIs;
};

// todo: use concept `of_template<rule>`
template <typename Accum, typename... Rule>
Accum fold_matches(clang::ASTUnit &ast, //< for some reason MatchFinder needs
                                        // a mutable ASTContext&. SMH...
  Accum a,
  Rule... rule) {
  using namespace clang::ast_matchers;
  constexpr std::string_view binding_tag = "binding_tag";

  constexpr auto callback_from_rule = //
    [binding_tag]<typename Match, typename Node, typename Fold>(Accum &accum,
      const ast::rule<Match, Node, Fold> &rule) {
      const auto bound_matcher =
        traverse(rule.traversal_kind, rule.pattern.match.bind(binding_tag));

      using matcher_t = decltype(bound_matcher);

      struct _callback: MatchFinder::MatchCallback {
        matcher_t matcher;
        Accum &accum;
        Fold fold;

        std::string_view binding_tag;

        void run(const MatchFinder::MatchResult &result) override {
          const std::map nodeById = result.Nodes.getMap();
          const auto found = nodeById.find(binding_tag);
          if (nodeById.end() == found) {
            llvm::errs() << "DEBUG: Match::Callback false-fired.\n";
            return;
          }

          const auto *node = found->second.get<Node>();
          if (!node) {
            llvm::errs()
              << "DEBUG: Matc::Callback: Node of invalid type matched.\n";

            return;
          }

          accum = fold(std::move(accum), *node);
        }

        _callback(const matcher_t &m,
          Accum &a,
          const Fold &f,
          std::string_view binding_tag)
            : matcher(m)
            , accum(a)
            , fold(f)
            , binding_tag(binding_tag) {}
      };

      return _callback(bound_matcher, accum, rule.fold, binding_tag);
    };

  // MatchFinder doesn't own the callbacks, so they need to outlive the finder.
  std::tuple callbacks{callback_from_rule(a, rule)...};

  MatchFinder finder;
  std::apply(
    [&finder](auto &...callback) {
      (finder.addMatcher(callback.matcher, &callback), ...);
    },
    callbacks);

  finder.matchAST(ast.getASTContext());

  return a;
}

} // namespace ast

namespace diag {

struct source_location {
  std::filesystem::path source_file;
  std::uint32_t line;
  std::uint32_t column;

  friend bool operator==(const source_location &,
    const source_location &) = default;
};

struct source_excerpt {
  std::vector<std::string> lines;
  std::uint32_t pointer_line;
  std::uint32_t pointer_column;
  std::uint32_t width;
};

struct source_error {
  source_location location;
  source_excerpt source;
  std::vector<std::string> callstack;
  std::string subject;
  std::string reason;
  std::optional<std::string> suggestion;
};

} // namespace diag

namespace meta {

constexpr std::array k_supported_member_aliases = //
  std::to_array<std::string_view>({
    "error_type",
    "first_type",
    "key_type",
    "mapped_type",
    "second_type",
    "type",
    "value",
    "value_type",
  });

template <typename>
struct map_decl_to_type_t;

template <typename Decl>
using map_decl_to_type = typename map_decl_to_type_t<Decl>::type;

const auto map_decl_to_canonical_type = //
  []<typename Decl>(const clang::ASTContext &ast,
    const Decl *d) -> const map_decl_to_type<std::remove_cvref_t<Decl>> * {
  if constexpr (std::derived_from<std::remove_cvref_t<Decl>, clang::TagDecl>) {
    return ast.getCanonicalTagType(d)
      ->template getAs<map_decl_to_type<std::remove_cvref_t<Decl>>>();
  } else {
    return ast.getCanonicalType(ast.getTypeDeclType(d))
      ->template getAs<map_decl_to_type<std::remove_cvref_t<Decl>>>();
  }
};

// mappings
template <>
struct map_decl_to_type_t<clang::EnumDecl>:
    std::type_identity<clang::EnumType> {};

template <>
struct map_decl_to_type_t<clang::TagDecl>:
    std::type_identity<clang::TagType> {};

template <>
struct map_decl_to_type_t<clang::RecordDecl>:
    std::type_identity<clang::RecordType> {};

template <>
struct map_decl_to_type_t<clang::CXXRecordDecl>:
    std::type_identity<clang::RecordType> {};

template <>
struct map_decl_to_type_t<clang::TypeDecl>: std::type_identity<clang::Type> {};

// refactorme: type_id is the reflection emission identity. For primary record
// templates it identifies the primary template declaration, not the observed
// concrete specialization. Rename to make that semantic explicit.
// todo: after a large-enough .cpp benchmark exists, replace ad hoc string
// type_id rendering with verified Clang declaration identity where applicable,
// especially clang::index::generateUSRForDecl for declaration-backed ids.
using type_id = std::string;

// Dependent route from an enclosing public root to a non-public nested type.
struct type_access_path {
  struct field {
    std::string name;
  };

  struct member_type {
    std::string name;
  };

  struct template_arg {
    std::size_t index;

    // Select the tuple-element or variant-alternative discovery query.
    bool is_variant = false;
  };

  std::vector<std::variant<field, member_type, template_arg>> steps;
};

struct namespace_component {
  std::string name;
  bool is_inline = false;

  auto operator<=>(const namespace_component &) const = default;
};

enum class record_kind { is_struct, is_class, is_union };

struct nm_qual_type {
  /// nullopt for unnamed types
  std::optional<std::string> name;

  /// chain of namespaces. may start with empty string if declared in anonymous
  /// namespace
  std::vector<namespace_component> namespaces;

  // refactorme: model these as `enclosing_record` values carrying declaration
  // identity and template-specialization spelling. Name renderers could then
  // evaluate ordinary and specialized records through one component pipeline
  // instead of recovering missing structure from source text.
  /// non-empty for nested types `struct foo { struct bar{}; };`
  std::vector<std::string> enclosing_records;
  /// Kind of the outermost enclosing record, if present.
  std::optional<record_kind> enclosing_root_kind;

  static meta::nm_qual_type from_decl(const clang::NamedDecl *decl) noexcept;
};

struct type_definition {
  nm_qual_type type_name;
  diag::source_location location;

  enum {
    none = 0x0,

    /// in global scope is not visible as public
    non_public = 0x1 << 0,

    /// definition within a scope
    local = 0x1 << 1,
  } definition_flags;
};

// Declaration-site metadata shared by fields, function parameters, and
// returns.
struct value_declaration_data {
  // Empty for a function return value or an unnamed parameter.
  std::string name;
  std::string spelled_type_name;
  std::string spelled_qualified_type_name;
  std::string annotation;
};

// as of now - public only
struct field_data {
  value_declaration_data declaration;
  std::optional<std::string> default_initializer;

  enum class value_access {
    reference,
    copy,
    misaligned_array,
  } access;

  bool has_default_member_initializer;
  bool is_volatile;
  bool is_deprecated;
  bool is_static;
  bool is_bitfield;
  std::optional<unsigned> bit_width;

  enum {
    none = 0,
    as_const,
    as_mutable,
  } qualified;

  static field_data from_decl(const clang::ASTContext &ast,
    const clang::DeclaratorDecl *d);

  // TODO: [medium] Remove AST-collected const/volatile flags; generated queries
  // use the declared field type. Replace the qualifier enum with is_mutable.
};

struct function_data {
  std::string name;
  std::string generated_name;
  std::string annotation;
  value_declaration_data result;
  std::vector<value_declaration_data> params;
  bool member_method;
  bool is_static;
};

struct template_type_param {
  std::string name;
  bool is_pack;
};

struct template_value_param {
  std::string type;
  std::string name;
  bool is_pack;
};

struct template_template_param;

using template_param = std::variant<template_type_param,
  template_value_param,
  template_template_param>;

struct template_template_param {
  std::vector<template_param> params;
  std::string name;
  bool is_pack;
};

struct template_data {
  enum support_t {
    supported,
    partial_specialization,
    explicit_specialization,
  } support;

  std::string primary_name;
  std::vector<template_param> params;

  static template_data from_decl(const clang::ASTContext &ast,
    const clang::ClassTemplateSpecializationDecl *spec);
};

struct reflectable_reference {
  type_id id;
  type_id concrete_id;
};

struct record_data {
  // Records with virtual bases are rejected before metadata mapping.
  std::vector<reflectable_reference> public_bases;

  /// protected and private are not supported now (too complicated)
  std::vector<field_data> public_fields;
  std::vector<function_data> public_function_fields;
  std::vector<function_data> public_methods;
  std::set<std::string> declared_member_names;
  std::set<std::string> skipped_overloaded_methods;

  record_kind type;

  bool has_bases;
  bool is_aggregatable;
  bool has_template_parent;
  std::optional<template_data> template_info;

  static record_data from_type(const clang::ASTContext &ast,
    const clang::RecordType *t);
};

struct enum_data {
  bool is_scoped; //< true if 'enum class { }`
  bool is_fixed;
  std::string underlying_type;
  std::vector<std::string> enumerators;

  static meta::enum_data from_type(const clang::EnumType *t);
};

template <typename Data>
concept reflectable_data =
  std::same_as<record_data, Data> || std::same_as<enum_data, Data>;

struct reflectable {
  // Generated metadata identity. Primary template instantiations intentionally
  // share this id.
  type_id id;

  // Concrete observed type identity used for dependency graph traversal and
  // support classification before generated metadata is deduplicated.
  type_id concrete_id;

  // Public member path that exposes an otherwise non-public nested type.
  type_access_path public_access_path;

  std::string annotation;

  // refactorme: Consider having template arg `reflectable_data` instead
  std::variant<record_data, enum_data> data;

  // refactorme: consider removing type_definition from reflectable and keeping
  // type names in source_file_context::type_name_by_id instead. Bulk
  // acquisition, unique-key storage, and render access have different
  // ownership/access needs.
  type_definition definition;
};

struct already_reflected {
  type_id id;
  type_id concrete_id;
};

// todo: store the type info, since only a limited set of non_relfectable types
// are supported, i.e.: std::tuple<A, B, C>, std::variant<A, B, C>,
// std::vector<A>, ...
struct non_reflectable {
  type_id id;
  type_id concrete_id;
};

// refactorme: better name, now it differs in only one letter with the function
struct reflected_type_info {
  std::variant<reflectable, non_reflectable, already_reflected> type;
  std::vector<reflectable> dependencies;
  std::map<type_id, std::set<type_id>> dependencies_by_type;
  std::map<type_id, type_access_path> public_access_path_by_type;
  std::set<type_id> skipped_virtual_base_dependencies{};
};

std::expected<reflected_type_info, std::string> resolve_reflected_type(
  const diagnostics &log,
  clang::QualType type,
  clang::Sema &sema,
  clang::SourceLocation point_of_instantiation,
  const clang::ASTContext &ast,
  const std::set<type_id> &resolved_concrete_types,
  const std::set<type_id> &metadata_skips,
  ast::caller_cache &callers);

struct source_file_context {
  fs::path source;

  std::vector<meta::reflectable> reflected{};

  std::set<meta::type_id> metadata_skips{};
  std::vector<std::string> skip_request_messages{};

  // Fold state used while resolving reflected calls. Tracks ids already
  // seen during direct and dependency resolution.
  std::set<meta::type_id> resolved_types{};
  std::set<meta::type_id> resolved_concrete_types{};
  std::set<meta::type_id> direct_concrete_types{};
  std::set<meta::type_id> resolved_as_dependency{};
  std::set<meta::type_id> non_reflectable_types{}; //< for debug or info

  std::map<meta::type_id, std::set<meta::type_id>> dependencies_by_type{};
  std::set<meta::type_id> skipped_virtual_base_dependencies{};

  // Render lookup for bases and other references by type id. Stored by value to
  // avoid coupling render lifetime to reflected collection layout.
  std::map<meta::type_id, meta::nm_qual_type> type_name_by_id{};

  struct {
    std::vector<diag::source_error> reflection_queries;
    std::vector<diag::source_error> reflected_call_args;
    std::vector<std::string> internal;
  } errors{};

  // Used to generate deps file for cmake, so it can rerun the tool upon changes
  // to those headers
  std::set<fs::path> file_dependencies;
};

namespace matches {

source_file_context fold_out_of_scope_type_query(clang::ASTContext &ast,
  source_file_context a,
  const clang::TypeLoc &type_loc);

source_file_context fold_out_of_scope_type_alias_query(clang::ASTContext &ast,
  source_file_context a,
  const clang::TypeLoc &type_loc);

source_file_context fold_out_of_scope_function_query(clang::ASTContext &ast,
  source_file_context a,
  const clang::DeclRefExpr &query);

source_file_context fold_reflected_call(const diagnostics &log,
  clang::Sema &sema,
  clang::ASTContext &ast,
  ast::caller_cache &callers,
  source_file_context a,
  const clang::CXXOperatorCallExpr &call);

source_file_context finalize(const diagnostics &log, source_file_context ctx);

} // namespace matches
} // namespace meta

namespace render {

struct reflection_context {
  // can generate forward declaration reflected type
  struct forward_declarable {
    meta::reflectable type;
    bool as_dependent;
  };

  // depends on forward declaration of enclosing type
  struct nested_type {
    meta::reflectable type;
    bool as_dependent;
  };

  fs::path instrumented_source;

  std::vector<std::string> skip_request_messages;
  std::vector<forward_declarable> fwd_declarables;
  std::vector<nested_type> nested;
  std::vector<meta::nm_qual_type> enclosing_roots;

  std::map<meta::type_id, meta::nm_qual_type> type_name_by_id;

  std::set<fs::path> file_dependencies;
};

std::expected<reflection_context, std::string>
  generate_reflection(reflection_context ctx, std::ofstream file);

} // namespace render

namespace pipeline {

struct compiler_invocation {
  fs::path source;
  std::shared_ptr<clang::CompilerInvocation> ci;
};

std::expected<compiler_invocation, app_error> to_compiler_invocation(
  const diagnostics &log,
  const cli::options &cli_args) noexcept;

struct parsed_ast {
  fs::path source;
  std::unique_ptr<clang::ASTUnit> ast;

  // will be populated during ASTUnit creation
  std::set<fs::path> includes_deps;
};

std::expected<parsed_ast, app_error> to_parsed_ast(const diagnostics &log,
  compiler_invocation ci);

std::expected<meta::source_file_context, app_error>
  fold_matches(const diagnostics &log, parsed_ast ast);

std::expected<render::reflection_context, app_error> resolve_reflection_context(
  meta::source_file_context ctx);

struct run_report {
  fs::path instrumented_source;
  fs::path reflection_header;
  fs::path dependencies;
  std::size_t reflected_type_count;
  std::size_t forward_declarable_count;
  std::size_t nested_type_count;
  std::size_t file_dependency_count;

  // todo: add useful report fields: timings and generated bytes.
};

std::expected<run_report, app_error> emit_outputs(const diagnostics &log,
  fs::path out,
  render::reflection_context ctx);

} // namespace pipeline

std::string format_options(const cli::options &args);
std::string format_matches(const meta::source_file_context &ctx);
std::string format_success(const pipeline::run_report &out);
std::string format_timings(
  const std::map<std::string, std::chrono::microseconds> &timing_by_action);

struct action_timer {
  const std::map<std::string, std::chrono::microseconds> &
    timing_by_action() const {
    return _timing_by_action;
  }

  auto operator()(std::string action, auto f) {
    return //
      [this, action = std::move(action), f = std::move(f)](auto &&...args) {
        const std::chrono::time_point start = std::chrono::steady_clock::now();
        auto result = std::invoke(f, std::forward<decltype(args)>(args)...);

        this->_timing_by_action.emplace(action,
          std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - start));

        return result;
      };
  }

  private:
  std::map<std::string, std::chrono::microseconds> _timing_by_action;
};

} // namespace

template <>
struct std::formatter<meta::record_kind, char>:
    std::formatter<std::string_view, char> {
  template <typename FormatContext>
  auto format(meta::record_kind t, FormatContext &ctx) const {
    switch (t) {
    case meta::record_kind::is_struct:
      return std::formatter<std::string_view, char>::format("struct"sv, ctx);
    case meta::record_kind::is_class:
      return std::formatter<std::string_view, char>::format("class"sv, ctx);
    case meta::record_kind::is_union:
      return std::formatter<std::string_view, char>::format("union"sv, ctx);
    }

    assert(false && "unreachable");
    return std::formatter<std::string_view, char>::format("struct"sv, ctx);
  }
};

template <>
struct std::formatter<meta::template_data::support_t, char>:
    std::formatter<std::string_view, char> {
  template <typename FormatContext>
  auto format(meta::template_data::support_t support,
    FormatContext &ctx) const {
    switch (support) {
    case meta::template_data::supported:
      return std::formatter<std::string_view, char>::format("supported"sv, ctx);
    case meta::template_data::partial_specialization:
      return std::formatter<std::string_view, char>::format(
        "partial_specialization"sv,
        ctx);
    case meta::template_data::explicit_specialization:
      return std::formatter<std::string_view, char>::format(
        "explicit_specialization"sv,
        ctx);
    }

    assert(false && "unreachable");
    return std::formatter<std::string_view, char>::format("supported"sv, ctx);
  }
};

template <>
struct std::formatter<log_level, char>: std::formatter<std::string_view, char> {
  template <typename FormatContext>
  auto format(log_level level, FormatContext &ctx) const {
    static const std::map<log_level, std::string_view> string_by_enum =
      log_levels | std::ranges::to<std::map<log_level, std::string_view>>();

    assert(string_by_enum.contains(level) && "missing log_level mapping");
    return std::formatter<std::string_view, char>::format(
      string_by_enum.at(level),
      ctx);
  }
};

int main(int argc, char **argv) {
  std::expected args = cli::parse(argc, argv);

  if (!args) {
    if (!args.error().message.empty())
      std::cerr << args.error().message << '\n';
    return args.error().code;
  }

  const diagnostics log = diagnostics::from(args->level);

  log(log_level::debug, [&args = *args] { return format_options(args); });
  log(log_level::info, [&source = args->source] {
    return std::format("\nrunning for file: {}\t\r", source.string());
  });

  action_timer measured;

  const auto to_compiler_invocation = std::bind_front(
    measured("compiler invocation", pipeline::to_compiler_invocation),
    std::cref(log));

  const auto to_parsed_ast =
    std::bind_front(measured("parsed ast", pipeline::to_parsed_ast),
      std::cref(log));

  const auto fold_matches =
    std::bind_front(measured("fold matches", pipeline::fold_matches),
      std::cref(log));

  const auto resolve_reflection_context = measured("resolve reflection context",
    pipeline::resolve_reflection_context);

  const auto emit_outputs =
    std::bind_front(measured("emit outputs", pipeline::emit_outputs),
      std::cref(log),
      args->out);

  const auto with_print_matches =
    fn::with([&log](const meta::source_file_context &ctx) {
      log(log_level::debug, [&ctx] { return format_matches(ctx); });
    });

  const auto report_success = //
    [&log, timings = args->timings, &measured](
      const pipeline::run_report &report) {
      log(log_level::info, [&report] { return format_success(report); });
      if (timings)
        llvm::errs() << format_timings(measured.timing_by_action());
      return 0;
    };

  const auto report_error = //
    [&log, timings = args->timings, &measured](
      app_error error) -> std::expected<int, app_error> {
    log(log_level::error, error.message);
    if (timings)
      llvm::errs() << format_timings(measured.timing_by_action());
    return error.code;
  };

  return to_compiler_invocation(*args)
    .and_then(to_parsed_ast)
    .and_then(fold_matches)
    .transform(with_print_matches)
    .and_then(resolve_reflection_context)
    .and_then(emit_outputs)
    .transform(report_success)
    .or_else(report_error)
    .value();
}

namespace {

namespace diag {

std::string format_location(const source_location &location) {
  return std::format("{}:{}:{}",
    location.source_file.generic_string(),
    location.line,
    location.column);
}

std::string format_error(const source_error &error) {
  std::string message = std::format("  {}: {}:\n    {}",
    format_location(error.location),
    error.subject,
    error.reason);

  for (const auto &[index, line] :
    error.source.lines | std_c::views::enumerate) {
    message += std::format("\n    {}", line);

    if (error.source.pointer_line != index)
      continue;

    const std::size_t leading =
      0 == error.source.pointer_column ? 0 : error.source.pointer_column - 1;

    message += std::format("\n    {}",
      std::views::iota(std::size_t{}, leading + error.source.width)
        | std::views::transform([&error, leading](std::size_t i) {
            if (i < leading) {
              return '\t' == error.source.lines[error.source.pointer_line][i] //
                ? '\t'
                : ' ';
            }

            return i == leading ? '^' : '~';
          })
        | std::ranges::to<std::string>());
  }

  if (!error.callstack.empty()) {
    message += "\n    call stack:";

    for (const std::string &frame : error.callstack)
      message += std::format("\n      {}", frame);
  }

  message += //
    error.suggestion
      .and_then(
        [](const std::string &suggestion) -> std::optional<std::string> {
          return std::format("\n    Suggestion: {}", suggestion);
        })
      .value_or("");

  return message;
}

} // namespace diag

namespace meta {

bool has_template_record_parent(const clang::DeclContext *dc) {
  for (const clang::DeclContext *cur = dc; cur; cur = cur->getParent()) {
    const auto *rd = llvm::dyn_cast<clang::CXXRecordDecl>(cur);

    if (rd
      && (llvm::isa<clang::ClassTemplateSpecializationDecl>(rd)
        || llvm::isa<clang::ClassTemplatePartialSpecializationDecl>(rd))) {
      return true;
    }
  }

  return false;
}

bool has_virtual_bases(const clang::CXXRecordDecl &record) {
  const clang::CXXRecordDecl *const definition = record.getDefinition();
  // `vbases()` contains both direct and inherited virtual bases.
  return definition && !definition->vbases().empty();
}

std::string annotation_from_decl(const clang::ASTContext &ast,
  const clang::Decl *decl) {
  assert(decl);

  // Raw-comment lookup may be relatively expensive; skip it when annotations
  // were explicitly disabled.
  if (!ast.getLangOpts().CommentOpts.ParseAllComments)
    return "";

  const clang::Decl *canonical = decl->getCanonicalDecl();
  const clang::RawComment *comment = ast.getRawCommentForDeclNoCache(canonical);
  if (!comment)
    comment = ast.getRawCommentForDeclNoCache(decl);
  if (!comment)
    return "";

  const auto documentation =
    comment->getFormattedText(ast.getSourceManager(), ast.getDiagnostics());
  return llvm::StringRef{documentation}.rtrim().str();
}

type_id canonical_type_id(const clang::ASTContext &ast,
  const clang::Type *type) {
  clang::PrintingPolicy p(ast.getLangOpts());
  p.FullyQualifiedName = true;
  p.SuppressScope = false;
  p.SuppressUnwrittenScope = false;
  p.SuppressTagKeyword = false;
  p.PrintAsCanonical = true;

  // "no qualifiers" (not const, not volatile, not restrict).
  const unsigned qual_flags = 0;
  return clang::QualType(type, qual_flags).getAsString(p);
}

type_id reflectable_type_id(const clang::ASTContext &ast,
  const clang::TagType *type) {
  assert(type);

  const auto *template_spec =
    llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(type->getDecl());

  if (!template_spec)
    return canonical_type_id(ast, type);

  // ad hoc: type_id is still a rendered string, not a Clang-provided opaque
  // identity. Prefix primary-template declaration ids so they cannot collide
  // with rendered concrete type ids if full specializations are supported
  // later.
  // todo: replace this primary-template collapse with general template
  // specialization reflection metadata. `crtp_base<X>` and `crtp_base<Y>` are
  // treated as the same reflected template shape for now, which is only valid
  // while full and partial specializations are unsupported/rejected.
  return std::format("primary-template:{}",
    template_spec->getSpecializedTemplate()
      ->getCanonicalDecl()
      ->getQualifiedNameAsString());
}

std::string format_type_name(const nm_qual_type &type) {
  const std::string type_name = type.name.value_or("(unnamed)");
  return std::format("{}",
    std::array{
      std::span{type.enclosing_records},
      std::span{&type_name, std::size_t{1}},
    } //
      | std::views::join //
      | std_c::views::join_with("::"sv) //
      | util::format_range);
}

std::string format(const nm_qual_type &type) {
  const std::vector namespace_names = type.namespaces //
    | std::views::transform(&namespace_component::name)
    | std::ranges::to<std::vector>();

  const std::string type_name = format_type_name(type);

  return std::format("{}",
    std::array{
      std::span{namespace_names},
      std::span{&type_name, std::size_t{1}},
    } //
      | std::views::join //
      | std_c::views::join_with("::"sv) //
      | util::format_range);
}

} // namespace meta

namespace meta::matches::impl {

// Clang can emit caret diagnostics directly, but omnirefl collects matcher
// failures before reporting them together. Keep source and caret geometry
// structured instead of emitting through DiagnosticsEngine here.
std::expected<diag::source_excerpt, std::string> source_excerpt_from(
  const clang::ASTContext &ast,
  clang::SourceRange context_range,
  clang::SourceRange subject_range) {
  if (!context_range.isValid() || !subject_range.isValid())
    return std::unexpected("invalid context or subject source range");

  const clang::SourceManager &sm = ast.getSourceManager();
  const auto end_of_token = [&ast, &sm](clang::SourceLocation loc) {
    return sm.getSpellingLoc(
      clang::Lexer::getLocForEndOfToken(loc, 0, sm, ast.getLangOpts()));
  };

  const clang::SourceLocation context_begin =
    sm.getSpellingLoc(context_range.getBegin());

  const clang::SourceLocation context_end =
    end_of_token(context_range.getEnd());

  const clang::SourceLocation subject_begin =
    sm.getSpellingLoc(subject_range.getBegin());

  const clang::SourceLocation subject_end =
    end_of_token(subject_range.getEnd());

  if (!context_begin.isValid() || !context_end.isValid()
    || !subject_begin.isValid() || !subject_end.isValid()) {
    return std::unexpected(
      "invalid spelling location for context or subject range");
  }

  const std::size_t context_begin_offset = sm.getFileOffset(context_begin);
  const std::size_t context_end_offset = sm.getFileOffset(context_end);
  const std::size_t subject_begin_offset = sm.getFileOffset(subject_begin);
  const std::size_t subject_end_offset = sm.getFileOffset(subject_end);

  const std::expected validated_text = std::invoke( //
    [&sm,
      context_begin,
      context_end,
      subject_begin,
      subject_end,
      context_begin_offset,
      context_end_offset,
      subject_begin_offset,
      subject_end_offset] -> std::expected<std::string_view, std::string> {
      const clang::FileID context_file = sm.getFileID(context_begin);

      if (context_file != sm.getFileID(context_end)
        || context_file != sm.getFileID(subject_begin)
        || context_file != sm.getFileID(subject_end)) {
        return std::unexpected(
          "diagnostic context and subject range span multiple files");
      }

      bool invalid = false;
      const llvm::StringRef buffer = sm.getBufferData(context_file, &invalid);

      if (invalid || buffer.size() < context_begin_offset
        || buffer.size() < context_end_offset
        || buffer.size() < subject_begin_offset
        || buffer.size() < subject_end_offset
        || context_end_offset < context_begin_offset
        || subject_end_offset < subject_begin_offset) {
        return std::unexpected(
          "invalid source buffer offsets for diagnostic range");
      }

      return std::string_view{buffer.data(), buffer.size()};
    });

  if (!validated_text)
    return std::unexpected(validated_text.error());

  const auto line_begin_from = [&validated_text](std::size_t offset) {
    const std::size_t nl = validated_text->rfind('\n', offset);
    return std::string_view::npos == nl ? std::size_t{0} : nl + 1;
  };

  const auto line_end_from = [&validated_text](std::size_t offset) {
    const std::size_t nl = validated_text->find('\n', offset);
    return std::string_view::npos == nl ? validated_text->size() : nl;
  };

  const std::size_t first_line_begin = line_begin_from(context_begin_offset);
  const std::size_t last_line_end = line_end_from(context_end_offset);
  const std::size_t pointer_line_begin = line_begin_from(subject_begin_offset);
  const std::size_t pointer_line_end = line_end_from(subject_begin_offset);

  if (last_line_end < first_line_begin || pointer_line_begin < first_line_begin
    || last_line_end < pointer_line_end
    || pointer_line_end < subject_begin_offset) {
    return std::unexpected(
      "diagnostic subject range does not fit in rendered source excerpt");
  }

  return diag::source_excerpt{
    .lines = std::invoke( //
      [&validated_text, &line_end_from, first_line_begin, last_line_end] {
        std::vector<std::string> lines;
        std::size_t line_start = first_line_begin;

        while (line_start <= last_line_end) {
          const std::size_t line_end = line_end_from(line_start);
          std::string line{
            validated_text->substr(line_start, line_end - line_start)};

          if (!line.empty() && '\r' == line.back())
            line.pop_back();

          lines.push_back(std::move(line));

          if (last_line_end <= line_end)
            break;

          line_start = line_end + 1;
        }

        return lines;
      }),

    .pointer_line = static_cast<std::uint32_t>( //
      std::ranges::count( //
        validated_text->substr( //
          first_line_begin,
          pointer_line_begin - first_line_begin),
        '\n')),

    .pointer_column = sm.getSpellingColumnNumber(subject_begin),
    .width = static_cast<std::uint32_t>(std::min<std::size_t>(
      std::max<std::size_t>(1, subject_end_offset - subject_begin_offset),
      std::max<std::size_t>(1, pointer_line_end - subject_begin_offset))),
  };
}

std::expected<diag::source_location, std::string> source_location_from(
  const clang::ASTContext &ast,
  clang::SourceLocation loc) {
  if (!loc.isValid())
    return std::unexpected("invalid source location");

  const clang::SourceManager &sm = ast.getSourceManager();
  const clang::PresumedLoc presumed = sm.getPresumedLoc(loc);

  if (!presumed.isValid())
    return std::unexpected("invalid presumed source location");

  return diag::source_location{
    .source_file = presumed.getFilename(),
    .line = sm.getSpellingLineNumber(loc),
    .column = sm.getSpellingColumnNumber(loc),
  };
}

bool is_omni_frontend_location(const diag::source_location &loc) {
  return std::string::npos
    != loc.source_file.generic_string().find("/include/omnirefl/");
}

bool is_concrete_template_arg(const clang::TemplateArgument &arg) {
  switch (arg.getKind()) {
  case clang::TemplateArgument::Type: {
    const clang::QualType type = arg.getAsType();
    return !type->isDependentType() && !type->isInstantiationDependentType()
      && !type->containsUnexpandedParameterPack();
  }
  case clang::TemplateArgument::Integral:
  case clang::TemplateArgument::Declaration:
  case clang::TemplateArgument::NullPtr:
  case clang::TemplateArgument::Template:
  case clang::TemplateArgument::TemplateExpansion:
  case clang::TemplateArgument::StructuralValue:
    return true;
  case clang::TemplateArgument::Expression: {
    const clang::Expr *expr = arg.getAsExpr();
    return expr && !expr->isTypeDependent() && !expr->isInstantiationDependent()
      && !expr->containsUnexpandedParameterPack();
  }
  case clang::TemplateArgument::Pack:
  case clang::TemplateArgument::Null:
    return false;
  }

  return false;
}

clang::QualType unreferenced_type(clang::QualType type) {
  while (type->isReferenceType())
    type = type->getPointeeType();

  return type;
}

std::optional<clang::QualType> type_t_arg_type(clang::QualType type) {
  return fn::maybe(unreferenced_type(type)->getAs<clang::RecordType>())
    .and_then([](const clang::RecordType *record) {
      return fn::maybe(llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(
        record->getDecl()));
    })
    .and_then([](const clang::ClassTemplateSpecializationDecl *spec) //
      -> std::optional<clang::QualType> {
      if ("omni::type_t"
        != spec->getSpecializedTemplate()->getQualifiedNameAsString()) {
        return std::nullopt;
      }

      const clang::TemplateArgumentList &args = spec->getTemplateArgs();
      if (1 != args.size()
        || clang::TemplateArgument::Type != args.get(0).getKind()) {
        return std::nullopt;
      }

      return args.get(0).getAsType();
    });
}

std::expected<clang::QualType, std::string> instantiate_type_t_arg(
  clang::Sema &sema,
  clang::QualType type,
  clang::SourceLocation point_of_instantiation,
  ast::caller_cache &callers) {
  const clang::Type &canonical =
    *sema.Context.getCanonicalType(type.getUnqualifiedType()).getTypePtr();

  auto *const specialization = //
    fn::maybe(llvm::dyn_cast<clang::RecordType>(&canonical))
      .transform([](const clang::RecordType *record) {
        return llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(
          record->getDecl());
      })
      .value_or(nullptr);

  if (!specialization //
    || specialization->getDefinition() //
    || specialization->isInStdNamespace() //
    || clang::TSK_ExplicitSpecialization
      == specialization->getSpecializationKind()) {
    return type;
  }

  // ad hoc: omni::type_t<T> does not otherwise require T to be complete, but
  // metadata collection needs the definition. Instantiate only its visible
  // primary specialization; the visitor remains deferred.
  if (!specialization->getSpecializedTemplate()
        ->getTemplatedDecl()
        ->getDefinition()) {
    return type;
  }

  callers.clear();
  if (sema.InstantiateClassTemplateSpecialization(point_of_instantiation,
        specialization,
        clang::TSK_ImplicitInstantiation,
        /*Complain=*/true,
        specialization->hasStrictPackMatch())) {
    return std::unexpected(
      "the concrete primary-template argument could not be instantiated");
  }

  return type;
}

std::vector<std::string> callstack_from(clang::ASTContext &ast,
  clang::DynTypedNode node) {
  std::vector<std::string> frames;
  std::set<std::string> emitted;
  const auto frame_from = //
    [&ast](std::string_view prefix,
      std::string_view name,
      clang::SourceLocation loc) -> std::optional<std::string> {
    std::expected location = source_location_from(ast, loc);

    if (!location)
      return std::nullopt;

    return std::format("{} '{}' at {}",
      prefix,
      name,
      diag::format_location(*location));
  };

  for (auto parents = ast.getParents(node); //
    !parents.empty(); //
    node = parents[0], parents = ast.getParents(node)) {
    if (const auto *decl = node.get<clang::FunctionDecl>()) {
      const std::optional frame = frame_from("in function",
        decl->getQualifiedNameAsString(),
        decl->getLocation());

      if (frame && emitted.emplace(*frame).second)
        frames.push_back(*frame);

      const clang::SourceLocation instantiation =
        decl->getPointOfInstantiation();

      if (instantiation.isValid()) {
        const std::optional frame = frame_from("instantiated from",
          decl->getQualifiedNameAsString(),
          instantiation);

        if (frame && emitted.emplace(*frame).second)
          frames.push_back(*frame);
      }

      continue;
    }

    if (const auto *lambda = node.get<clang::LambdaExpr>()) {
      const std::optional frame =
        frame_from("in lambda", "<lambda>"sv, lambda->getBeginLoc());

      if (frame && emitted.emplace(*frame).second)
        frames.push_back(*frame);
    }
  }

  return frames;
}

std::span<const clang::CallExpr *const> callers_of(clang::ASTContext &ast,
  ast::caller_cache &cache,
  const clang::FunctionDecl &function) {
  if (cache.empty()) {
    using namespace clang::ast_matchers;
    const auto calls = match(callExpr(callee(functionDecl())).bind("caller"),
      ast);

    for (const auto &match : calls) {
      const auto *call = match.getNodeAs<clang::CallExpr>("caller");
      cache[call->getDirectCallee()->getCanonicalDecl()].push_back(call);
    }
  }

  return cache[function.getCanonicalDecl()];
}

bool definition_follows_reflected_call(clang::ASTContext &ast,
  const clang::CXXOperatorCallExpr &call,
  const clang::TagDecl &definition,
  ast::caller_cache &callers) {
  const clang::SourceManager &sm = ast.getSourceManager();
  const clang::SourceLocation definition_location =
    sm.getExpansionLoc(definition.getLocation());

  if (definition_location.isInvalid())
    return false;

  const auto is_before_definition = //
    [&sm, definition_location](clang::SourceLocation use) -> bool {
    return use.isValid()
      && sm.isBeforeInTranslationUnit(sm.getExpansionLoc(use),
        definition_location);
  };

  if (!is_before_definition(call.getExprLoc()))
    return false;

  // Follow the recorded instantiation through composed template calls. The
  // immediate instantiation location may itself be inside an adapter header.
  std::vector pending{clang::DynTypedNode::create(call)};
  std::set<const clang::FunctionDecl *> visited;
  while (!pending.empty()) {
    clang::DynTypedNode node = pending.back();
    pending.pop_back();
    if (const auto *caller = node.get<clang::CallExpr>();
      caller && caller->getExprLoc().isValid()
      && !is_before_definition(caller->getExprLoc()))
      continue;

    bool resolved = false;

    for (auto parents = ast.getParents(node); //
      !parents.empty(); //
      node = parents[0], parents = ast.getParents(node)) {
      const auto *decl = node.get<clang::FunctionDecl>();
      if (!decl)
        continue;

      const clang::SourceLocation instantiation =
        sm.getExpansionLoc(decl->getPointOfInstantiation());

      // A nested lambda is instantiated with its enclosing function. Its call
      // operator can lack a separate location, especially after type erasure.
      if (const auto *method = clang::dyn_cast<clang::CXXMethodDecl>(decl);
        instantiation.isInvalid() && method && method->getParent()->isLambda()
        && method->getParent()->getDeclContext()->isFunctionOrMethod())
        continue;

      // Clang can omit the instantiation location on instantiated template
      // declarations. Follow their callers to find the actual use instead.
      if (instantiation.isInvalid() && !decl->isTemplateInstantiation())
        continue;
      if (!visited.emplace(decl->getCanonicalDecl()).second
        || (instantiation.isValid() && !is_before_definition(instantiation))) {
        resolved = true;
        break;
      }

      // Canonical keys cover all redeclarations in one translation-unit scan.
      for (const auto *caller : callers_of(ast, callers, *decl)) {
        const clang::SourceLocation begin =
          sm.getExpansionLoc(caller->getBeginLoc());
        const clang::SourceLocation end =
          sm.getExpansionLoc(caller->getEndLoc());

        if (begin.isInvalid() || end.isInvalid())
          continue;

        // A later call cannot legitimize an earlier incomplete use. When
        // specializations share this call site, every caller must be valid.
        if (instantiation.isInvalid()
          || (!sm.isBeforeInTranslationUnit(instantiation, begin)
            && !sm.isBeforeInTranslationUnit(end, instantiation))) {
          pending.push_back(clang::DynTypedNode::create(*caller));
          resolved = true;
        }
      }

      if (resolved)
        break;
    }
    if (!resolved)
      return true;
  }

  return false;
}

meta::source_file_context append_invalid_reflection_query(
  meta::source_file_context a,
  clang::ASTContext &ast,
  std::string_view query,
  clang::SourceRange context_range,
  clang::SourceRange query_range,
  clang::DynTypedNode query_node,
  std::string reason) {
  std::expected location = source_location_from(ast, query_range.getBegin());
  std::expected source = source_excerpt_from(ast, context_range, query_range);

  if (!location || !source) {
    a.errors.internal.emplace_back(std::format(
      "reflection query matcher could not render source context: {}",
      !location ? location.error() : source.error()));

    return a;
  }

  if (is_omni_frontend_location(*location))
    return a;

  std::string subject = std::format("reflection query '{}' is invalid", query);

  // ad hoc: reflection-query diagnostics have no structured identity yet, so
  // deduplicate the same source location by its rendered subject.
  if (std::ranges::any_of(a.errors.reflection_queries,
        [&location, &subject](const diag::source_error &error) {
          return *location == error.location && subject == error.subject;
        })) {
    return a;
  }

  a.errors.reflection_queries.push_back({
    .location = *std::move(location),
    .source = *std::move(source),
    .callstack = callstack_from(ast, std::move(query_node)),
    .subject = std::move(subject),
    .reason = std::move(reason),
    .suggestion =
      "move the query into a deferred reflected_call visitor; the visitor "
      "must be a generic lambda or have a templated operator(), and generic "
      "lambdas must use an explicit trailing return type",
  });

  return a;
}

using reflected_call_arg_error = std::variant<diag::source_error, std::string>;

struct reflected_call_arg_error_input {
  clang::ASTContext &ast;
  const clang::CXXOperatorCallExpr &call;
  const clang::Expr &arg;
  std::string rendered_type;
  std::string reason;
  std::optional<std::string> suggestion = std::nullopt;
};

reflected_call_arg_error reflected_call_arg_error_from(
  reflected_call_arg_error_input input) {
  std::expected location =
    source_location_from(input.ast, input.arg.getExprLoc());

  if (!location) {
    return std::format(
      "reflected_call matcher could not resolve an argument source location: {}",
      std::move(location).error());
  }

  std::expected source = source_excerpt_from(input.ast,
    input.call.getSourceRange(),
    input.arg.getSourceRange());

  if (!source) {
    return std::format(
      "reflected_call matcher could not render an argument source excerpt: {}",
      std::move(source).error());
  }

  return diag::source_error{
    .location = *location,
    .source = std::move(*source),
    .callstack =
      callstack_from(input.ast, clang::DynTypedNode::create(input.call)),
    .subject = std::format("reflected_call argument '{}' is unsupported",
      input.rendered_type),
    .reason = std::move(input.reason),
    .suggestion = std::move(input.suggestion),
  };
}

std::string reflected_call_arg_name(const clang::ASTContext &ast,
  clang::QualType type) {
  clang::PrintingPolicy p(ast.getLangOpts());
  p.FullyQualifiedName = true;
  p.SuppressScope = false;
  p.SuppressUnwrittenScope = false;
  p.SuppressTagKeyword = false;

  return type.getUnqualifiedType().getAsString(p);
}

struct reflected_call_arg {
  clang::QualType type;
  const clang::Expr *reflected_call_expr;
};

std::expected<reflected_call_arg, reflected_call_arg_error>
  validate_reflected_call_arg(clang::ASTContext &ast,
    const clang::CXXOperatorCallExpr &call,
    const clang::Expr *arg_expr,
    const std::set<meta::type_id> &metadata_skips,
    ast::caller_cache &callers,
    clang::QualType type) {
  assert(arg_expr);

  const clang::QualType unqualified = type.getUnqualifiedType();
  const clang::Type &canonical =
    *ast.getCanonicalType(unqualified).getTypePtr();

  const std::string rendered = reflected_call_arg_name(ast, unqualified);

  const auto invalid_arg_error = //
    [&ast, &call, &arg = *arg_expr, &rendered](std::string reason,
      std::string suggestion) -> reflected_call_arg_error {
    return reflected_call_arg_error_from({
      .ast = ast,
      .call = call,
      .arg = arg,
      .rendered_type = rendered,
      .reason = std::move(reason),
      .suggestion = std::move(suggestion),
    });
  };

  if (canonical.isPointerType()) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument is a pointer; "
      "pointer types are not reflected directly",
      /*suggestion*/ //
      "dereference the pointer and pass the referenced record/enum, "
      "or wrap pointer data in a reflectable record"));
  }

  if (canonical.isArrayType()) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument is a raw array; "
      "raw arrays are not reflected directly",
      /*suggestion*/ //
      "wrap the array in a reflectable record, "
      "or prefer std::array/std::span where appropriate"));
  }

  if (!clang::isa<clang::TagType>(canonical)) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument is not a C++ record or enum type",
      /*suggestion*/ //
      "pass a directly reflectable record/enum, "
      "or wrap scalar/fundamental values in a reflectable record"));
  }

  const auto &tag = clang::cast<clang::TagType>(canonical);

  if (!metadata_skips.empty()
    && metadata_skips.contains(meta::reflectable_type_id(ast, &tag))) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "metadata generation is disabled by omni::tweaks::skip_metadata",
      /*suggestion*/ //
      "remove the skip request or omit this reflected_call argument"));
  }

  const clang::TagDecl *const definition = tag.getDecl()->getDefinition();

  if (!definition) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "forward declarations without definitions are not allowed "
      "as reflected_call inputs",
      /*suggestion*/ //
      "include the definition before the reflected_call "
      "or pass a different reflectable type"));
  }

  if (definition_follows_reflected_call(ast, call, *definition, callers)) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "the reflected_call argument is incomplete at this call; "
      "its definition appears later in the translation unit",
      /*suggestion*/ //
      "ensure the type is fully defined upon instantiation of this reflected_call"));
  }

  if (tag.getDecl()->isInStdNamespace()) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument is a standard-library type; "
      "std:: types are not reflected directly",
      /*suggestion*/ //
      "pass a user record/enum directly; std:: wrappers may still be used "
      "as reflected fields or supported dependency routes"));
  }

  if (llvm::isa<clang::EnumType>(&tag)) {
    return reflected_call_arg{
      .type = type,
      .reflected_call_expr = arg_expr,
    };
  }

  const auto *record_type = llvm::dyn_cast<clang::RecordType>(&tag);
  const clang::CXXRecordDecl *record_decl =
    record_type ? llvm::dyn_cast<clang::CXXRecordDecl>(definition) : nullptr;

  if (!record_decl)
    record_decl = record_type
      ? llvm::dyn_cast<clang::CXXRecordDecl>(record_type->getDecl())
      : nullptr;

  if (!record_decl) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument is not a C++ record or enum type",
      /*suggestion*/ //
      "pass a directly reflectable C++ record/enum type"));
  }

  if (has_virtual_bases(*record_decl)) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument has a virtual base; "
      "records with virtual bases are not supported",
      /*suggestion*/ //
      "pass a record without virtual inheritance to reflected_call"));
  }

  if (llvm::isa<clang::ClassTemplatePartialSpecializationDecl>(record_decl)) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "reflected_call argument is a partial template specialization; "
      "partial specializations are not supported",
      /*suggestion*/ //
      "sanitize the type before reflection or use a supported "
      "primary record template instantiation"));
  }

  if (const auto *spec =
        llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(record_decl)) {
    const auto specialized = spec->getSpecializedTemplateOrPartial();

    if (specialized
          .dyn_cast<clang::ClassTemplatePartialSpecializationDecl *>()) {
      return std::unexpected(invalid_arg_error(
        /*reason*/ //
        "reflected_call argument is a partial template specialization; "
        "partial specializations are not supported",
        /*suggestion*/ //
        "sanitize the type before reflection or use a supported "
        "primary record template instantiation"));
    }

    if (clang::TSK_ExplicitSpecialization == spec->getSpecializationKind()) {
      return std::unexpected(invalid_arg_error(
        /*reason*/ //
        "reflected_call argument is an explicit record template "
        "specialization; explicit specializations are not supported",
        /*suggestion*/ //
        "pass an instantiation of the primary record template or a "
        "non-template reflectable wrapper"));
    }

    if (spec->getSpecializedTemplate()->hasAssociatedConstraints()) {
      return std::unexpected(invalid_arg_error(
        /*reason*/ //
        "constrained templates are not supported",
        /*suggestion*/ //
        "pass an unconstrained record type to reflected_call"));
    }
  }

  if (has_template_record_parent(record_decl->getDeclContext())) {
    return std::unexpected(invalid_arg_error(
      /*reason*/ //
      "records nested inside template records are not supported as "
      "reflected_call inputs",
      /*suggestion*/ //
      "move the nested record to namespace scope or wrap the instantiated "
      "type in a supported record"));
  }

  return reflected_call_arg{
    .type = type,
    .reflected_call_expr = arg_expr,
  };
}

std::expected<reflected_call_arg, reflected_call_arg_error>
  validate_reflected_call_expression(clang::Sema &sema,
    clang::ASTContext &ast,
    const clang::CXXOperatorCallExpr &call,
    const std::set<meta::type_id> &metadata_skips,
    ast::caller_cache &callers,
    const clang::Expr *arg_expr) {
  assert(arg_expr);

  const auto validate_arg = std::bind_front(validate_reflected_call_arg,
    std::ref(ast),
    std::cref(call),
    arg_expr,
    std::cref(metadata_skips),
    std::ref(callers));

  const std::optional type_arg = type_t_arg_type(arg_expr->getType());

  if (!type_arg)
    return validate_arg(unreferenced_type(arg_expr->getType()));

  return instantiate_type_t_arg(sema,
    *type_arg,
    arg_expr->getExprLoc(),
    callers)
    .transform_error( //
      [&ast, &call, arg_expr, type = *type_arg](std::string reason) //
      -> reflected_call_arg_error {
        return reflected_call_arg_error_from({
          .ast = ast,
          .call = call,
          .arg = *arg_expr,
          .rendered_type = reflected_call_arg_name(ast, type),
          .reason = std::move(reason),
        });
      })
    .and_then(validate_arg);
}

bool is_forward_declarable(const meta::reflectable &type) {
  const nm_qual_type &name = type.definition.type_name;
  const auto flags = type.definition.definition_flags;

  if (!name.name //
    || !name.enclosing_records.empty() //
    || type_definition::local & flags //
    || type_definition::non_public & flags) {
    return false;
  }

  return std::visit(
    []<reflectable_data Data>(const Data &data) {
      if constexpr (std::same_as<record_data, Data>) {
        return true;
      } else {
        static_assert(std::same_as<enum_data, Data>);
        return data.is_scoped || data.is_fixed;
      }
    },
    type.data);
}

bool is_nested_declarable(const meta::reflectable &type) {
  const nm_qual_type &name = type.definition.type_name;
  const auto flags = type.definition.definition_flags;

  if (!name.name //
    || name.enclosing_records.empty() //
    || name.enclosing_records.front().empty() //
    || type_definition::local & flags) {
    return false;
  }

  return !(type_definition::non_public & flags)
    || !type.public_access_path.steps.empty();
}

} // namespace meta::matches::impl

meta::source_file_context meta::matches::fold_out_of_scope_type_query(
  clang::ASTContext &ast,
  meta::source_file_context a,
  const clang::TypeLoc &type_loc) {
  // ad hoc: Clang gives a substituted visitor constraint the semantic
  // binding_t/meta_t type. Ignore it because the source names a template
  // parameter rather than spelling a reflection query.
  if (type_loc.getAs<clang::SubstTemplateTypeParmTypeLoc>())
    return a;

  // Generic visitor placeholders are substituted with binding_t during
  // overload resolution; the spelled `auto` is not a reflection query. Use its
  // spelling location because a surrounding macro may own the expansion one.
  if (std::invoke([&ast, &type_loc] {
        clang::Token token;
        return !clang::Lexer::getRawToken(
                 ast.getSourceManager().getSpellingLoc(type_loc.getBeginLoc()),
                 token,
                 ast.getSourceManager(),
                 ast.getLangOpts())
          && (token.is(clang::tok::kw_auto)
            // Raw lexing may preserve a keyword as a raw identifier.
            || (token.is(clang::tok::raw_identifier)
              && "auto" == token.getRawIdentifier()));
      })) {
    return a;
  }

  const auto *const decl = //
    fn::maybe(type_loc.getType()->getAs<clang::RecordType>())
      .transform([](const clang::RecordType *record) {
        return llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(
          record->getDecl());
      })
      .value_or(nullptr);

  if (!decl) {
    a.errors.internal.emplace_back(
      "reflection query TypeLoc did not resolve to a class template "
      "specialization");

    return a;
  }

  const clang::TemplateArgumentList &args = decl->getTemplateArgs();

  if (!std::ranges::all_of(args.asArray(), impl::is_concrete_template_arg)) {
    return a;
  }

  const clang::ClassTemplateDecl *tmpl = decl->getSpecializedTemplate();
  const std::string query =
    tmpl ? tmpl->getQualifiedNameAsString() : decl->getQualifiedNameAsString();

  return impl::append_invalid_reflection_query(std::move(a),
    ast,
    query,
    type_loc.getSourceRange(),
    type_loc.getSourceRange(),
    clang::DynTypedNode::create(type_loc),
    "reflection query class template instantiated during the tool run");
}

meta::source_file_context meta::matches::fold_out_of_scope_type_alias_query(
  clang::ASTContext &ast,
  meta::source_file_context a,
  const clang::TypeLoc &type_loc) {
  // While instantiating `visitor::operator()(record_meta_t<_M>)`, the alias
  // remains dependent and has no RecordType. The visitor body is deferred until
  // generated metadata exists. A concrete `record_meta_t<record>` does have a
  // RecordType and is an out-of-scope reflection query.
  if (!type_loc.getType()->getAs<clang::RecordType>())
    return a;

  // FIXME: Preserve the source-spelled public alias in diagnostics instead of
  // reporting its desugared meta_t/binding_t specialization.
  return fold_out_of_scope_type_query(ast, std::move(a), type_loc);
}

meta::source_file_context meta::matches::fold_out_of_scope_function_query(
  clang::ASTContext &ast,
  meta::source_file_context a,
  const clang::DeclRefExpr &query) {
  const auto *decl = llvm::dyn_cast<clang::FunctionDecl>(query.getDecl());

  if (!decl) {
    a.errors.internal.emplace_back(
      "reflection query DeclRefExpr did not resolve to a function template "
      "specialization");

    return a;
  }

  return impl::append_invalid_reflection_query(std::move(a),
    ast,
    decl->getQualifiedNameAsString(),
    query.getSourceRange(),
    query.getSourceRange(),
    clang::DynTypedNode::create(query),
    "reflection query function instantiated during the tool run");
}

// TODO: Investigate type-name customization independently of metadata.
// Generated forward declarations still limit which types can be named. Consider
// separate user-provided name-renderer and metadata specializations; establish
// concrete use cases before designing the interface. is_template() already lets
// users select their own naming logic without general-purpose type-name
// rendering.

// TODO: [high] Consider specialization_of<Template>() for skips without dummy
// arguments, accounting for C++11 and mixed template parameter signatures.
// General reflected_call support needs substantial template-metadata/tag
// design. CTAD-based return use cases remain speculative, while the visitor
// return type must already be known without body instantiation. Establish the
// benefit first.
meta::source_file_context fold_metadata_skips(const diagnostics &log,
  const clang::ASTContext &ast,
  meta::source_file_context context,
  const clang::ClassTemplateSpecializationDecl &declaration) {
  const auto &args = declaration.getTemplateArgs();
  if (1 != args.size()
    || clang::TemplateArgument::Pack != args.get(/*Types...=*/0).getKind()) {
    context.errors.internal.emplace_back(
      "invalid omni::tweaks::skip_metadata signature");

    return context;
  }

  return std::ranges::fold_left(args.get(/*Types...=*/0).pack_elements(),
    std::move(context),
    [&log, &ast, &declaration](meta::source_file_context state,
      const clang::TemplateArgument &arg) {
      if (clang::TemplateArgument::Type != arg.getKind()) {
        state.errors.internal.emplace_back(
          "invalid omni::tweaks::skip_metadata type argument");

        return state;
      }

      const clang::QualType type =
        ast.getCanonicalType(arg.getAsType().getNonReferenceType());
      if (const auto *tag = type->getAs<clang::TagType>())
        state.metadata_skips.emplace(meta::reflectable_type_id(ast, tag));

      const auto *specialization =
        llvm::dyn_cast_or_null<clang::ClassTemplateSpecializationDecl>(
          type->getAsCXXRecordDecl());

      std::string message = std::format("metadata skip requested at {}: {}",
        ast.getSourceManager()
          .getExpansionLoc(declaration.getPointOfInstantiation())
          .printToString(ast.getSourceManager()),
        specialization
          ? std::format("{} (primary template)",
              specialization->getSpecializedTemplate()
                ->getQualifiedNameAsString())
          : meta::canonical_type_id(ast, type.getTypePtr()));

      log(log_level::info, [&message] { return "\n" + message; });
      state.skip_request_messages.push_back(std::move(message));

      return state;
    });
}

meta::source_file_context meta::matches::fold_reflected_call(
  const diagnostics &log,
  clang::Sema &sema,
  clang::ASTContext &ast,
  ast::caller_cache &callers,
  meta::source_file_context a,
  const clang::CXXOperatorCallExpr &call) {
  if (call.getNumArgs() <= 2)
    return a;

  const clang::Type *call_object_type =
    ast.getCanonicalType(call.getArg(0)->getType())
      .getUnqualifiedType()
      .getTypePtr();

  const auto *call_object_decl = call_object_type->getAsCXXRecordDecl();

  if (!call_object_decl
    || "omni::reflected_call_t"
      != call_object_decl->getQualifiedNameAsString()) {
    return a;
  }

  for (std::expected arg : call.arguments()
      // Skip the reflected_call object and visitor arguments.
      | std::views::drop(2)
      | std::views::transform(
        std::bind_front(impl::validate_reflected_call_expression,
          std::ref(sema),
          std::ref(ast),
          std::cref(call),
          std::cref(a.metadata_skips),
          std::ref(callers)))) {
    if (!arg) {
      std::visit(
        [&a]<typename Error>(Error error) {
          if constexpr (std::same_as<diag::source_error, Error>) {
            a.errors.reflected_call_args.push_back(std::move(error));
          } else {
            static_assert(std::same_as<std::string, Error>);
            a.errors.internal.emplace_back(std::move(error));
          }
        },
        std::move(arg).error());

      continue;
    }

    std::expected reflected = meta::resolve_reflected_type(log,
      arg->type,
      sema,
      arg->reflected_call_expr->getExprLoc(),
      ast,
      a.resolved_concrete_types,
      a.metadata_skips,
      callers);

    if (!reflected) {
      a.errors.internal.emplace_back(std::move(reflected).error());

      continue;
    }

    const meta::type_id id =
      std::visit([](const auto &type) { return type.id; }, reflected->type);

    const meta::type_id concrete_id =
      std::visit([](const auto &type) { return type.concrete_id; },
        reflected->type);

    const meta::reflectable *resolved_type = std::visit(
      [&a]<typename Type>(const Type &type) -> const meta::reflectable * {
        if constexpr (std::same_as<meta::reflectable, Type>) {
          return &type;
        } else if constexpr (std::same_as<meta::already_reflected, Type>) {
          const auto found = std::ranges::find(a.reflected,
            type.concrete_id,
            &meta::reflectable::concrete_id);

          return a.reflected.end() == found ? nullptr : &*found;
        } else {
          static_assert(std::same_as<meta::non_reflectable, Type>);
          return nullptr;
        }
      },
      reflected->type);

    if (!resolved_type) {
      a.errors.internal.emplace_back(std::format(
        "validated reflected_call argument '{}' did not resolve to reflected "
        "metadata",
        id));

      continue;
    }

    a.direct_concrete_types.emplace(concrete_id);

    if (!impl::is_forward_declarable(*resolved_type)
      && !impl::is_nested_declarable(*resolved_type)) {
      const auto [reason, suggestion] = std::invoke([resolved_type] {
        const meta::type_definition &definition = resolved_type->definition;

        if (meta::type_definition::local & definition.definition_flags) {
          return std::pair{
            "local types are not supported as reflected_call inputs"sv,
            "move the type to namespace or public class scope"sv,
          };
        }

        if (meta::type_definition::non_public & definition.definition_flags) {
          return std::pair{
            "non-public types cannot be named by generated metadata"sv,
            "make the type public or pass a public reflectable wrapper"sv,
          };
        }

        if (!definition.type_name.name) {
          return std::pair{
            "unnamed types are not supported as reflected_call inputs"sv,
            "give the type a name or pass a named reflectable wrapper"sv,
          };
        }

        if (!definition.type_name.enclosing_records.empty()
          && definition.type_name.enclosing_records.front().empty()) {
          return std::pair{
            "types enclosed by unnamed records cannot be named by generated "
            "metadata"sv,
            "name the enclosing record or pass a named reflectable wrapper"sv,
          };
        }

        return std::pair{
          "this enum cannot be forward-declared by generated metadata"sv,
          "use a scoped enum or specify a fixed underlying type"sv,
        };
      });

      std::visit(
        [&a]<typename Error>(Error error) {
          if constexpr (std::same_as<diag::source_error, Error>) {
            a.errors.reflected_call_args.push_back(std::move(error));
          } else {
            static_assert(std::same_as<std::string, Error>);
            a.errors.internal.emplace_back(std::move(error));
          }
        },
        impl::reflected_call_arg_error_from({
          .ast = ast,
          .call = call,
          .arg = *arg->reflected_call_expr,
          .rendered_type = impl::reflected_call_arg_name(ast, arg->type),
          .reason = std::string{reason},
          .suggestion = std::string{suggestion},
        }));
    }

    a.skipped_virtual_base_dependencies.merge(
      reflected->skipped_virtual_base_dependencies);

    std::visit(
      [&a]<typename Type>(Type type) {
        a.resolved_types.emplace(type.id);
        a.resolved_concrete_types.emplace(type.concrete_id);

        if constexpr (std::same_as<meta::reflectable, Type>) {
          a.type_name_by_id.emplace(type.id, type.definition.type_name);
          a.reflected.emplace_back(std::move(type));
        } else if constexpr (std::same_as<meta::non_reflectable, Type>) {
          // Validation should reject non-reflectable direct arguments.
        } else {
          static_assert(std::same_as<meta::already_reflected, Type>);
        }
      },
      std::move(reflected->type));

    std::ranges::copy(reflected->dependencies
        | std::views::transform(&meta::reflectable::id),
      std::inserter(a.resolved_types, a.resolved_types.begin()));

    std::ranges::copy(reflected->dependencies
        | std::views::transform(&meta::reflectable::concrete_id),
      std::inserter(a.resolved_concrete_types,
        a.resolved_concrete_types.begin()));

    std::ranges::copy(reflected->dependencies
        | std::views::transform([](const meta::reflectable &dependency) {
            return std::pair{dependency.id, dependency.definition.type_name};
          }),
      std::inserter(a.type_name_by_id, a.type_name_by_id.end()));

    for (auto &[type, dependencies] : reflected->dependencies_by_type) {
      std::ranges::move(dependencies,
        std::inserter(a.dependencies_by_type[type],
          a.dependencies_by_type[type].end()));
    }

    for (const auto &[type, public_access_path] :
      reflected->public_access_path_by_type) {
      const auto found =
        std::ranges::find(a.reflected, type, &meta::reflectable::concrete_id);

      if (a.reflected.end() != found
        && (meta::type_definition::non_public
          & found->definition.definition_flags)
        && found->public_access_path.steps.empty()) {
        found->public_access_path = public_access_path;
      }
    }

    std::ranges::move(reflected->dependencies, std::back_inserter(a.reflected));
  }

  return a;
}

meta::source_file_context meta::matches::finalize(const diagnostics &log,
  meta::source_file_context ctx) {
  for (const meta::type_id &type_name : ctx.skipped_virtual_base_dependencies) {
    log(log_level::warning, [&type_name] {
      return std::format(
        "\nreflection dependency '{}' skipped: "
        "records with virtual bases are not supported.",
        type_name);
    });
  }

  // TODO(low): Consider a strict mode that promotes skipped methods to tool
  // errors.
  const std::set skipped_overloaded_methods = ctx.reflected
    | std::views::filter([](const meta::reflectable &candidate) {
        return std::holds_alternative<meta::record_data>(candidate.data);
      })
    | std::views::transform([](const meta::reflectable &type) {
        const auto &record = std::get<meta::record_data>(type.data);

        return record.skipped_overloaded_methods
          | std::views::transform([&type](const std::string &method) {
              return std::pair{type.concrete_id, method};
            })
          | std::ranges::to<std::vector>();
      })
    | std::views::join
    | std::ranges::to<std::set>();

  // TODO(high): Report the triggering reflection callsite and dependency path:
  // a string-like field can cause unrelated overloaded-method warnings, while
  // generated headers annotate declarations but not the calls that requested
  // them.
  for (const auto &[type, method] : skipped_overloaded_methods) {
    log(log_level::warning, [&type, &method] {
      return std::format(
        "\noverloaded public member function '{}::{}' skipped: "
        "overload resolution is not supported.",
        type,
        method);
    });
  }

  const auto unsupported_record_reason =
    [](const meta::reflectable &type) -> std::optional<std::string_view> {
    return std::visit(
      []<meta::reflectable_data Data>(const Data &data) //
      -> std::optional<std::string_view> {
        if constexpr (std::same_as<meta::record_data, Data>) {
          if (data.has_template_parent)
            return "records nested inside template records are not supported"sv;

          if (!data.template_info)
            return std::nullopt;

          switch (data.template_info->support) {
          case meta::template_data::supported:
            return std::nullopt;
          case meta::template_data::partial_specialization:
            return "partial template specializations are not supported"sv;
          case meta::template_data::explicit_specialization:
            return "explicit template specializations are not supported"sv;
          }

          assert(false && "unreachable");
          return std::nullopt;
        } else {
          static_assert(std::same_as<meta::enum_data, Data>);
          return std::nullopt;
        }
      },
      type.data);
  };

  const auto is_public_base = [&ctx](const meta::type_id &concrete_id) {
    return std::ranges::any_of(ctx.reflected,
      [&concrete_id](const meta::reflectable &type) {
        return std::visit(
          [&concrete_id](const meta::reflectable_data auto &data) {
            if constexpr (std::same_as<meta::record_data,
                            std::remove_cvref_t<decltype(data)>>) {
              return std::ranges::contains(data.public_bases,
                concrete_id,
                &meta::reflectable_reference::concrete_id);
            } else {
              return false;
            }
          },
          type.data);
      });
  };

  std::set<meta::type_id> skipped_concrete_types;

  for (const meta::reflectable &type : ctx.reflected) {
    if (ctx.direct_concrete_types.contains(type.concrete_id))
      continue;

    const std::optional record_reason = unsupported_record_reason(type);
    const std::optional reason = //
      record_reason.or_else([&type]() -> std::optional<std::string_view> {
        if (impl::is_forward_declarable(type)
          || impl::is_nested_declarable(type)) {
          return std::nullopt;
        }

        const auto flags = type.definition.definition_flags;
        if (meta::type_definition::local & flags)
          return "function-local types cannot be forward-declared for "
                 "generated metadata"sv;
        if (!type.definition.type_name.name)
          return "unnamed types cannot be named by generated metadata"sv;
        if (meta::type_definition::non_public & flags)
          return "non-public types cannot be named by generated metadata"sv;
        if (!type.definition.type_name.enclosing_records.empty()
          && type.definition.type_name.enclosing_records.front().empty())
          return "types enclosed by unnamed records cannot be named by "
                 "generated metadata"sv;

        return "the type cannot be named by a supported generated metadata route"sv;
      });

    if (!reason)
      continue;

    const bool public_base = is_public_base(type.concrete_id);
    log(log_level::warning, [&type, reason, public_base] {
      return public_base
        ? std::format(
            "\nunsupported public base dependency '{}' skipped "
            "(declared at {}): {}. "
            "Inherited fields from this base will not be reflected.",
            meta::format(type.definition.type_name),
            diag::format_location(type.definition.location),
            *reason)
        : std::format(
            "\nunsupported reflection dependency '{}' skipped "
            "(declared at {}): {}.",
            meta::format(type.definition.type_name),
            diag::format_location(type.definition.location),
            *reason);
    });

    skipped_concrete_types.emplace(type.concrete_id);
  }

  std::set reachable_types = ctx.direct_concrete_types;
  std::vector<meta::type_id> to_visit{ctx.direct_concrete_types.begin(),
    ctx.direct_concrete_types.end()};

  while (!to_visit.empty()) {
    const meta::type_id type = std::move(to_visit.back());
    to_visit.pop_back();

    if (!ctx.dependencies_by_type.contains(type))
      continue;

    for (const meta::type_id &dependency : ctx.dependencies_by_type.at(type)) {
      if (skipped_concrete_types.contains(dependency))
        continue;

      if (reachable_types.emplace(dependency).second)
        to_visit.push_back(dependency);
    }
  }

  std::set<meta::type_id> retained_concrete_types;
  std::erase_if(ctx.reflected, [&](const meta::reflectable &type) {
    return skipped_concrete_types.contains(type.concrete_id)
      || !reachable_types.contains(type.concrete_id)
      || !retained_concrete_types.emplace(type.concrete_id).second;
  });

  const std::set retained_types = ctx.reflected
    | std::views::transform(&meta::reflectable::id)
    | std::ranges::to<std::set>();

  // todo(high): add a CLI option to promote omitted unsupported public bases
  // from warnings to errors.
  for (meta::reflectable &type : ctx.reflected) {
    std::visit(
      [&retained_concrete_types](meta::reflectable_data auto &data) {
        if constexpr (std::same_as<meta::record_data,
                        std::remove_cvref_t<decltype(data)>>) {
          std::erase_if(data.public_bases,
            [&retained_concrete_types](const auto &base) {
              return !retained_concrete_types.contains(base.concrete_id);
            });
        }
      },
      type.data);
  }

  ctx.resolved_types = retained_types;
  std::ranges::copy(ctx.non_reflectable_types,
    std::inserter(ctx.resolved_types, ctx.resolved_types.end()));

  ctx.resolved_concrete_types = std::move(retained_concrete_types);
  ctx.resolved_as_dependency = ctx.reflected
    | std::views::filter([&ctx](const meta::reflectable &type) {
        return !ctx.direct_concrete_types.contains(type.concrete_id);
      })
    | std::views::transform(&meta::reflectable::id)
    | std::ranges::to<std::set>();

  ctx.type_name_by_id.clear();
  std::ranges::copy(ctx.reflected
      | std::views::transform([](const meta::reflectable &type) {
          return std::pair{type.id, type.definition.type_name};
        }),
    std::inserter(ctx.type_name_by_id, ctx.type_name_by_id.end()));

  return ctx;
}

namespace render::impl {

std::string format_primary_template_type_name(const meta::nm_qual_type &t,
  const std::string &primary_name) {
  return std::format("{}",
    std::array{
      std::span{t.enclosing_records},
      std::span{&primary_name, std::size_t{1}},
    } //
      | std::views::join //
      | std_c::views::join_with("::"sv) //
      | util::format_range);
}

std::string format_primary_template_qualified_type_name(
  const meta::nm_qual_type &t,
  const std::string &primary_name) {
  const std::vector namespace_names = t.namespaces //
    | std::views::transform(&meta::namespace_component::name)
    | std::ranges::to<std::vector>();

  return std::format("{}",
    std::array{
      std::span{namespace_names},
      std::span{t.enclosing_records},
      std::span{&primary_name, std::size_t{1}},
    } //
      | std::views::join //
      | std_c::views::join_with("::"sv) //
      | util::format_range);
}

std::string indentation(std::size_t level) {
  return std::string(level * 2, ' ');
}

std::string format_template_params(
  const std::vector<meta::template_param> &params,
  std::size_t indent_level) {
  const auto format_list = //
    [](this auto self,
      const std::vector<meta::template_param> &params,
      std::size_t level) -> std::string {
    std::string out;

    for (const auto &[index, param] : params | std_c::views::enumerate) {
      if (0 != index)
        out += std::format(",\n{}", indentation(level));

      out += std::visit(
        [self, level]<typename Param>(const Param &p) -> std::string {
          if constexpr (std::same_as<meta::template_type_param, Param>) {
            return std::format("typename{}{}", p.is_pack ? "..." : " ", p.name);
          } else if constexpr (std::same_as<meta::template_value_param,
                                 Param>) {
            return std::format("{}{}{}",
              p.type,
              p.is_pack ? "..." : " ",
              p.name);
          } else {
            static_assert(std::same_as<meta::template_template_param, Param>);

            return std::format("template <\n{0}{1}\n{2}> class{3}{4}",
              indentation(level + 1),
              self(p.params, level + 1),
              indentation(level),
              p.is_pack ? "..." : " ",
              p.name);
          }
        },
        param);
    }

    return out;
  };

  return format_list(params, indent_level);
}

std::string format_template_args(const meta::template_data &t) {
  return std::format("{}",
    t.params //
      | std::views::transform([](const meta::template_param &param) {
          return std::visit(
            [](const auto &p) {
              return std::format("{}{}", p.name, p.is_pack ? "..." : "");
            },
            param);
        }) //
      | std_c::views::join_with(", "sv) //
      | util::format_range);
}

std::string namespace_opening(const meta::namespace_component &ns) {
  return std::format("{}namespace {} {{",
    ns.is_inline ? "inline " : "",
    ns.name);
}

std::string forward_declaration(const meta::reflectable &t) {
  assert(t.definition.type_name.name);

  const auto format_data_sum =
    [name = meta::format_type_name(t.definition.type_name), &t]<typename... U>(
      const std::variant<U...> &data) -> std::string {
    return std::visit(
      [&name, &t]<typename T>(const T &data) -> std::string {
        if constexpr (std::same_as<meta::enum_data, T>) {
          return std::format("enum {}{}{};",
            data.is_scoped ? "class " : "",
            name,
            data.is_fixed ? std::format(" : {}", data.underlying_type) : "");
        } else {
          static_assert(std::same_as<meta::record_data, T>);
          const meta::record_data &struct_data = data;

          if (struct_data.template_info) {
            return std::format("template <\n  {}\n>\n{} {};",
              format_template_params(struct_data.template_info->params, 1),
              struct_data.type,
              format_primary_template_type_name(t.definition.type_name,
                struct_data.template_info->primary_name));
          }

          return std::format("{} {};", struct_data.type, name);
        }
      },
      data);
  };

  return //
    std::ranges::to<std::string>( //
      std::array{
        t.definition.type_name.namespaces //
          | std::views::transform(namespace_opening) //
          | std_c::views::join_with("\n"sv) //
          | std::ranges::to<std::string>(),

        std::format("// declared at: {}\n{}",
          diag::format_location(t.definition.location),
          format_data_sum(t.data)),

        t.definition.type_name.namespaces //
          | std::views::reverse //
          | std::views::transform([](const meta::namespace_component &ns) {
              return std::format("}} // namespace {}", ns.name);
            }) //
          | std_c::views::join_with("\n"sv) //
          | std::ranges::to<std::string>(),
      } //
      | std::views::filter([](std::string_view s) { return !s.empty(); }) //
      | std_c::views::join_with("\n"sv));
}

} // namespace render::impl

namespace render {

std::expected<fs::path, std::string> write_dependencies_file(
  const fs::path &generated_file,
  const util::viewable_range_of<fs::path> auto &includes) {
  fs::path depfile = generated_file;
  depfile += ".d";

  if (auto parent = depfile.parent_path(); !parent.empty()) {
    if (std::error_code ec; (fs::create_directories(parent, ec), ec)) {
      return std::unexpected(std::format("create_directories('{}'): {}",
        depfile.string(),
        ec.message()));
    }
  }

  fs::path tmp = depfile;
  tmp += ".tmp";

  std::ofstream os(tmp, std::ios::out | std::ios::trunc);
  if (!os)
    return std::unexpected(std::format("open('{}')", depfile.string()));

  const auto esc = [](std::string_view s) -> std::string {
    std::string out;
    out.reserve(s.size());
#if defined(__COSMOPOLITAN__)
    // Native Windows build systems cannot resolve Cosmo's /C/... drive mounts.
    if (IsWindows() && 3 <= s.size() && '/' == s[0]
      && std::isalpha(static_cast<unsigned char>(s[1])) && '/' == s[2]) {
      out += s[1];
      out += ':';
      s.remove_prefix(2);
    }
#endif
    for (char c : s) {
      if (c == ' ' || c == '\\' || c == '#')
        out.push_back('\\');
      out.push_back(c);
    }
    return out;
  };

  os << std::format("{}:{}\n",
    esc(generated_file.string()),
    std::ranges::empty(includes)
      ? std::string{}
      : std::format(" \\\n  {}\n",
          includes //
            | std::views::transform(
              [&](const fs::path &p) { return esc(p.string()); }) //
            | std_c::views::join_with(" \\\n  "sv) //
            | util::format_range));

  os.close();
  if (!os)
    return std::unexpected(std::format("write/close('{}')", depfile.string()));

  if (std::error_code ec; (fs::rename(tmp, depfile, ec), ec)) {
    std::invoke([&tmp] {
      std::error_code ec;
      fs::remove(tmp, ec);
    });

    return std::unexpected(
      std::format("rename('{}'): {}", depfile.string(), ec.message()));
  }

  return depfile;
}

} // namespace render

app_error processing_error(const fs::path &source, std::string error) {
  return {
    .code = -1,
    .message = std::format("\nFailed to process '{}' with error: {}",
      source.string(),
      std::move(error)),
  };
}

std::expected<fs::path, app_error> infer_resource_dir(const char *argv0) {
  const fs::path executable =
    llvm::sys::fs::getMainExecutable(argv0, (void *)(intptr_t)&cli::parse);

  if (executable.empty()) {
    return std::unexpected(app_error{
      .code = -1,
      .message =
        "Failed to infer Clang resource dir: executable path is unknown. Pass --resource-dir explicitly.",
    });
  }

  const fs::path clang_dir =
    executable.parent_path().parent_path() / "share/omnirefl/clang";

  if (std::error_code ec; !fs::is_directory(clang_dir, ec)) {
    return std::unexpected(app_error{
      .code = -1,
      .message = std::format(
        "Failed to infer Clang resource dir: {} is not a directory.{}Pass --resource-dir explicitly.",
        clang_dir.generic_string(),
        ec ? std::format(" Error: {}. ", ec.message()) : " "),
    });
  }

  struct resource_dir_scan {
    std::vector<fs::path> candidates;
    std::vector<std::string> skipped;
  };

  const resource_dir_scan scan = std::ranges::fold_left(
    fs::directory_iterator(clang_dir),
    resource_dir_scan{},
    [](resource_dir_scan acc, const fs::directory_entry &entry) {
      const bool is_dir = std::invoke([&entry, &acc] {
        std::error_code ec;
        const bool result = entry.is_directory(ec);
        if (ec) {
          acc.skipped.push_back(
            std::format("{}: {}", entry.path().generic_string(), ec.message()));
        }
        return !ec && result;
      });

      if (!is_dir)
        return acc;

      const bool has_include = std::invoke([&entry, &acc] {
        std::error_code ec;
        const fs::path include = entry.path() / "include";
        const bool result = fs::is_directory(include, ec);
        if (ec) {
          acc.skipped.push_back(
            std::format("{}: {}", include.generic_string(), ec.message()));
        }
        return !ec && result;
      });

      if (has_include)
        acc.candidates.push_back(entry.path());

      return acc;
    });

  if (1 == scan.candidates.size())
    return scan.candidates.front();

  return std::unexpected(app_error{
    .code = -1,
    .message = std::format(
      "Failed to infer Clang resource dir: {} contains {} candidate(s).{}Pass --resource-dir explicitly.",
      clang_dir.generic_string(),
      scan.candidates.size(),
      scan.skipped.empty() //
        ? " "
        : std::format("\nSkipped entries:\n{}\n",
            scan.skipped //
              | std_c::views::join_with("\n"sv) //
              | util::format_range)),
  });
}

std::optional<log_level> parse_log_level(std::string_view name) {
  static const std::map<std::string_view, log_level> log_level_by_name =
    log_levels //
    | std::views::transform(
      [](const auto &level) { return std::pair{level.second, level.first}; }) //
    | std::ranges::to<std::map<std::string_view, log_level>>();

  if (!log_level_by_name.contains(name))
    return std::nullopt;

  return log_level_by_name.at(name);
}

std::expected<cli::options, app_error> cli::parse(int argc,
  const char *const *argv) noexcept {
  // refactorme: app description and cli parameters should be at the start
  // of the file for clear undestanding, before 'main'
  CLI::App app{
    "\nC++ reflection header generator."
    "\n"
    "\nGenerates a .hpp header containing reflection metadata for a given .cpp file."
    "\nThe header must be implicitly included at the start of the translation unit."
    "\n"
    "\nUsage: omnirefl -o <reflection.hpp> -c <source.cpp> -- <compiler command...>",
  };

  app.set_version_flag("--version",
    std::format("omnirefl {} (commit {}, LLVM {})",
      OMNIREFL_VERSION,
      std::string_view{OMNIREFL_COMMIT}.empty() //
        ? "unknown"
        : OMNIREFL_COMMIT,
      LLVM_VERSION_STRING));

  CLI::Option *const resource_dir = //
    app
      .add_option("--resource-dir",
        "Override inferred Clang resource directory.")
      ->check(CLI::ExistingDirectory);

  CLI::Option *const source = //
    app.add_option("-c", ".cpp file path to run the tool on.")
      ->type_name("FILE")
      ->check(CLI::ExistingFile)
      ->required();

  CLI::Option *const out = //
    app.add_option("-o,--out", "output directory (may contain filename)")
      ->type_name("PATH")
      ->default_val(fs::current_path().generic_string());

  CLI::Option *const no_annotations = //
    app
      .add_flag("--no-annotations",
        "Disable reflected documentation comment annotations.")
      ->configurable(false);

  const std::string log_level_help = std::format("Log level: {}.",
    log_levels //
      | std::views::values | std_c::views::join_with(", "sv)
      | util::format_range);

  CLI::Option *const cli_log_level = //
    app.add_option("--log-level", log_level_help)
      ->check(CLI::IsMember(log_levels | std::views::values
        | std::ranges::to<std::vector<std::string>>()))
      ->default_val(std::format("{}", log_level::info))
      ->configurable(false);

  CLI::Option *const timings = //
    app
      .add_flag("--timings",
        "Print action timings. Defaults to enabled unless --log-level silent is "
        "selected.")
      ->configurable(false);

  app.allow_extras();

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError &e) {
    std::stringstream ss;
    const auto code = app.exit(e, ss, ss);
    return std::unexpected(app_error{
      .code = code,
      .message = std::move(ss).str(),
    });
  }

  std::vector flags = app.remaining();
  if (!flags.empty() && "--" == flags.front())
    flags.erase(flags.begin());

  if (flags.empty()) {
    return std::unexpected(app_error{
      .code = -1,
      .message = "Missing compiler command after `--`.",
    });
  }

  const fs::path parsed_source =
    fs::absolute(source->as<fs::path>()).lexically_normal();

  const std::string level = cli_log_level->as<std::string>();
  const std::optional parsed_level = parse_log_level(level);
  if (!parsed_level) {
    return std::unexpected(app_error{
      .code = -1,
      .message = std::format("Unknown log level: {}", level),
    });
  }

  std::expected parsed_resource_dir = 0 == resource_dir->count()
    ? infer_resource_dir(argv[0])
    : std::expected<fs::path, app_error>{resource_dir->as<fs::path>()};

  if (!parsed_resource_dir)
    return std::unexpected(std::move(parsed_resource_dir).error());

  return options{
    .source = parsed_source,
    .flags = std::move(flags),
    .out = out->as<fs::path>(),
    .resource_dir = std::move(*parsed_resource_dir),
    .annotations = !no_annotations->as<bool>(),
    .level = *parsed_level,
    .timings = 0 == timings->count() ? log_level::silent != *parsed_level
                                     : timings->as<bool>(),
  };
}

std::expected<llvm::opt::InputArgList, std::string>
  parse_driver_args(std::span<const std::string> flags, bool cl_style) {
  std::vector<const char *> cli_ref;
  cli_ref.reserve(flags.size());
  std::ranges::transform(flags,
    std::back_inserter(cli_ref),
    [](std::string_view s) { return s.data(); });

  unsigned missing_arg, missing_arg_c;

  // ad hoc: this allows to translate to cc1 options (i.e. msvc -> cc1)
  llvm::opt::InputArgList argList = clang::getDriverOptTable().ParseArgs(
    llvm::ArrayRef(cli_ref.data(), cli_ref.data() + cli_ref.size()),
    missing_arg,
    missing_arg_c,
    llvm::opt::Visibility{static_cast<unsigned>(cl_style
        ? clang::options::ClangOption | clang::options::CLOption
        : clang::options::ClangOption)});

  if (missing_arg != missing_arg_c) {
    return std::unexpected(
      std::format("Error: Missing argument for option at index {}\n",
        missing_arg));
  }
  return argList;
}

// Ad hoc: embedded Clang retired these backend code-generation switches.
// Match only whole unknown options at the driver and cc1 boundaries so
// forwarded options and identical header/macro operands remain distinct.
// REFACTORME: [high] Move retired switches into compiler compatibility profiles.
bool is_retired_codegen_option(const llvm::opt::Arg &a) {
  static constexpr std::array flags{
    "-fexperimental-new-pass-manager"sv,
    "-fno-experimental-new-pass-manager"sv,
  };
  return llvm::opt::Option::UnknownClass == a.getOption().getKind()
    && std::ranges::contains(flags, std::string_view{a.getSpelling()});
}

std::vector<std::string> filter_tool_irrelevant_args(
  const llvm::opt::InputArgList &args) {
  namespace options = clang::options;

  // ad hoc: preserve frontend options by default, but treat driver action,
  // linker, output and optimization groups as outside reflection fidelity.
  // Optimization-defined macros are consequently not modeled.

  // ad hoc: PCH state is not reusable after omnirefl replaces the source,
  // resource directory and frontend action. Keep the manual option list close
  // to the filter that discards it.
  static constexpr std::array k_pch_option_ids{
    options::OPT_include_pch,
    options::OPT_fpch_codegen,
    options::OPT_fpch_debuginfo,
    options::OPT_fpch_instantiate_templates,
    options::OPT_fpch_preprocess,
    options::OPT_fpch_validate_input_files_content,
    options::OPT_pch_through_hdrstop_create,
    options::OPT_pch_through_hdrstop_use,
    options::OPT_pch_through_header_EQ,
    options::OPT__SLASH_Fp,
    options::OPT__SLASH_Yc,
    options::OPT__SLASH_Yd,
    options::OPT__SLASH_Yl,
    options::OPT__SLASH_Yu,
  };

  llvm::opt::ArgStringList rendered;
  for (const llvm::opt::Arg *arg : args) {
    const llvm::opt::Option option = arg->getOption().getUnaliasedOption();

    if (is_retired_codegen_option(*arg)
      || llvm::opt::Option::InputClass == option.getKind()
      || option.hasFlag(options::LinkOption)
      || option.hasFlag(options::LinkerInput)
      || option.matches(options::OPT_Action_Group)
      || option.matches(options::OPT_M_Group)
      || option.matches(options::OPT_O_Group)
      || options::OPT_o == option.getID()
      || options::OPT__SLASH_Fo == option.getID()
      || options::OPT_resource_dir == option.getID()
      || options::OPT_working_directory == option.getID()
      || std::ranges::contains(k_pch_option_ids, option.getID())) {
      continue;
    }

    // Preserve user-written aliases such as /external:I and /FI when the
    // filtered arguments are passed back to clang-cl.
    if (const llvm::opt::Arg *alias = arg->getAlias())
      alias->render(args, rendered);
    else
      arg->render(args, rendered);
  }

  return rendered //
    | std::views::transform(omni::fn::as<std::string>()) //
    | std::ranges::to<std::vector>();
}

// FIXME(high): Remove SDK and system-header discovery from Omnirefl. The tool
// runs within an already configured build, where header paths are stable
// inputs; changing them invalidates that configuration. C++ does not require
// system headers, so any required paths are the user/build system's
// responsibility. Omnirefl must not launch discovery processes; move optional
// SDK discovery to the planned standalone tool.
auto pipeline::to_compiler_invocation(const diagnostics &log,
  const cli::options &cli_args) noexcept
  -> std::expected<compiler_invocation, app_error> {
  namespace options = clang::options;
  const fs::path &resource_dir = cli_args.resource_dir;
  const fs::path &source = cli_args.source;
  const std::vector<std::string> &raw_flags = cli_args.flags;
  const std::string source_path = source.generic_string();
  const bool windows_drive_mount_used = 3 <= source_path.size()
    && '/' == source_path[0]
    && std::isalpha(static_cast<unsigned char>(source_path[1]))
    && '/' == source_path[2];
  const std::string driver_source = windows_drive_mount_used
    ? std::format("{}:{}", source_path[1], source_path.substr(2))
    : source_path;

  // Omnirefl supplies its own source and produces no compiler output.
  static constexpr std::array k_ignored_action_options{
    "-c"sv,
    "/c"sv,
  };

  static constexpr std::array k_ignored_output_options{
    "-o"sv,
    "/Fo"sv,
    "/Fo:"sv,
  };

  static constexpr std::array k_cl_driver_names{
    "cl"sv,
    "cl.exe"sv,
    "clang-cl"sv,
    "clang-cl.exe"sv,
  };

  const std::string compiler_name =
    llvm::StringRef{fs::path(raw_flags.front()).filename().string()}.lower();

  const bool invoked_as_cl =
    std::ranges::contains(k_cl_driver_names, compiler_name);

  const bool cl_style =
    invoked_as_cl || std::ranges::contains(raw_flags, "--driver-mode=cl"sv);

  // std::views::pairwise is unavailable in Cosmopolitan's libc++; this variant
  // preserves boundary flags by making their missing neighbors optional.
  struct flag_context {
    std::optional<std::string_view> previous;
    std::string_view current;
    std::optional<std::string_view> next;
  };

  const auto flag_contexts = [&raw_flags] {
    return std::views::iota(raw_flags.cbegin(), raw_flags.cend()) //
      | std::views::transform(
        [begin = raw_flags.cbegin(), end = raw_flags.cend()](const auto flag) {
          const auto next = std::ranges::next(flag);
          return flag_context{
            begin == flag
              ? std::optional<std::string_view>{}
              : std::optional<std::string_view>{
                  *std::ranges::prev(flag),
                },
            std::string_view{*flag},
            end == next
              ? std::optional<std::string_view>{}
              : std::optional<std::string_view>{*next},
          };
        });
  };

  const auto flags = flag_contexts() //
    | std::views::filter([](const auto &flag) {
        const bool ignored_output_value = flag.previous.has_value()
          && std::ranges::contains(k_ignored_output_options, *flag.previous);

        return !ignored_output_value
          && !std::ranges::contains(k_ignored_action_options, flag.current)
          && !std::ranges::contains(k_ignored_output_options, flag.current);
      })
    | std::views::transform(
      [windows_drive_mount_used](const flag_context &flag) -> std::string {
        if (!windows_drive_mount_used || 4 > flag.current.size()
          || '@' != flag.current[0]
          || !std::isalpha(static_cast<unsigned char>(flag.current[1]))
          || ':' != flag.current[2]
          || ('/' != flag.current[3] && '\\' != flag.current[3])) {
          return std::string{flag.current};
        }

        // The Windows host passes @C:/... response files, while an APE opens
        // the same drive through its /C/... mount.
        std::string mounted{"@/"};
        mounted += flag.current[1];
        mounted += flag.current.substr(3);
        std::ranges::replace(mounted, '\\', '/');
        return mounted;
      }) //
    | std::ranges::to<std::vector<std::string>>();

  const std::optional<std::string> response_file_directory =
    std::invoke([&flag_contexts] -> std::optional<std::string> {
      const auto flags = flag_contexts() | std::views::reverse;

      const auto found = std::ranges::find_if(flags, [](const auto &flag) {
        return flag.current.starts_with("-working-directory="sv)
          || ("-working-directory"sv == flag.current && flag.next.has_value());
      });

      if (flags.end() == found)
        return std::nullopt;

      const auto found_flag = *found;
      constexpr std::string_view k_joined = "-working-directory=";
      const std::string_view directory = //
        found_flag.current.starts_with(k_joined) //
        ? found_flag.current.substr(k_joined.size())
        : *found_flag.next;

      return fs::absolute(directory).lexically_normal().generic_string();
    });

  // ad hoc: approximate driver response-file expansion by selecting the
  // tokenizer from the invocation style and compile-command directory.
  const std::expected expanded_flags = //
    std::invoke([&flags,
                  response_file_directory,
                  cl_style,
                  &source_path,
                  windows_drive_mount_used] //
      -> std::expected<std::vector<std::string>, std::string> {
      llvm::BumpPtrAllocator allocator;
      llvm::SmallVector<const char *> args;
      std::ranges::transform(flags,
        std::back_inserter(args),
        &std::string::c_str);

      llvm::cl::ExpansionContext expansion{allocator,
        cl_style //
          ? llvm::cl::TokenizeWindowsCommandLine
          : llvm::cl::TokenizeGNUCommandLine};

      if (response_file_directory)
        expansion.setCurrentDir(*response_file_directory);

      if (llvm::Error error = expansion.expandResponseFiles(args))
        return std::unexpected(llvm::toString(std::move(error)));

      if (const auto unexpanded = std::ranges::find_if(args,
            [](std::string_view arg) { return arg.starts_with('@'); });
        args.end() != unexpanded) {
        return std::unexpected(
          std::format("failed to expand compiler response file: {}",
            *unexpanded));
      }

      return args //
        | std::views::transform(
          [&source_path, windows_drive_mount_used](
            std::string_view arg) -> std::string {
            if (!windows_drive_mount_used)
              return std::string{arg};

            std::string mounted;
            if (3 <= arg.size() && '/' == arg[0]
              && std::isalpha(static_cast<unsigned char>(arg[1]))
              && '/' == arg[2]) {
              mounted = arg;
            } else if (3 <= arg.size()
              && std::isalpha(static_cast<unsigned char>(arg[0]))
              && ':' == arg[1] && ('/' == arg[2] || '\\' == arg[2])) {
              // Paths expanded from response files have not passed through
              // the APE's drive-mount translation.
              mounted = '/';
              mounted += arg[0];
              mounted += arg.substr(2);
            } else {
              return std::string{arg};
            }
            std::ranges::replace(mounted, '\\', '/');

            std::string input{mounted};
            for (std::size_t dollar = input.find("$$");
              std::string::npos != dollar;
              dollar = input.find("$$", dollar + 1)) {
              input.erase(dollar, 1);
            }

            const std::string extension = fs::path{input}.extension().string();
            const clang::InputKind input_kind =
              clang::FrontendOptions::getInputKindForExtension(
                llvm::StringRef{extension}.drop_front(!extension.empty()));

            // clang-cl interprets /D/... as a macro option. Present source
            // inputs using drive spelling until the driver has classified
            // them, while leaving frontend option paths mounted for the APE.
            if (source_path == input
              || (!input_kind.isUnknown() && !input_kind.isHeader()))
              return std::format("{}:{}", input[1], input.substr(2));

            return mounted;
          }) //
        | std::ranges::to<std::vector>();
    });

  if (!expanded_flags)
    return std::unexpected(processing_error(source, expanded_flags.error()));

  const auto to_vector_of_raw_pointers =
    [](const std::vector<std::string> &v) -> std::vector<const char *> {
    return v //
      | std::views::transform(&std::string::c_str)
      | std::ranges::to<std::vector>();
  };

  log(log_level::debug, [&raw_flags] {
    return std::format("\ninput flags:\n{}",
      raw_flags | std_c::views::join_with("\n"sv) | util::format_range);
  });

  const std::expected normalized_args =
    parse_driver_args(std::span{*expanded_flags}.subspan(1), cl_style);

  if (!normalized_args)
    return std::unexpected(processing_error(source, normalized_args.error()));

  const std::optional<std::string> compile_directory =
    std::invoke([&normalized_args] -> std::optional<std::string> {
      const auto *working_directory =
        normalized_args->getLastArgNoClaim(options::OPT_working_directory);

      if (!working_directory)
        return std::nullopt;

      return fs::absolute(working_directory->getValue())
        .lexically_normal()
        .generic_string();
    });

  const std::vector compiler_sources =
    normalized_args->getAllArgValues(options::OPT_INPUT) //
    | std::views::transform(
      [&compile_directory, &driver_source, &source, windows_drive_mount_used](
        std::string_view input) {
        if (driver_source == input)
          return source;

        const auto resolve = [&compile_directory, windows_drive_mount_used](
                               std::string_view input) {
          std::string mounted{input};
          if (windows_drive_mount_used && 3 <= mounted.size()
            && std::isalpha(static_cast<unsigned char>(mounted[0]))
            && ':' == mounted[1] && ('/' == mounted[2] || '\\' == mounted[2])) {
            mounted = '/' + mounted.substr(0, 1) + mounted.substr(2);
            std::ranges::replace(mounted, '\\', '/');
          }

          return fs::absolute(compile_directory //
              ? fs::path{*compile_directory} / mounted
              : fs::path{mounted})
            .lexically_normal();
        };

        const fs::path compiler_source = resolve(input);
        if (source == compiler_source)
          return compiler_source;

        // ad hoc: CMake escapes a literal '$' as '$$' in
        // compile_commands.json. Try the exact spelling first so a real '$$'
        // path remains unchanged.
        std::string cmake_unescaped{input};
        for (std::size_t dollar = cmake_unescaped.find("$$");
          std::string::npos != dollar;
          dollar = cmake_unescaped.find("$$", dollar + 1)) {
          cmake_unescaped.erase(dollar, 1);
        }

        return resolve(cmake_unescaped);
      })
    | std::ranges::to<std::vector>();

  const auto conflicting_source = std::ranges::find_if(compiler_sources,
    [&source](const auto &candidate) { return source != candidate; });

  if (compiler_sources.end() != conflicting_source)
    log(log_level::warning, [&conflicting_source, &source] {
      return std::format(
        "warning: compiler source after `--` differs from omnirefl `-c`; "
        "ignoring '{}', using '{}'\n",
        conflicting_source->generic_string(),
        source.generic_string());
    });

  const std::vector driver_args = filter_tool_irrelevant_args(*normalized_args);

  const bool driver_mode_cl = std::invoke([&normalized_args] {
    if (const auto *dm =
          normalized_args->getLastArgNoClaim(options::OPT_driver_mode))
      return std::string_view(dm->getValue()) == "cl";
    return false;
  });

  const bool msvc_used =
    std::invoke([&normalized_args, driver_mode_cl, invoked_as_cl] {
      const bool has_msvc_style_args =
        normalized_args->hasArg(options::OPT__SLASH_D,
          options::OPT__SLASH_U,
          options::OPT__SLASH_I,
          options::OPT__SLASH_FI);

      return driver_mode_cl || invoked_as_cl || has_msvc_style_args;
    });

  const auto target_triple = std::invoke([&] -> std::optional<std::string> {
    if (const auto *target =
          normalized_args->getLastArgNoClaim(options::OPT_target))
      return llvm::Triple::normalize(target->getValue());

    // FIXME(high): Remove compiler-name target discovery from this function.
    // The configured build should provide an explicit target; the planned
    // standalone discovery tool may supply one when no build system does.
    if (compiler_name.starts_with("x86_64-w64-mingw32-"))
      return "x86_64-w64-windows-gnu";
    if (compiler_name.starts_with("i686-w64-mingw32-"))
      return "i686-w64-windows-gnu";
    return std::nullopt;
  });

  // FIXME(high): The process triple describes the binary that built Omnirefl,
  // not necessarily the platform executing a Cosmopolitan APE. Treat it only
  // as a fallback when the configured build did not provide a target.
  const llvm::Triple process_triple{llvm::sys::getProcessTriple()};

  const std::string driver_triple = std::invoke([&] {
    llvm::Triple triple = target_triple //
      ? llvm::Triple{*target_triple}
      : process_triple;

    if (msvc_used) {
      triple.setOS(llvm::Triple::Win32);
      triple.setEnvironment(llvm::Triple::MSVC);
    } else if (!target_triple && windows_drive_mount_used) {
      // refactorme(cosmo_runtime): review runtime-platform detection.
      // ad hoc: a Cosmopolitan process triple identifies its build target, not
      // the operating system currently executing the APE. Drive-mounted source
      // paths identify a native Windows compiler invocation without spawning
      // the compiler once per instrumentation run.
      triple.setVendor(llvm::Triple::PC);
      triple.setOS(llvm::Triple::Win32);
      triple.setEnvironment(llvm::Triple::GNU);
    }

    return triple.str();
  });

  // Clang is hosted by default. An explicit freestanding invocation does not
  // imply access to platform SDK headers and remains valid without a sysroot.
  if (llvm::Triple{driver_triple}.isMacOSX()
    && !normalized_args->hasFlag(options::OPT_ffreestanding,
      options::OPT_fhosted,
      /*Default=*/false)
    && !normalized_args->hasArg(options::OPT_isysroot,
      options::OPT__sysroot_EQ)) {
    log(log_level::warning,
      "warning: hosted macOS compiler invocation has no SDK path; system "
      "headers may be unavailable; pass '-isysroot <path>' in the compiler "
      "arguments after '--'\n");
  }

  const bool mingw_used = llvm::Triple(driver_triple).isWindowsGNUEnvironment();
  const bool mingw_gcc_used = mingw_used
    && ("g++" == compiler_name || "g++.exe" == compiler_name
      || compiler_name.ends_with("-g++")
      || compiler_name.ends_with("-g++.exe"));

  // FIXME(high): Remove MinGW compiler-layout discovery from this function.
  // It probes compiler-relative and system directories on every invocation;
  // the configured build or planned standalone tool should provide the paths.
  const std::vector<fs::path> mingw_include_paths = std::invoke([&] {
    std::vector<fs::path> paths;
    if (!mingw_used || raw_flags.empty())
      return paths;

    const std::string compiler_name =
      fs::path(raw_flags.front()).filename().string();

    std::string gcc_machine = std::invoke([&] {
      if (compiler_name.starts_with("x86_64-w64-mingw32-"))
        return std::string{"x86_64-w64-mingw32"};
      if (compiler_name.starts_with("i686-w64-mingw32-"))
        return std::string{"i686-w64-mingw32"};
      return std::string{};
    });

    const fs::path compiler_path = std::invoke([&] {
      std::string compiler{raw_flags.front()};
      if (windows_drive_mount_used && 3 <= compiler.size()
        && std::isalpha(static_cast<unsigned char>(compiler[0]))
        && ':' == compiler[1] && ('/' == compiler[2] || '\\' == compiler[2])) {
        // refactorme(cosmo_windows_path): review runtime path translation.
        // ad hoc: resolve the compiler through the APE's mounted Windows drive.
        compiler = '/' + compiler.substr(0, 1) + compiler.substr(2);
        std::ranges::replace(compiler, '\\', '/');
      }

      std::error_code ec;
      return fs::weakly_canonical(compiler, ec);
    });

    const fs::path compiler_root = compiler_path.parent_path().parent_path();

    if (gcc_machine.empty()) {
      if ("mingw64" == compiler_root.filename())
        gcc_machine = "x86_64-w64-mingw32";
      else if ("mingw32" == compiler_root.filename())
        gcc_machine = "i686-w64-mingw32";
    }

    if (fs::is_directory(compiler_root / "include/c++/v1")) {
      std::array ordered = {
        compiler_root / "include/c++/v1",
        compiler_root / "include",
      };

      std::ranges::copy(ordered | std::views::filter([](const fs::path &path) {
        return fs::is_directory(path);
      }),
        std::back_inserter(paths));

      const fs::path clang_root = compiler_root / "lib/clang";
      if (fs::is_directory(clang_root)) {
        std::vector<fs::path> candidates;
        std::ranges::copy(fs::directory_iterator(clang_root)
            | std::views::filter([](const fs::directory_entry &entry) {
                return entry.is_directory();
              })
            | std::views::transform(&fs::directory_entry::path),
          std::back_inserter(candidates));

        std::ranges::sort(candidates);
        if (!candidates.empty()
          && fs::is_directory(candidates.back() / "include"))
          paths.emplace_back(candidates.back() / "include");
      }

      return paths;
    }

    if (gcc_machine.empty())
      return paths;

    const std::string compiler_variant =
      compiler_path.filename().string().contains("posix") ? "posix" : "win32";

    fs::path gcc_root = compiler_root / "lib/gcc" / gcc_machine;
    if (!fs::is_directory(gcc_root))
      gcc_root = fs::path("/usr/lib/gcc") / gcc_machine;
    if (!fs::is_directory(gcc_root))
      return paths;

    std::vector<fs::path> candidates;
    std::ranges::copy(fs::directory_iterator(gcc_root)
        | std::views::filter(
          [](const fs::directory_entry &entry) { return entry.is_directory(); })
        | std::views::transform(&fs::directory_entry::path),
      std::back_inserter(candidates));

    std::ranges::sort(candidates);

    if (candidates.empty())
      return paths;

    const auto found = std::ranges::find_if(candidates,
      [&compiler_variant](const fs::path &candidate) {
        return candidate.filename().string().contains(compiler_variant);
      });

    const fs::path &gcc_dir =
      candidates.end() == found ? candidates.back() : *found;

    // refactorme(mingw_include_paths): review explicit distribution layouts.
    // ad hoc: Alpine, MSYS2, and Debian store cross-target libstdc++ in
    // different roots; prefer target-qualified layouts before GCC's local
    // layout.
    const std::array cxx_root_candidates = {
      compiler_root / gcc_machine / "include/c++" / gcc_dir.filename(),
      compiler_root / "include/c++" / gcc_dir.filename(),
      gcc_dir / "include/c++",
    };

    const auto cxx_root = std::ranges::find_if(cxx_root_candidates,
      [](const fs::path &path) { return fs::is_directory(path); });

    if (cxx_root_candidates.end() == cxx_root)
      return paths;

    std::array ordered = {
      *cxx_root,
      *cxx_root / gcc_machine,
      *cxx_root / "backward",
      gcc_dir / "include",
      gcc_dir / "include-fixed",
      compiler_root / gcc_machine / "include",
    };

    std::ranges::copy(ordered | std::views::filter([](const fs::path &path) {
      return fs::is_directory(path);
    }),
      std::back_inserter(paths));

    // ad hoc: MSYS2 keeps its CRT here, while the equivalent Linux path is
    // the host /usr/include and would precede project-provided system includes.
    if ((compiler_root.filename() == "mingw64"
          || compiler_root.filename() == "mingw32")
      && fs::is_directory(compiler_root / "include")) {
      paths.emplace_back(compiler_root / "include");
    }

    return paths;
  });

  // A Linux project normally compiles against the host libstdc++. Parsing it
  // with the bundled libc++ changes implementation-defined standard library
  // types, e.g. std::chrono::seconds::rep is long in libstdc++ and long long
  // in libc++, so code valid for the real compiler can fail in the tool.
  const bool host_libstdcxx_requested = !msvc_used && !mingw_used
    && llvm::Triple{driver_triple}.isOSLinux()
    && !normalized_args->hasArg(options::OPT_nostdinc,
      options::OPT_nostdlibinc,
      options::OPT_nostdincxx)
    && normalized_args->getLastArgValue(options::OPT_stdlib_EQ, "libstdc++")
      == "libstdc++";

  const std::vector<std::string> cc1_driver_args =
    std::invoke([&] -> std::vector<std::string> {
      // Preserve frontend-affecting driver arguments for every supported
      // compiler spelling; source, output, linker, optimization, dependency,
      // and PCH options were removed above.
      if (msvc_used) {
        std::vector<std::string> out;
        out.reserve(8 + driver_args.size());

        out.emplace_back("omnirefl");
        if (!driver_mode_cl)
          out.emplace_back("--driver-mode=cl");

        std::ranges::copy(driver_args
            | std::views::filter([](std::string_view s) { return !s.empty(); }),
          std::back_inserter(out));

        out.emplace_back(driver_source);

        // force AST-only and tool resource-dir (last-wins)
        out.emplace_back("-fsyntax-only");
        out.emplace_back(
          std::format("-resource-dir={}", resource_dir.generic_string()));

        return out;
      }

      std::vector<std::string> out;
      out.reserve(16 + normalized_args->size());

      out.emplace_back("omnirefl");

      if (host_libstdcxx_requested) {
        // Let the driver locate the libstdc++ the project compiles against.
        // The bundled libc++ remains the fallback when none is found.
        out.emplace_back("-stdlib=libstdc++");
      } else if (!mingw_used) {
        // prevents from picking up on another compiler's C++ < std libs
        out.emplace_back("-nostdinc++");
      } else if (!mingw_include_paths.empty()) {
        // MinGW GCC already provides builtin C headers in its GCC include dir.
        // MSYS2 clang64 provides its own builtin headers too. Mixing Clang's
        // packaged builtin headers with either chain breaks CRT headers such as
        // stddef.h/max_align_t and float.h include_next.
        out.emplace_back("-nobuiltininc");
      }

      std::ranges::for_each(mingw_include_paths, [&out](const fs::path &p) {
        out.emplace_back("-isystem");
        out.emplace_back(p.generic_string());
      });

      std::ranges::copy(driver_args, std::back_inserter(out));

      if (mingw_gcc_used) {
        // FIXME(high): Update bundled Clang to support the active GCC
        // intrinsic headers, or provide a dedicated instrumentation-only
        // compiler-argument override/filter mechanism.
        // ad hoc: Clang cannot parse the active GCC intrinsic headers used by
        // fast_float. Disable its optional SSE path only for instrumentation;
        // the real GCC compilation retains SIMD.
        out.emplace_back("-U__SSE2__");
      }

      out.emplace_back("-fsyntax-only"); //< AST only
      out.emplace_back(
        std::format("-resource-dir={}", resource_dir.generic_string()));

      out.emplace_back(driver_source);

      return out;
    });

  // Keep the compiler's directory for GCC discovery. Dropping it can produce
  // /lib/../include paths that build tools normalize incorrectly when /lib
  // is a symlink into /usr. MSVC-style input still needs clang-cl's dialect.
  clang::driver::Driver driver(
    msvc_used ? "clang-cl" : raw_flags.front(),
    driver_triple,
    *log.clang_engine,
    "omnirefl reflection tool");

  const std::expected<std::optional<std::string>, app_error>
    driver_directory_to_restore =
      std::invoke([&driver, &compile_directory, &source] //
        -> std::expected<std::optional<std::string>, app_error> {
        if (!compile_directory)
          return std::nullopt;

        const llvm::ErrorOr<std::string> current_directory =
          driver.getVFS().getCurrentWorkingDirectory();

        if (!current_directory) {
          return std::unexpected(processing_error(source,
            std::format("failed to read the current working directory: {}",
              current_directory.getError().message())));
        }

        if (const std::error_code ec =
              driver.getVFS().setCurrentWorkingDirectory(*compile_directory);
          ec) {
          return std::unexpected(processing_error(source,
            std::format("failed to use compiler working directory '{}': {}",
              *compile_directory,
              ec.message())));
        }

        return *current_directory;
      });

  if (!driver_directory_to_restore)
    return std::unexpected(driver_directory_to_restore.error());

  driver.setCheckInputsExist(false);

  // FIXME(high): Clang's Driver performs target-toolchain discovery while
  // lowering these configured driver arguments. Keep that behavior explicit
  // until the compiler-invocation boundary is split into a dedicated tool.
  const std::unique_ptr<clang::driver::Compilation> compilation(
    driver.BuildCompilation(
      llvm::ArrayRef(to_vector_of_raw_pointers(cc1_driver_args))));

  if (*driver_directory_to_restore) {
    if (const std::error_code ec = driver.getVFS().setCurrentWorkingDirectory(
          **driver_directory_to_restore);
      ec) {
      return std::unexpected(processing_error(source,
        std::format("failed to restore compiler working directory '{}': {}",
          **driver_directory_to_restore,
          ec.message())));
    }
  }

  if (!compilation || compilation->getJobs().empty()) {
    return std::unexpected(processing_error(source,
      std::format("Failed to build compilatioin for: {}.\n",
        source.generic_string())));
  }

  const auto &compilation_args = compilation->getJobs().begin()->getArguments();

  // -Xclang operands acquire their true option boundaries only after the
  // driver lowers them to cc1 arguments; a forwarded include filename can
  // otherwise look exactly like a retired switch.
  unsigned missing_index = 0, missing_count = 0;
  const llvm::opt::InputArgList frontend_options =
    clang::getDriverOptTable().ParseArgs(compilation_args,
      missing_index,
      missing_count,
      llvm::opt::Visibility{options::CC1Option});
  if (missing_count) {
    return std::unexpected(processing_error(source,
      std::format("Missing frontend argument for option at index {}",
        missing_index)));
  }

  llvm::opt::ArgStringList filtered_frontend_args;
  for (const llvm::opt::Arg *arg : frontend_options) {
    if (!is_retired_codegen_option(*arg))
      arg->render(frontend_options, filtered_frontend_args);
  }

  const std::vector<std::string> frontend_args = filtered_frontend_args //
    | std::views::transform(omni::fn::as<std::string>()) //
    | std::ranges::to<std::vector>();

  log(log_level::debug, [&frontend_args] {
    return std::format("\nusing cc1 args:\n{}",
      frontend_args | std_c::views::join_with("\n"sv) | util::format_range);
  });

  std::shared_ptr clang_invocation =
    std::make_shared<clang::CompilerInvocation>();

  if (!clang::CompilerInvocation::CreateFromArgs(*clang_invocation,
        to_vector_of_raw_pointers(frontend_args),
        *log.clang_engine)) {
    return std::unexpected(
      processing_error(source, "Failed to create CompilerInvocation."));
  }

  if (compile_directory)
    clang_invocation->getFileSystemOpts().WorkingDir = *compile_directory;

  auto &frontend_inputs = clang_invocation->getFrontendOpts().Inputs;
  if (1 != frontend_inputs.size()) {
    return std::unexpected(processing_error(source,
      std::format("expected one frontend input, resolved {}",
        frontend_inputs.size())));
  }

  const clang::Language input_language =
    frontend_inputs.front().getKind().getLanguage();

  if (clang::Language::CXX != input_language) {
    return std::unexpected(processing_error(source,
      std::format("omnirefl requires a C++ translation unit, but the compiler "
                  "command selects {}",
        clang::languageToString(input_language).str())));
  }

  if (windows_drive_mount_used) {
    // clang-cl must classify D:/... as an input before the APE mount spelling
    // is restored; /D/... is otherwise parsed as an MSVC macro definition.
    frontend_inputs.front() = clang::FrontendInputFile{
      source_path,
      frontend_inputs.front().getKind(),
      frontend_inputs.front().isSystem(),
    };
  }

  {
    clang::HeaderSearchOptions &o = clang_invocation->getHeaderSearchOpts();

    if (msvc_used && windows_drive_mount_used) {
      // The APE exposes %INCLUDE% as a colon-separated /C/... path list. This
      // POSIX-configured Clang expects semicolons for MSVC and otherwise emits
      // the complete list as one search entry. Split that generated entry.
      decltype(o.UserEntries) mounted_entries;
      for (const auto &entry : o.UserEntries) {
        if (3 > entry.Path.size() || '/' != entry.Path[0]
          || !std::isalpha(static_cast<unsigned char>(entry.Path[1]))
          || '/' != entry.Path[2]) {
          mounted_entries.emplace_back(entry);
          continue;
        }

        for (std::size_t start = 0; start < entry.Path.size();) {
          std::size_t next = entry.Path.find(':', start + 3);
          while (std::string::npos != next
            && (next + 3 >= entry.Path.size() || '/' != entry.Path[next + 1]
              || !std::isalpha(static_cast<unsigned char>(entry.Path[next + 2]))
              || '/' != entry.Path[next + 3])) {
            next = entry.Path.find(':', next + 1);
          }

          auto mounted = entry;
          mounted.Path = entry.Path.substr(start, next - start);
          mounted_entries.emplace_back(std::move(mounted));

          if (std::string::npos == next)
            break;
          start = next + 1;
        }
      }
      o.UserEntries = std::move(mounted_entries);
    }

    // Original intent: bundle libc++ so native Linux instrumentation can work
    // as a mostly standalone tool even when no usable host C++ standard library
    // is discovered. This is not a target-independent C++ library setup:
    // libc/CRT and compiler builtin headers still come from the active target
    // toolchain. MinGW/MSVC-style targets must keep their own matched
    // C++/CRT/builtin include chain instead of mixing it with bundled libc++.
    // Note: removing bundled libc++ headers was tried and failed. Host
    // libstdc++ needs compiler-driver discovery for the primary C++ include
    // dir, target-specific bits/c++config.h dir, correct musl/glibc target
    // triple, feature macros, and include ordering. Missing any of those can
    // break standard headers before the tool reaches user code.
    // The driver emits the target-specific libstdc++ directory only for a GCC
    // installation it selected, together with the matching primary directory
    // and in the order the real compiler uses.
    const bool host_libstdcxx_used = host_libstdcxx_requested
      && std::ranges::any_of(o.UserEntries, [](const auto &entry) {
           std::error_code ec;
           return fs::is_regular_file(fs::path(entry.Path) / "bits/c++config.h",
             ec);
         });

    if (!msvc_used && !mingw_used)
      o.UseStandardCXXIncludes = false;
    o.ResourceDir = resource_dir.generic_string();

    if (!msvc_used && !mingw_used && !host_libstdcxx_used) {
      // Packaged headers are absolute and remain outside a target SDK.
      o.AddPath(
        // todo: this should be configured at compile time
        (resource_dir / "include/x86_64-unknown-linux-gnu/c++/v1")
          .generic_string(),
        clang::frontend::IncludeDirGroup::CXXSystem,
        /*IsFramework=*/false,
        /*IgnoreSysRoot=*/true);

      // todo: this should be configured at compile time
      o.AddPath((resource_dir / "include/c++/v1").generic_string(),
        clang::frontend::IncludeDirGroup::CXXSystem,
        /*IsFramework=*/false,
        /*IgnoreSysRoot=*/true);

      // ad hoc: C++ headers must be included before C's
      std::rotate(o.UserEntries.rbegin(),
        o.UserEntries.rbegin() + 2,
        o.UserEntries.rend());
    }
  }

  {
    clang::PreprocessorOptions &p = clang_invocation->getPreprocessorOpts();

    // Disable any pch generation/usage operations. Since serialized
    // preamble format is unstable, using an incompatible one might result
    // in unexpected behaviours, including crashes.
    p.ImplicitPCHInclude.clear();
    p.PrecompiledPreambleBytes = {0, false};
    p.PCHThroughHeader.clear();
    p.PCHWithHdrStop = false;
    p.PCHWithHdrStopCreate = false;

    p.Macros.emplace_back("OMNI_TOOL_RUN", /*isUndef*/ false);
  }

  {
    clang::LangOptions &lo = clang_invocation->getLangOpts();
    lo.CommentOpts.ParseAllComments = cli_args.annotations;
  }

  {
    clang::PreprocessorOptions &po = clang_invocation->getPreprocessorOpts();
    constexpr std::string_view k_omni_macro = "OMNI_GENERATED_REFLECTION";

    if (const auto omni_defined = std::ranges::find_if(po.Macros,
          [k_omni_macro](const auto &macro_def) {
            const auto &[macro, is_undef] = macro_def;
            return macro == k_omni_macro;
          });
      po.Macros.cend() == omni_defined) {
      // enable for the tool
      po.Macros.emplace_back(k_omni_macro, /*isUndef*/ false);
    } else {
      auto &[_, is_undef] = *omni_defined;
      // todo: warning if `true == is_undef`?
      is_undef = false;
    }

    // Remove force-included reflection headers. They belong to the real
    // compilation step, not to the tool run.
    std::erase_if(po.Includes,
      [&out = cli_args.out](const std::string &s) -> bool {
        const std::string filename = fs::path{s}.filename().string();
        return util::is_subpath(s, out) || filename.ends_with(".omnirefl.hpp");
      });

    std::ranges::for_each(po.Macros, [&log](const auto &pair) {
      const auto &[macro, is_undef] = pair;
      log(log_level::debug, [macro, is_undef] {
        return std::format("\npreprocessor #{} {}",
          is_undef ? "undef" : "define",
          macro);
      });
    });

    std::ranges::for_each(po.Includes, [&log](const auto &inc) {
      log(log_level::debug,
        [&inc] { return std::format("\npreprocessor #include \"{}\"", inc); });
    });
  }

  // do not need this noise when parsing the AST
  clang_invocation->getDiagnosticOpts().IgnoreWarnings = 1;

  return compiler_invocation{
    .source = source,
    .ci = std::move(clang_invocation),
  };
}

std::expected<pipeline::parsed_ast, app_error>
  pipeline::to_parsed_ast(const diagnostics &log, compiler_invocation ci) {
  struct deps_collector_t final: clang::DependencyCollector {
    bool forced_includes;

    explicit deps_collector_t(bool forced_includes)
      : forced_includes(forced_includes) {}

    bool needSystemDependencies() override {
      // PCH wrappers mark even user headers as system headers. Their transitive
      // includes must still invalidate reflection when the wrapper is parsed.
      return forced_includes;
    }
  } deps_collector{!ci.ci->getPreprocessorOpts().Includes.empty()};

  struct action_t final: clang::SyntaxOnlyAction {
    clang::DependencyCollector &dc;
    explicit action_t(clang::DependencyCollector &dc): dc(dc) {}

    bool BeginSourceFileAction(clang::CompilerInstance &CI) override {
      dc.attachToPreprocessor(CI.getPreprocessor());
      return clang::SyntaxOnlyAction::BeginSourceFileAction(CI);
    }
  } action{deps_collector};

  // Create the unit here to install its filesystem adapter before parsing.
  // LoadFromCompilerInvocationAction has no filesystem parameter; given this
  // unit, it reuses it and skips its own ASTUnit::create() call.
  std::unique_ptr<clang::ASTUnit> ast = clang::ASTUnit::create(ci.ci,
    log.clang_options,
    log.clang_engine,
    clang::CaptureDiagsKind::None,
    /*UserFilesAreVolatile=*/false);

  // UCRT's native Windows frontend already understands drive-letter paths;
  // only Cosmo's POSIX-built frontend needs this adapter on a Windows host.
#if defined(__COSMOPOLITAN__)
  // A POSIX-built Clang does not recognize drive letters in header contents.
  // Translate at file access so absolute includes also work inside PCH
  // wrappers, without rewriting user files or compiler-generated headers.
  // Static lets the local filesystem class call this captureless lambda
  // without storing a callback.
  static constexpr auto drive_prefix_to_directory =
    [](const llvm::Twine &path) {
      // std::filesystem uses POSIX rules in this binary. LLVM can parse the
      // Windows spelling explicitly, including its backslash separators.
      using llvm::sys::path::Style::windows_slash;
      const fs::path s =
        llvm::sys::path::convert_to_slash(path.str(), windows_slash);
      // FileManager may prefix a working or search directory. The last drive
      // root starts the absolute include, even if that prefix has a drive.
      const auto mounted = std::ranges::find_last_if(s,
          [](const fs::path &c) {
            const auto root =
              llvm::sys::path::root_name(c.native(), windows_slash);
            return 2 == root.size() && ':' == root.back() && root == c.native();
          })
        | std::views::transform([](const fs::path &c) {
            return c.native().ends_with(":")
              ? std::format("/{}", c.native().front())
              : c.string();
          })
        | std_c::views::join_with("/"sv)
        | std::ranges::to<std::string>();
      return mounted.empty() ? s.string() : mounted;
    };

  struct windows_filesystem_t final: llvm::vfs::ProxyFileSystem {
    using ProxyFileSystem::ProxyFileSystem;

    llvm::ErrorOr<llvm::vfs::Status> status(const llvm::Twine &path) override {
      return getUnderlyingFS().status(drive_prefix_to_directory(path));
    }

    bool exists(const llvm::Twine &path) override {
      return getUnderlyingFS().exists(drive_prefix_to_directory(path));
    }

    llvm::ErrorOr<std::unique_ptr<llvm::vfs::File>> openFileForRead(
      const llvm::Twine &path) override {
      return getUnderlyingFS().openFileForRead(drive_prefix_to_directory(path));
    }

    std::error_code getRealPath(const llvm::Twine &path,
      llvm::SmallVectorImpl<char> &output) override {
      return getUnderlyingFS().getRealPath(drive_prefix_to_directory(path),
        output);
    }
  };

  if (IsWindows()) {
    ast->getFileManager().setVirtualFileSystem(
      llvm::makeIntrusiveRefCnt<windows_filesystem_t>(
        ast->getFileManager().getVirtualFileSystemPtr()));
  }
#endif

  // FIXME: [high] Valid-looking reflected callables can fail before discovery:
  //   struct known_record {};
  //   struct visitor {
  //     template <typename _M>
  //     bool operator()(omni::record_meta_t<_M>) const {
  //       return omni::is_reflected<known_record>::value;
  //     }
  //   };
  // Clang checks the concrete trait while parsing the template definition,
  // before callable instantiation or reflected-scope discovery. The incomplete
  // trait currently prevents AST creation unless the query is guarded during
  // OMNI_TOOL_RUN. This is a footgun: users should not need to distinguish
  // dependent queries or guard valid visitor code. Support these queries
  // while retaining reflected-scope restrictions.
  if (!clang::ASTUnit::LoadFromCompilerInvocationAction(ci.ci,
        std::make_shared<clang::PCHContainerOperations>(),
        log.clang_options,
        log.clang_engine,
        &action,
        ast.get()))
    ast.reset();

  if (!ast || ast->getDiagnostics().hasUncompilableErrorOccurred())
    return std::unexpected(
      processing_error(ci.source, "Failed to build AST Unit."));

  return parsed_ast{
    .source = std::move(ci.source),
    .ast = std::move(ast),

    .includes_deps = deps_collector.getDependencies()
      | std::views::transform([](const std::string &p) -> fs::path {
#if defined(__COSMOPOLITAN__)
        // DependencyCollector retains the requested spelling, including any
        // search-directory prefix that was discarded by the filesystem.
        if (IsWindows())
          return drive_prefix_to_directory(p);
#endif
        return p;
      })
      | std::ranges::to<std::set>(),
  };
}

std::expected<meta::source_file_context, app_error>
  pipeline::fold_matches(const diagnostics &log, parsed_ast parsed) {
  using namespace clang::ast_matchers;
  ast::caller_cache callers;

  // While selecting a reflected_call visitor overload, Clang instantiates the
  // visitor signature but leaves its explicitly returned body deferred:
  //   template <typename T>
  //   auto visitor::operator()(omni::binding_t<T &>) const -> void;
  // A TypeLoc in that signature is not an out-of-scope reflection query.
  const auto in_deferred_visitor_signature = allOf( //
    hasAncestor(cxxMethodDecl(isTemplateInstantiation(),
      hasOverloadedOperatorName("()"))),
    unless(hasAncestor(compoundStmt())));

  return meta::matches::finalize(log,
    ast::fold_matches(*parsed.ast,
      meta::source_file_context{
        .source = std::move(parsed.source),
        .file_dependencies = std::move(parsed.includes_deps),
      },

      ast::rule{
        // Instantiations are visited at the primary template declaration,
        // before reflected_call and its wrappers, regardless of list placement.
        .pattern = ast::pattern(classTemplateSpecializationDecl,
          hasName("::omni::tweaks::skip_metadata"),
          isTemplateInstantiation(),
          isDefinition()),
        .fold = std::bind_front(fold_metadata_skips,
          std::cref(log),
          std::cref(parsed.ast->getASTContext())),
      },

      ast::rule{
        .pattern = ast::pattern(typeLoc,
          isExpansionInMainFile(),
          loc(qualType(hasDeclaration(
            classTemplateSpecializationDecl(isTemplateInstantiation(),
              isDefinition(),
              anyOf(hasName("::omni::is_reflected"),
                hasName("::omni::meta_t"),
                hasName("::omni::binding_t"),
                hasName("::omni::data_member_meta_t"),
                hasName("::omni::data_member_binding_t"),
                hasName("::omni::function_meta_t"),
                hasName("::omni::function_binding_t"),
                hasName("::omni::function_param_meta_t"),
                hasName("::omni::function_return_meta_t")))))),
          unless(in_deferred_visitor_signature),
          unless(hasParent(typeLoc()))),
        .fold = std::bind_front(meta::matches::fold_out_of_scope_type_query,
          std::ref(parsed.ast->getASTContext())),
      },

      ast::rule{
        .pattern = ast::pattern(typeLoc,
          isExpansionInMainFile(),
          loc(qualType(hasDeclaration(
            typeAliasTemplateDecl(anyOf(hasName("::omni::record_meta_t"),
              hasName("::omni::enum_meta_t"),
              hasName("::omni::meta_for"),
              hasName("::omni::record_binding_t"),
              hasName("::omni::enum_binding_t")))))),
          unless(in_deferred_visitor_signature),
          unless(hasParent(typeLoc()))),
        .fold =
          std::bind_front(meta::matches::fold_out_of_scope_type_alias_query,
            std::ref(parsed.ast->getASTContext())),
      },

      ast::rule{
        .pattern = ast::pattern(declRefExpr,
          isExpansionInMainFile(),
          to(functionDecl(isTemplateInstantiation(),
            isDefinition(),
            hasName("::omni::reflected")))),
        .fold = std::bind_front(meta::matches::fold_out_of_scope_function_query,
          std::ref(parsed.ast->getASTContext())),
      },

      ast::rule{
        .pattern =
          ast::pattern(cxxOperatorCallExpr, hasOverloadedOperatorName("()")),
        .fold = std::bind_front(meta::matches::fold_reflected_call,
          std::cref(log),
          std::ref(parsed.ast->getSema()),
          std::ref(parsed.ast->getASTContext()),
          std::ref(callers)),
      }));
}

std::expected<render::reflection_context, app_error>
  pipeline::resolve_reflection_context(meta::source_file_context ctx) {
  using render_context = render::reflection_context;

  const fs::path &source = ctx.source;

  std::vector<std::string> input_errors;

  if (!ctx.errors.reflection_queries.empty()) {
    input_errors.emplace_back(std::format("invalid reflection queries:\n{}",
      ctx.errors.reflection_queries //
        | std::views::transform(diag::format_error) //
        | std_c::views::join_with("\n"sv) //
        | util::format_range));
  }

  if (!ctx.errors.reflected_call_args.empty()) {
    input_errors.emplace_back(std::format(
      "invalid reflected_call arguments:\n{}"
      "\nreflected_call inputs must be directly reflectable records/enums or "
      "omni::type_t<T>. Callers are responsible for sanitizing semantic "
      "compound inputs. Compound types may still be discovered "
      "through supported dependency routes when they appear as reflected "
      "fields, bases, or protocol aliases",
      ctx.errors.reflected_call_args //
        | std::views::transform(diag::format_error) //
        | std_c::views::join_with("\n"sv) //
        | util::format_range));
  }

  if (!ctx.errors.internal.empty()) {
    input_errors.emplace_back(std::format("internal errors:\n{}",
      ctx.errors.internal //
        | std::views::transform([](const std::string &error) {
            return std::format("  {}", error);
          }) //
        | std_c::views::join_with("\n"sv) //
        | util::format_range));
  }

  if (!input_errors.empty()) {
    return std::unexpected(processing_error(source,
      input_errors //
        | std_c::views::join_with("\n\n"sv) //
        | std::ranges::to<std::string>()));
  }

  std::vector<render_context::forward_declarable> fwd;
  std::vector<render_context::nested_type> nested;
  for (meta::reflectable &&t : ctx.reflected | std::views::as_rvalue) {
    const bool as_dependency = ctx.resolved_as_dependency.contains(t.id);

    if (meta::matches::impl::is_forward_declarable(t)) {
      fwd.push_back({
        .type = std::move(t),
        .as_dependent = as_dependency,
      });
    } else if (meta::matches::impl::is_nested_declarable(t)) {
      nested.push_back({
        .type = std::move(t),
        .as_dependent = as_dependency,
      });
    } else {
      return std::unexpected(processing_error(source,
        std::format(
          "internal error: non-emittable reflected type escaped matcher "
          "finalization: '{}'",
          t.id)));
    }
  }

  // std::ranges::to<std::vector>() can precompute size for filtered ranges,
  // causing another pass over a stateful dedup predicate. Keep this as explicit
  // single-pass mutation.
  std::set<meta::type_id> emitted_forward_declarables;
  std::erase_if(fwd, [&emitted_forward_declarables](const auto &t) {
    return !emitted_forward_declarables.emplace(t.type.id).second;
  });

  const auto missing_base =
    [&ctx](const meta::reflectable &r) -> std::optional<meta::type_id> {
    return std::visit(
      [&ctx](const meta::reflectable_data auto &data)
        -> std::optional<meta::type_id> {
        if constexpr (std::same_as<meta::record_data,
                        std::remove_cvref_t<decltype(data)>>) {
          for (const meta::reflectable_reference &base : data.public_bases)
            if (!ctx.type_name_by_id.contains(base.id))
              return base.id;
        }

        return std::nullopt;
      },
      r.data);
  };

  for (const render_context::forward_declarable &t : fwd) {
    if (const std::optional base_id = missing_base(t.type))
      return std::unexpected(processing_error(source,
        std::format(
          "internal error: missing reflected public base metadata:"
          "\n  base: '{}'"
          "\n  required by: {} '{}'"
          "\nThis is an internal consistency failure; report it with the "
          "instrumented source file",
          *base_id,
          diag::format_location(t.type.definition.location),
          meta::format(t.type.definition.type_name))));
  }

  for (const render_context::nested_type &t : nested) {
    if (const std::optional base_id = missing_base(t.type))
      return std::unexpected(processing_error(source,
        std::format(
          "internal error: missing reflected public base metadata:"
          "\n  base: '{}'"
          "\n  required by: {} '{}'"
          "\nThis is an internal consistency failure; report it with the "
          "instrumented source file",
          *base_id,
          diag::format_location(t.type.definition.location),
          meta::format(t.type.definition.type_name))));
  }

  std::map<std::string, const meta::reflectable *> emitted_by_target;
  const auto validate_target =
    [&source, &emitted_by_target](const std::string &target,
      const meta::reflectable &type) -> std::optional<app_error> {
    if (!emitted_by_target.contains(target)) {
      emitted_by_target.emplace(target, &type);

      return std::nullopt;
    }

    const meta::reflectable &first = *emitted_by_target.at(target);

    return processing_error(source,
      std::format(
        "internal error: reflected metadata specialization target collision:"
        "\n  target: {}"
        "\n  first: {} '{}'"
        "\n  second: {} '{}'",
        target,
        diag::format_location(first.definition.location),
        meta::format(first.definition.type_name),
        diag::format_location(type.definition.location),
        meta::format(type.definition.type_name)));
  };

  const auto template_or_type_target =
    [](const meta::reflectable &t) -> std::string {
    return std::visit(
      [&t]<meta::reflectable_data Data>(const Data &data) {
        if constexpr (std::same_as<meta::record_data, Data>) {
          if (data.template_info)
            return std::format("direct:{}:{}", data.type, t.id);

          return std::format("direct:{}:{}",
            data.type,
            meta::format(t.definition.type_name));
        } else {
          static_assert(std::same_as<meta::enum_data, Data>);
          return std::format("direct:enum:{}",
            meta::format(t.definition.type_name));
        }
      },
      t.data);
  };

  for (const render_context::forward_declarable &t : fwd) {
    if (std::optional error =
          validate_target(template_or_type_target(t.type), t.type)) {
      return std::unexpected(std::move(*error));
    }
  }

  for (const render_context::nested_type &t : nested) {
    if (std::optional error = validate_target(
          std::format("nested:{}", meta::format(t.type.definition.type_name)),
          t.type)) {
      return std::unexpected(std::move(*error));
    }
  }

  constexpr auto cmp_roots = //
    [](const meta::nm_qual_type &lhs, const meta::nm_qual_type &rhs) -> bool {
    assert(!lhs.enclosing_records.empty());
    assert(!rhs.enclosing_records.empty());
    return std::tie(lhs.namespaces, lhs.enclosing_records.front())
      < std::tie(rhs.namespaces, rhs.enclosing_records.front());
  };

  std::vector enclosing_roots = nested //
    | std::views::transform([](const render_context::nested_type &n) {
        return n.type.definition.type_name;
      })
    | std::ranges::to<std::set>(cmp_roots) //
    | std::views::as_rvalue //
    | std::ranges::to<std::vector>();

  return render::reflection_context{
    .instrumented_source = std::move(ctx.source),

    .skip_request_messages = std::move(ctx.skip_request_messages),
    .fwd_declarables = std::move(fwd),
    .nested = std::move(nested),
    .enclosing_roots = std::move(enclosing_roots),

    .type_name_by_id = std::move(ctx.type_name_by_id),
    .file_dependencies = std::move(ctx.file_dependencies),
  };
}

std::expected<pipeline::run_report, app_error> pipeline::emit_outputs(
  const diagnostics &log,
  fs::path out,
  render::reflection_context ctx) {
  // Avoid filesystem exceptions when the output path does not exist yet.
  if (std::error_code ec; fs::is_directory(out, ec)) {
    out /= std::format("{}_omni_reflection_header.h",
      ctx.instrumented_source.string());
  }

  log(log_level::info, [&out] {
    return std::format("\ncreating reflection header: {}",
      out.generic_string());
  });

  const fs::path source = ctx.instrumented_source;
  const std::size_t forward_declarable_count = ctx.fwd_declarables.size();
  const std::size_t nested_type_count = ctx.nested.size();
  const std::size_t file_dependency_count = ctx.file_dependencies.size();
  const std::size_t reflected_type_count =
    forward_declarable_count + nested_type_count;

  return util::create_file_for_writing(out) //
    .and_then(std::bind_front(render::generate_reflection, std::move(ctx)))
    .and_then([=](render::reflection_context ctx) {
      log(log_level::info, [out] {
        return std::format("\nwriting deps file for: {}", out.generic_string());
      });

      return render::write_dependencies_file(out, ctx.file_dependencies)
        .transform([=](fs::path deps) {
          return run_report{
            .instrumented_source = source,
            .reflection_header = out,
            .dependencies = std::move(deps),
            .reflected_type_count = reflected_type_count,
            .forward_declarable_count = forward_declarable_count,
            .nested_type_count = nested_type_count,
            .file_dependency_count = file_dependency_count,
          };
        });
    })
    .transform_error([&source](std::string error) {
      return processing_error(source, std::move(error));
    });
}

std::string format_definition_flags(int flags) {
  std::string out;

  if (meta::type_definition::non_public & flags) {
    if (!out.empty())
      out += " | ";
    out += "non_public";
  }

  if (meta::type_definition::local & flags) {
    if (!out.empty())
      out += " | ";
    out += "local";
  }

  return out;
}

std::string format_type_definition(const meta::type_definition &d) {
  return std::format(
    "declared at: {}{}"
    "\n  {}",
    diag::format_location(d.location),
    std::invoke([f = format_definition_flags(d.definition_flags)] {
      return f.empty() ? std::string() : std::format("\n  [{}]", f);
    }),

    meta::format(d.type_name));
}

std::string format_record_data(const meta::record_data &d) {
  return std::format("{}{}{}",
    d.type,
    d.template_info
      .transform([](const meta::template_data &t) {
        return meta::template_data::supported == t.support
          ? std::string{}
          : std::format(" [{}]", t.support);
      })
      .value_or(""),
    d.public_fields.empty() //
      ? " {}"
      : std::format(" {{ {} }}",
          d.public_fields //
            | std::views::transform(&meta::field_data::declaration) //
            | std::views::transform(&meta::value_declaration_data::name) //
            | std_c::views::join_with(", "sv) //
            | util::format_range));
}

std::string format_enum_data(const meta::enum_data &d) {
  const std::string_view kind = d.is_scoped //
    ? "enum class"
    : "enum";

  if (d.enumerators.empty())
    return std::format("{} {{}}", kind);

  return std::format("{} {{ {} }}",
    kind,
    d.enumerators //
      | std_c::views::join_with(", "sv) //
      | util::format_range);
}

std::string format_reflectable(const std::set<meta::type_id> &dependencies,
  const meta::reflectable &d) {
  return std::format(
    "reflected type{}:"
    "\n  {}"
    "\n  {}",
    (dependencies.contains(d.id) ? " (as dependency)" : ""),
    format_type_definition(d.definition),
    std::visit(
      []<meta::reflectable_data Data>(const Data &data) {
        if constexpr (std::same_as<meta::record_data, Data>)
          return format_record_data(data);
        else {
          static_assert(std::same_as<meta::enum_data, Data>);
          return format_enum_data(data);
        }
      },
      d.data));
}

std::string format_options(const cli::options &args) {
  // todo: consider printing flags.
  return std::format(
    "\nargs:"
    "\nsource:{}"
    "\nout:{}"
    "\nresource_dir:{}",
    args.source.generic_string(),
    args.out.generic_string(),
    args.resource_dir.generic_string());
}

std::string format_matches(const meta::source_file_context &ctx) {
  return std::format(
    "\nprocessed source: {}"
    "\n\n-- types --------\n{}"
    "\n\n-- includes --------\n{}",
    ctx.source.generic_string(),

    ctx.reflected //
      | std::views::transform(std::bind_front(format_reflectable,
        std::cref(ctx.resolved_as_dependency))) //
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    ctx.file_dependencies //
      | std::views::transform([](const fs::path &p) { return p.string(); })
      | std_c::views::join_with("\n"sv) //
      | util::format_range);
}

std::string format_success(const pipeline::run_report &out) {
  return //
    std::format(
      "\ninstrumented source: {}"
      "\ngenerated header: {}"
      "\ngenerated deps file: {}"
      "\nreflected types: {}"
      "\n  forward-declarable: {}"
      "\n  nested: {}"
      "\nfile dependencies: {}",
      out.instrumented_source.generic_string(),
      out.reflection_header.generic_string(),
      out.dependencies.generic_string(),
      out.reflected_type_count,
      out.forward_declarable_count,
      out.nested_type_count,
      out.file_dependency_count)
    + "\ndone.\n";
}

std::string format_scaled_duration(std::chrono::microseconds duration,
  std::chrono::microseconds scale,
  std::string_view unit) {
  const auto whole = duration / scale;
  const auto fractional = duration % scale;
  std::string suffix =
    std::format("{:03}", 1000 * fractional.count() / scale.count());

  while (!suffix.empty() && '0' == suffix.back())
    suffix.pop_back();

  return suffix.empty() ? std::format("{} {}", whole, unit)
                        : std::format("{}.{} {}", whole, suffix, unit);
}

std::string format_duration(std::chrono::microseconds duration) {
  if (std::chrono::milliseconds{1} > duration)
    return std::format("{} microseconds", duration.count());

  if (std::chrono::seconds{1} > duration) {
    return format_scaled_duration(duration,
      std::chrono::milliseconds{1},
      "milliseconds"sv);
  }

  return format_scaled_duration(duration, std::chrono::seconds{1}, "seconds"sv);
}

std::string format_timings(
  const std::map<std::string, std::chrono::microseconds> &timing_by_action) {
  return std::format("\ntimings:\n{}\n",
    timing_by_action //
      | std::views::transform([](const auto &timing) {
          const auto &[action, duration] = timing;
          // Keep the raw microsecond value stable for benchmark parsing; the
          // preceding duration is for human-readable diagnostics.
          return std::format("{}: {} ({} microseconds)",
            action,
            format_duration(duration),
            duration.count());
        })
      | std_c::views::join_with("\n"sv) //
      | util::format_range);
}

// todo: use expected
std::string get_declaration_source_file(const clang::Decl &d,
  const clang::SourceManager &sm) noexcept {
  const auto loc = d.getLocation();
  if (!loc.isValid())
    return "";

  const auto pm = sm.getPresumedLoc(loc);
  if (!pm.isValid())
    return "";

  std::string filename = pm.getFilename();
  return filename;
}

meta::template_param map_template_param(const clang::ASTContext &ast,
  const clang::NamedDecl *decl) {
  assert(decl);

  const auto emitted_name = [](const auto &param) -> std::string {
    return std::format("omnirefl_T{}_{}", param.getDepth(), param.getIndex());
  };

  // TemplateParameterList exposes parameters as NamedDecl*. The runtime domain
  // handled here is TemplateTypeParmDecl, NonTypeTemplateParmDecl, or
  // TemplateTemplateParmDecl.
  if (const auto *p = llvm::dyn_cast<clang::TemplateTypeParmDecl>(decl)) {
    return meta::template_type_param{
      .name = emitted_name(*p),
      .is_pack = p->isParameterPack(),
    };
  }

  if (const auto *p = llvm::dyn_cast<clang::NonTypeTemplateParmDecl>(decl)) {
    clang::PrintingPolicy pp(ast.getLangOpts());
    pp.FullyQualifiedName = true;
    pp.SuppressScope = false;
    pp.SuppressUnwrittenScope = false;
    pp.SuppressTagKeyword = false;
    pp.PrintAsCanonical = true;

    // ad hoc: Clang's canonical printer renders dependent parameters as
    // `type-parameter-<depth>-<index>`. Map that stable identity to the names
    // used by generated declarations instead of retaining source aliases that
    // are unavailable before the force-included header.
    static const std::regex dependent_parameter{
      R"(\btype-parameter-([0-9]+)-([0-9]+)\b)",
      std::regex_constants::optimize,
    };

    return meta::template_value_param{
      .type = std::regex_replace(p->getType().getAsString(pp),
        dependent_parameter,
        "omnirefl_T$1_$2"),
      .name = emitted_name(*p),
      .is_pack = p->isParameterPack(),
    };
  }

  const auto *p = clang::cast<clang::TemplateTemplateParmDecl>(decl);
  return meta::template_template_param{
    .params = *p->getTemplateParameters() //
      | std::views::transform(
        std::bind_front(map_template_param, std::cref(ast)))
      | std::ranges::to<std::vector>(),
    .name = emitted_name(*p),
    .is_pack = p->isParameterPack(),
  };
}

auto meta::template_data::from_decl(const clang::ASTContext &ast,
  const clang::ClassTemplateSpecializationDecl *spec) -> template_data {
  assert(spec);

  const clang::ClassTemplateDecl *primary = spec->getSpecializedTemplate();
  return meta::template_data{
    .support = std::invoke([spec] {
      if (llvm::isa<clang::ClassTemplatePartialSpecializationDecl>(spec) //
        || spec->getSpecializedTemplateOrPartial()
          .dyn_cast<clang::ClassTemplatePartialSpecializationDecl *>())
        return partial_specialization;

      if (clang::TSK_ExplicitSpecialization == spec->getSpecializationKind())
        return explicit_specialization;

      return supported;
    }),
    .primary_name = primary->getNameAsString(),
    .params = *primary->getTemplateParameters() //
      | std::views::transform(
        std::bind_front(map_template_param, std::cref(ast)))
      | std::ranges::to<std::vector>(),
  };
}

namespace meta::impl {

record_kind record_kind_from_decl(const clang::RecordDecl &d) {
  return d.isStruct() //
    ? record_kind::is_struct
    : d.isClass() //
      ? record_kind::is_class
      : record_kind::is_union;
}

} // namespace meta::impl

meta::nm_qual_type meta::nm_qual_type::from_decl(
  const clang::NamedDecl *decl) noexcept {
  // refactorme: function bodies are also captured as enclosing_records. I think
  // capturing them for rendering in diagnostics is somewhat useful, but I'd
  // need to introduce a sum type like {namespace|struct|function}.
  auto [namespaces, enclosing_records, enclosing_root_kind] =
    std::invoke([&decl_ctx = *decl->getDeclContext()] {
      std::tuple result{
        std::vector<meta::namespace_component>{},
        std::vector<std::string>{},
        std::optional<meta::record_kind>{},
      };

      auto &&[namespaces, enclosing_records, enclosing_root_kind] = result;

      const clang::DeclContext *dc = &decl_ctx;
      while (!llvm::isa<clang::TranslationUnitDecl>(dc)) {
        if (const auto *ns = llvm::dyn_cast<clang::NamespaceDecl>(dc)) {
          if (ns->isAnonymousNamespace()) {
            namespaces.push_back({.name = ""});
          } else if (ns->isStdNamespace() && ns->getName().starts_with("__")) {
            // fixme:
            // ad hoc: skip implementation-detail namespaces inside std (e.g.
            // std::__1) do nothing
          } else {
            namespaces.push_back({
              .name = ns->getName().str(),
              .is_inline = ns->isInline(),
            });
          }
        } else if (const auto *rec = llvm::dyn_cast<clang::RecordDecl>(dc)) {
          const clang::IdentifierInfo *id = rec->getIdentifier();

          // fixme:
          // std::optional for enclosing records to specifically signal
          // unnamed records. I need to get back this later, because rendering
          // this is probably more difficult...
          enclosing_records.emplace_back(id ? id->getName().str() : "");
          enclosing_root_kind = meta::impl::record_kind_from_decl(*rec);
        }

        dc = dc->getParent();
      }

      std::ranges::reverse(namespaces);
      std::ranges::reverse(enclosing_records);
      return result;
    });

  return {
    .name = std::invoke([decl] -> std::optional<std::string> {
      const clang::IdentifierInfo *id = decl->getIdentifier();
      if (!id)
        return std::nullopt;

      std::string name =
        // fixme:
        // ad hoc: for template specializations use the printing
        // policy to render <template args> properly.
        !llvm::isa<clang::ClassTemplateSpecializationDecl>(decl)
        ? id->getName().str()
        : std::invoke([tag = clang::cast<clang::TagDecl>(decl)] {
            return clang::QualType(
              tag->getASTContext().getCanonicalTagType(tag))
              .getAsString(std::invoke([] {
                clang::PrintingPolicy p{{}};

                p.SuppressTagKeyword = true; //< no 'struct', 'class' or 'enum'
                p.SuppressScope = false; //< namespaces or enclosing records
                                         // for <template args>
                p.PrintAsCanonical = true;

                return p;
              }));
          });

      // ad hoc: (see above) for template specializations strip all scopes
      // to the left of the last '::' before '<', keeping template args
      // intact.
      if (const auto lt = name.find('<'); std::string::npos != lt) {
        if (const auto scope = name.rfind("::", lt);
          scope != std::string::npos) {
          name.erase(0, scope + 2);
        }
      }

      return name;
    }),
    .namespaces = std::move(namespaces),
    .enclosing_records = std::move(enclosing_records),
    .enclosing_root_kind = std::move(enclosing_root_kind),
  };
}

namespace meta::impl {

struct named_type_source {
  const clang::NamedDecl *declaration;
  clang::NestedNameSpecifierLoc qualifier;
  clang::SourceLocation name;
};

std::optional<named_type_source> named_type_source_from(clang::TypeLoc type) {
  if (const clang::QualifiedTypeLoc qualified =
        type.getAs<clang::QualifiedTypeLoc>()) {
    return named_type_source_from(qualified.getUnqualifiedLoc());
  }

  if (const clang::PointerTypeLoc pointer =
        type.getAs<clang::PointerTypeLoc>()) {
    return named_type_source_from(pointer.getPointeeLoc());
  }

  if (const clang::ReferenceTypeLoc reference =
        type.getAs<clang::ReferenceTypeLoc>()) {
    return named_type_source_from(reference.getPointeeLoc());
  }

  if (const clang::ArrayTypeLoc array = type.getAs<clang::ArrayTypeLoc>())
    return named_type_source_from(array.getElementLoc());

  if (const clang::TemplateSpecializationTypeLoc specialization =
        type.getAs<clang::TemplateSpecializationTypeLoc>()) {
    const clang::TemplateDecl *const template_decl =
      specialization.getTypePtr()->getTemplateName().getAsTemplateDecl();

    if (!template_decl || !template_decl->getTemplatedDecl())
      return std::nullopt;

    return named_type_source{
      .declaration = template_decl->getTemplatedDecl(),
      .qualifier = specialization.getQualifierLoc(),
      .name = specialization.getTemplateNameLoc(),
    };
  }

  if (const clang::TagTypeLoc tag = type.getAsAdjusted<clang::TagTypeLoc>()) {
    return named_type_source{
      .declaration = tag.getDecl(),
      .qualifier = tag.getQualifierLoc(),
      .name = tag.getNameLoc(),
    };
  }

  if (const clang::TypedefTypeLoc alias =
        type.getAsAdjusted<clang::TypedefTypeLoc>()) {
    return named_type_source{
      .declaration = alias.getDecl(),
      .qualifier = alias.getQualifierLoc(),
      .name = alias.getNameLoc(),
    };
  }

  if (const clang::UsingTypeLoc alias =
        type.getAsAdjusted<clang::UsingTypeLoc>()) {
    return named_type_source{
      .declaration = alias.getDecl(),
      .qualifier = alias.getQualifierLoc(),
      .name = alias.getNameLoc(),
    };
  }

  return std::nullopt;
}

clang::SourceLocation namespace_free_begin(const named_type_source &source) {
  if (!source.qualifier
    || clang::NestedNameSpecifier::Kind::Type
      != source.qualifier.getNestedNameSpecifier().getKind()) {
    return source.name;
  }

  return named_type_source_from(source.qualifier.getAsTypeLoc())
    .transform(namespace_free_begin)
    .value_or(source.name);
}

std::string source_text_from(const clang::ASTContext &ast,
  clang::SourceRange range) {
  return clang::Lexer::getSourceText( //
    clang::CharSourceRange::getTokenRange(range),
    ast.getSourceManager(),
    ast.getLangOpts())
    .str();
}

std::string type_name_from_decl(const clang::NamedDecl *decl) {
  assert(decl);

  return meta::format_type_name(meta::nm_qual_type::from_decl(decl));
}

// Namespaces and enclosing records use the same `::` spelling. Clang's
// qualifier kind distinguishes `ns::outer::value`, which becomes
// `outer::value`, from the enclosing-record portion that must be preserved.
std::string field_type_name_from(const clang::ASTContext &ast,
  clang::TypeLoc type) {
  if (const clang::QualifiedTypeLoc qualified =
        type.getAs<clang::QualifiedTypeLoc>()) {
    const std::string qualifiers =
      type.getType().getLocalQualifiers().getAsString(ast.getPrintingPolicy());

    const clang::UnqualTypeLoc unqualified = qualified.getUnqualifiedLoc();
    const std::string type_name = field_type_name_from(ast, unqualified);

    if (qualifiers.empty())
      return type_name;

    if (unqualified.getAs<clang::PointerTypeLoc>())
      return std::format("{} {}", type_name, qualifiers);

    return std::format("{} {}", qualifiers, type_name);
  }

  if (const clang::PointerTypeLoc pointer =
        type.getAs<clang::PointerTypeLoc>()) {
    const std::string pointee =
      field_type_name_from(ast, pointer.getPointeeLoc());

    return std::format("{}{}", pointee, pointee.ends_with('*') ? "*" : " *");
  }

  if (const clang::LValueReferenceTypeLoc reference =
        type.getAs<clang::LValueReferenceTypeLoc>()) {
    return std::format("{} &",
      field_type_name_from(ast, reference.getPointeeLoc()));
  }

  if (const clang::RValueReferenceTypeLoc reference =
        type.getAs<clang::RValueReferenceTypeLoc>()) {
    return std::format("{} &&",
      field_type_name_from(ast, reference.getPointeeLoc()));
  }

  if (const clang::ArrayTypeLoc array = type.getAs<clang::ArrayTypeLoc>()) {
    std::string extents;
    clang::TypeLoc element = array;
    while (const clang::ArrayTypeLoc dimension =
             element.getAs<clang::ArrayTypeLoc>()) {
      extents += source_text_from(ast, dimension.getBracketsRange());
      element = dimension.getElementLoc();
    }

    return field_type_name_from(ast, element) + extents;
  }

  const std::optional source = named_type_source_from(type);
  if (!source)
    return source_text_from(ast, type.getSourceRange());

  if (source->qualifier
    && clang::NestedNameSpecifier::Kind::Type
      == source->qualifier.getNestedNameSpecifier().getKind()) {
    return source_text_from(ast,
      {namespace_free_begin(*source), type.getEndLoc()});
  }

  const std::string type_name = type_name_from_decl(source->declaration);
  if (const clang::TemplateSpecializationTypeLoc specialization =
        type.getAs<clang::TemplateSpecializationTypeLoc>()) {
    return type_name
      + source_text_from(ast,
        {specialization.getLAngleLoc(), specialization.getRAngleLoc()});
  }

  return type_name;
}

bool is_replayable_default_initializer(const clang::Stmt *node) {
  assert(node);

  if (node->getBeginLoc().isMacroID() || node->getEndLoc().isMacroID())
    return false;

  if (const auto *expr = llvm::dyn_cast<clang::Expr>(node);
    expr && (expr->isTypeDependent() || expr->isValueDependent())) {
    return false;
  }

  // Source replay outside the record can change name lookup.
  if (llvm::isa<clang::CallExpr,
        clang::CXXDeleteExpr,
        clang::CXXNewExpr,
        clang::CXXScalarValueInitExpr,
        clang::CXXThisExpr,
        clang::CXXThrowExpr,
        clang::CXXTemporaryObjectExpr,
        clang::CXXTypeidExpr,
        clang::DeclRefExpr,
        clang::ExplicitCastExpr,
        clang::LambdaExpr,
        clang::MemberExpr,
        clang::PredefinedExpr,
        clang::UnaryExprOrTypeTraitExpr>(node)) {
    return false;
  }

  return std::ranges::all_of(node->children(), [](const clang::Stmt *child) {
    return !child || is_replayable_default_initializer(child);
  });
}

std::optional<std::string> default_initializer_from(
  const clang::ASTContext &ast,
  const clang::FieldDecl *field) {
  assert(field);

  if (!field->hasInClassInitializer())
    return std::nullopt;

  const clang::Expr *initializer = field->getInClassInitializer();
  if (field->getType()->isReferenceType() || !initializer
    || !is_replayable_default_initializer(initializer)) {
    return std::nullopt;
  }

  // todo: Render AST expressions with qualified names instead of source text.
  const std::string source =
    source_text_from(ast, initializer->getSourceRange());
  if (source.empty())
    return std::nullopt;

  return source.starts_with('=') || source.starts_with('{')
    ? source
    : "= " + source;
}

std::string comment_text(const clang::comments::Comment *comment) {
  if (!comment)
    return {};

  if (const auto *text = llvm::dyn_cast<clang::comments::TextComment>(comment))
    return text->getText().trim().str();

  using clang::comments::InlineCommandComment;

  if (const auto *command = llvm::dyn_cast<InlineCommandComment>(comment)) {
    return std::views::iota(0u, command->getNumArgs()) //
      | std::views::transform(std::bind_front(&InlineCommandComment::getArgText,
        command)) //
      | std_c::views::join_with(" "sv) //
      | std::ranges::to<std::string>();
  }

  return llvm::make_range(comment->child_begin(), comment->child_end()) //
    | std::views::transform(comment_text) //
    | std::views::filter([](const std::string &part) {
        return !part.empty();
      }) //
    | std_c::views::join_with(" "sv) //
    | std::ranges::to<std::string>();
}

struct function_comment_data {
  std::string function;
  std::vector<std::string> parameters;
  std::string result;
};

function_comment_data function_comments(const clang::ASTContext &ast,
  const clang::FunctionDecl &function) {
  function_comment_data result{
    .function = {},
    .parameters = std::vector<std::string>(function.getNumParams()),
    .result = {},
  };
  if (!ast.getLangOpts().CommentOpts.ParseAllComments)
    return result;

  const clang::FunctionDecl *commented = &function;
  const clang::RawComment *raw = ast.getRawCommentForDeclNoCache(&function);
  if (!raw) {
    if (const clang::FunctionDecl *definition = function.getDefinition()) {
      commented = definition;
      raw = ast.getRawCommentForDeclNoCache(definition);
    }
  }
  if (!raw)
    return result;

  const clang::comments::FullComment *comment =
    raw->parse(ast, /*PP=*/nullptr, commented);
  if (!comment)
    return result;

  const auto append = [](std::string to, std::string text) {
    if (text.empty())
      return to;

    if (!to.empty())
      to += '\n';
    return to + text;
  };

  return std::ranges::fold_left(comment->getBlocks(),
    std::move(result),
    [&ast, &append](function_comment_data result,
      const clang::comments::BlockContentComment *block) {
      if (const auto *paragraph =
            llvm::dyn_cast<clang::comments::ParagraphComment>(block)) {
        result.function =
          append(std::move(result.function), comment_text(paragraph));
        return result;
      }

      if (const auto *parameter =
            llvm::dyn_cast<clang::comments::ParamCommandComment>(block)) {
        if (parameter->isParamIndexValid() && !parameter->isVarArgParam()
          && parameter->getParamIndex() < result.parameters.size()) {
          result.parameters[parameter->getParamIndex()] =
            comment_text(parameter->getParagraph());
        }
        return result;
      }

      const auto *command =
        llvm::dyn_cast<clang::comments::BlockCommandComment>(block);
      if (!command)
        return result;

      const llvm::StringRef name =
        command->getCommandName(ast.getCommentCommandTraits());
      if ("return" == name || "returns" == name) {
        result.result = comment_text(command->getParagraph());
      } else if ("brief" == name || "details" == name) {
        result.function = append(std::move(result.function),
          comment_text(command->getParagraph()));
      }
      return result;
    });
}

value_declaration_data value_declaration_from(const clang::ASTContext &ast,
  clang::QualType type,
  clang::TypeLoc location,
  std::string name,
  std::string annotation) {
  clang::PrintingPolicy policy = ast.getPrintingPolicy();
  policy.FullyQualifiedName = true;

  return {
    .name = std::move(name),
    .spelled_type_name = location.isNull()
      ? type.getAsString(ast.getPrintingPolicy())
      : field_type_name_from(ast, location.getUnqualifiedLoc()),
    .spelled_qualified_type_name =
      type.getUnqualifiedType().getAsString(policy),
    .annotation = std::move(annotation),
  };
}

const clang::ClassTemplateSpecializationDecl *function_tag(
  clang::QualType type) {
  const auto *specialization =
    llvm::dyn_cast_or_null<clang::ClassTemplateSpecializationDecl>(
      type.getUnqualifiedType()->getAsCXXRecordDecl());
  if (!specialization
    || "omni::function_t"
      != specialization->getSpecializedTemplate()->getQualifiedNameAsString()) {
    return nullptr;
  }

  return specialization;
}

const clang::FunctionDecl *function_from_tag(clang::QualType type) {
  const clang::ClassTemplateSpecializationDecl *specialization =
    function_tag(type);
  if (!specialization)
    return nullptr;

  // Both tag forms keep the function declaration as the last argument.
  const llvm::ArrayRef<clang::TemplateArgument> arguments =
    specialization->getTemplateArgs().asArray();
  if (arguments.empty()
    || clang::TemplateArgument::Declaration != arguments.back().getKind()) {
    return nullptr;
  }

  const auto *function =
    llvm::dyn_cast_or_null<clang::FunctionDecl>(arguments.back().getAsDecl());
  const auto *method = llvm::dyn_cast_or_null<clang::CXXMethodDecl>(function);
  return !function || (method && !method->isStatic()) || function->isVariadic()
    ? nullptr
    : function->getCanonicalDecl();
}

const clang::DeclaratorDecl *primary_member_declaration(
  const clang::DeclaratorDecl *member) {
  const auto *specialization =
    llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(
      member->getDeclContext());
  if (!specialization)
    return member;

  const auto declarations =
    specialization->getSpecializedTemplate()->getTemplatedDecl()->lookup(
      member->getDeclName());
  const auto pattern = std::ranges::find_if(declarations, [](const auto *d) {
    return llvm::isa<clang::FieldDecl, clang::VarDecl>(d);
  });
  return pattern != declarations.end()
    ? llvm::cast<clang::DeclaratorDecl>(*pattern)
    : member;
}

const clang::FunctionDecl *function_from_field_tag(
  const clang::DeclaratorDecl *field) {
  assert(field);

  const clang::FunctionDecl *function = function_from_tag(field->getType());
  if (!function)
    return nullptr;

  // Primary-template specializations share generated metadata, while a
  // dependent field may resolve to a different function in each one.
  return primary_member_declaration(field)->getType()->isDependentType()
    ? nullptr
    : function;
}

std::string method_generated_name(const clang::CXXMethodDecl &method) {
  switch (method.getOverloadedOperator()) {
  case clang::OO_None:
    return "method_" + method.getNameAsString();

#define OVERLOADED_OPERATOR(Name, Spelling, Token, Unary, Binary, MemberOnly) \
  case clang::OO_##Name: \
    return llvm::StringRef{#Name}.lower() + "_operator";
#include <clang/Basic/OperatorKinds.def>
  case clang::NUM_OVERLOADED_OPERATORS:
    break;
  }

  std::unreachable();
}

function_data function_data_from(const clang::ASTContext &ast,
  std::string name,
  const clang::FunctionDecl &declaration,
  bool member_method) {
  const function_comment_data comments = function_comments(ast, declaration);
  const clang::TypeSourceInfo *source = declaration.getTypeSourceInfo();
  const clang::FunctionTypeLoc function_location = source
    ? source->getTypeLoc().getAs<clang::FunctionTypeLoc>()
    : clang::FunctionTypeLoc{};
  std::string generated_name = member_method
    ? method_generated_name(clang::cast<clang::CXXMethodDecl>(declaration))
    : name + "_t";

  return function_data{
    .name = std::move(name),
    .generated_name = std::move(generated_name),
    .annotation = comments.function,
    .result = value_declaration_from(ast,
      declaration.getReturnType(),
      function_location.isNull() //
        ? clang::TypeLoc{}
        : function_location.getReturnLoc(),
      /*name=*/{},
      comments.result),
    .params = declaration.parameters() //
      | std_c::views::enumerate //
      | std::views::transform([&ast, &comments](const auto &indexed) {
        const auto &[index, parameter] = indexed;

        return value_declaration_from(ast,
          parameter->getType(),
          parameter->getTypeSourceInfo() //
            ? parameter->getTypeSourceInfo()->getTypeLoc()
            : clang::TypeLoc{},
          parameter->getNameAsString(),
          comments.parameters[index]);
      })
      | std::ranges::to<std::vector>(),
    .member_method = member_method,
    .is_static = llvm::isa<clang::CXXMethodDecl>(declaration)
      && llvm::cast<clang::CXXMethodDecl>(declaration).isStatic(),
  };
}

} // namespace meta::impl

meta::field_data meta::field_data::from_decl(const clang::ASTContext &ast,
  const clang::DeclaratorDecl *d) {
  assert(d);
  const auto *field = llvm::dyn_cast<clang::FieldDecl>(d);

  // Shared primary-template metadata must not freeze an instantiated width.
  const auto *pattern = field && field->isBitField()
    ? llvm::dyn_cast<clang::FieldDecl>(
        meta::impl::primary_member_declaration(field))
    : nullptr;
  const clang::TypeSourceInfo *source = d->getTypeSourceInfo();

  return {
    .declaration = meta::impl::value_declaration_from(ast,
      source ? source->getType() : d->getType(),
      source ? source->getTypeLoc() : clang::TypeLoc{},
      std::string(omni::fn::as<std::string_view>()(d->getName())),
      annotation_from_decl(ast, d)),

    .default_initializer =
      field ? meta::impl::default_initializer_from(ast, field) : std::nullopt,
    // ad hoc: packed fields cannot always bind to references. Infer safe
    // access from the record layout and copy fields whose address may be
    // misaligned.
    .access = std::invoke([&ast, d, field] -> value_access {
      if (!field)
        return value_access::reference;

      if (field->isBitField())
        return value_access::copy;

      if (d->getType()->isReferenceType())
        return value_access::reference;

      const clang::CharUnits field_alignment =
        ast.getTypeAlignInChars(d->getType());

      if (field_alignment.isOne()
        || (field_alignment <= ast.getTypeAlignInChars(
              ast.getCanonicalTagType(field->getParent()))
          && ast.toCharUnitsFromBits(ast.getFieldOffset(field))
            .isMultipleOf(field_alignment))) {
        return value_access::reference;
      }

      return d->getType()->isArrayType() //
        ? value_access::misaligned_array
        : value_access::copy;
    }),

    .has_default_member_initializer = field && field->hasInClassInitializer(),
    .is_volatile = d->getType().isVolatileQualified(),
    .is_deprecated = d->hasAttr<clang::DeprecatedAttr>(),
    .is_static = !field,
    .is_bitfield = field && field->isBitField(),
    .bit_width = pattern && pattern->isBitField()
        && !pattern->getBitWidth()->isValueDependent()
      ? std::optional{field->getBitWidthValue()}
      : std::nullopt,
    .qualified = field && field->isMutable()
      ? as_mutable
      : (d->getType().isConstQualified() ? as_const : none),
  };
}

meta::type_definition resolve_definition(const clang::ASTContext &ast,
  const clang::TagDecl *td) noexcept {
  const clang::SourceManager &sm = ast.getSourceManager();
  const clang::DeclContext &decl_ctx = *td->getDeclContext();

  // refactorme: ugleee
  using td_flags = decltype(meta::type_definition::definition_flags);
  const td_flags td_local = decl_ctx.isFunctionOrMethod() //
    ? meta::type_definition::local
    : meta::type_definition::none;

  const td_flags td_non_public =
    clang::AccessSpecifier::AS_private == td->getAccess()
      || clang::AccessSpecifier::AS_protected == td->getAccess()
    ? meta::type_definition::non_public
    : meta::type_definition::none;

  const clang::SourceLocation loc = td->getLocation();

  return {
    .type_name = meta::nm_qual_type::from_decl(td),
    .location =
      {
        .source_file = get_declaration_source_file(*td, sm),
        .line = sm.getSpellingLineNumber(loc),
        .column = sm.getSpellingColumnNumber(loc),
      },

    // refactorme: enable bitwise operations
    .definition_flags = td_flags(td_local | td_non_public),
  };
}

// view of alias declarations considered for reflections, like
// using type = user_struct;
util::viewable_range_of<const clang::TypedefNameDecl *> auto
  member_aliases_view(const clang::CXXRecordDecl &rd) {
  const auto is_supported_public_alias = //
    [](const clang::TypedefNameDecl *d) {
      return clang::AccessSpecifier::AS_public == d->getAccess()
        && std::ranges::any_of(meta::k_supported_member_aliases,
          std::bind_front(std::equal_to<std::string_view>{},
            omni::fn::as<std::string_view>()(d->getName())));
    };

  return rd.decls() //
    | std::views::filter([](const clang::Decl *d) {
        const clang::Decl::Kind k = d->getKind();
        return (clang::Decl::TypeAlias == k || clang::Decl::Typedef == k);
      }) //
    | std::views::transform([](const clang::Decl *d) {
        return llvm::cast<clang::TypedefNameDecl>(d);
      }) //
    | std::views::filter(is_supported_public_alias);
}

util::viewable_range_of<const clang::CXXRecordDecl *> auto public_bases_view(
  const clang::CXXRecordDecl *rd) {
  const auto is_public = //
    [](const clang::CXXBaseSpecifier &b) {
      return clang::AccessSpecifier::AS_public == b.getAccessSpecifier();
    };

  return rd->bases() //
    | std::views::filter(is_public)
    | std::views::transform(&clang::CXXBaseSpecifier::getType)
    | std::views::transform(&clang::QualType::getTypePtr)
    | std::views::transform(&clang::Type::getAsCXXRecordDecl)
    | std::views::filter([](const auto *base) { return nullptr != base; });
}

// Public using-declarations select a member in this record's lookup scope.
// Emit that selection here so it hides the other inherited declarations.
util::viewable_range_of<clang::NamedDecl *> auto
  public_member_declarations_view(const clang::RecordDecl *rd) {
  const auto *definition = rd->getDefinitionOrSelf();

  return definition->decls() //
    | std::views::filter(
      [](const clang::Decl *d) { return clang::AS_public == d->getAccess(); })
    | std::views::transform([definition](clang::Decl *d) -> clang::NamedDecl * {
        auto *named = llvm::dyn_cast<clang::NamedDecl>(d);
        if (!named)
          return nullptr;

        auto *member = named->getUnderlyingDecl();
        if (llvm::isa<clang::UsingShadowDecl>(named)) {
          const auto *method = llvm::dyn_cast<clang::CXXMethodDecl>(member);
          if (llvm::isa<clang::FieldDecl>(member)
            || (method && !method->isStatic())) {
            // A using-declaration does not resolve ambiguous object subobjects.
            const auto *record = llvm::cast<clang::CXXRecordDecl>(definition);
            const auto *owner =
              llvm::cast<clang::CXXRecordDecl>(member->getDeclContext());
            clang::CXXBasePaths paths(/*FindAmbiguities=*/true,
              /*RecordPaths=*/false,
              /*DetectVirtual=*/false);
            const auto &ast = record->getASTContext();
            if (record->isDerivedFrom(owner, paths)
              && paths.isAmbiguous(ast.getCanonicalTagType(owner)))
              return nullptr;
          }
        }
        return member;
      })
    | std::views::filter([](const auto *d) { return nullptr != d; });
}

util::viewable_range_of<const clang::DeclaratorDecl *> auto public_fields_view(
  const clang::RecordDecl *rd) {
  return public_member_declarations_view(rd) //
    | std::views::transform(
      [](const clang::NamedDecl *d) -> const clang::DeclaratorDecl * {
        if (const auto *field = llvm::dyn_cast<clang::FieldDecl>(d))
          return field->isUnnamedBitField() ? nullptr : field;
        if (const auto *variable = llvm::dyn_cast<clang::VarDecl>(d);
          variable && variable->isStaticDataMember())
          return variable;
        return nullptr;
      })
    | std::views::filter([](const auto *d) { return nullptr != d; });
}

util::viewable_range_of<clang::CXXMethodDecl *> auto
  public_method_candidates_view(const clang::CXXRecordDecl *rd) {
  assert(rd);

  return public_member_declarations_view(rd) //
    | std::views::transform([](clang::NamedDecl *d) {
        return llvm::dyn_cast<clang::CXXMethodDecl>(d);
      })
    | std::views::filter([](const clang::CXXMethodDecl *m) {
        return m && !m->isImplicit() && !m->isDeleted() && !m->isVariadic()
          && !m->isConsteval() && !m->getDescribedFunctionTemplate()
          && !llvm::isa<clang::CXXConstructorDecl>(m)
          && !llvm::isa<clang::CXXDestructorDecl>(m)
          && !llvm::isa<clang::CXXConversionDecl>(m);
      })
    | std::views::filter([](const clang::CXXMethodDecl *m) {
        // Pack expansion can change arity between specializations that share
        // one generated primary-template metadata body.
        const clang::FunctionDecl *pattern =
          m->getTemplateInstantiationPattern();
        const clang::FunctionDecl *declaration = pattern ? pattern : m;

        return std::ranges::none_of(declaration->parameters(),
          &clang::ParmVarDecl::isParameterPack);
      });
}

bool method_name_is_unambiguous(const clang::CXXRecordDecl *rd,
  const clang::CXXMethodDecl *method) {
  assert(rd && method);

  // Implicit copy/move assignments make `&_T::operator=` ambiguous.
  if (clang::OO_Equal == method->getOverloadedOperator())
    return false;

  return 1 == std::ranges::count_if(rd->lookup(method->getDeclName()),
    [](const clang::NamedDecl *candidate) {
      const clang::NamedDecl *declaration = candidate->getUnderlyingDecl();

      return llvm::isa<clang::FunctionDecl>(declaration)
        || llvm::isa<clang::FunctionTemplateDecl>(declaration);
    });
}

util::viewable_range_of<clang::CXXMethodDecl *> auto public_methods_view(
  const clang::CXXRecordDecl *rd) {
  assert(rd);

  return public_method_candidates_view(rd) //
    | std::views::filter(std::bind_front(method_name_is_unambiguous, rd));
}

std::set<std::string> skipped_overloaded_public_method_names(
  const clang::CXXRecordDecl *rd) {
  assert(rd);

  return public_method_candidates_view(rd) //
    | std::views::filter([rd](const clang::CXXMethodDecl *method) {
        return !method_name_is_unambiguous(rd, method);
      })
    | std::views::transform(&clang::CXXMethodDecl::getNameAsString)
    | std::ranges::to<std::set>();
}

// Resolve logical elements through traits rather than container layout.
struct compound_protocol {
  bool is_variant;
  std::vector<const clang::Type *> elements;
};

// TODO: [medium] Consider explicit type registration to admit custom
// tuple/variant types whose names do not pass the name prefilter.
std::optional<compound_protocol> lookup_compound_protocol(clang::Sema &sema,
  clang::SourceLocation location,
  const clang::CXXRecordDecl *record,
  ast::caller_cache *callers) {
  // Names only narrow candidates; the registered protocol must still match.
  const auto name = record->getName();
  if (name != "tuple" && name != "variant" && name != "pair")
    return std::nullopt;

  // Replacing the tuple/variant-by-name ad hoc with trait lookup means ordinary
  // class dependencies are probed too. Example: nested generic reads of:
  //   struct first { std::string name; };
  //   struct second { std::string name; };
  // Both probe `std::tuple_size<std::string>`, which has no definition.
  // Clearing the caller index on that miss forces another whole-AST scan for
  // the second root. Observe synthesis so new definitions still invalidate the
  // index.
  struct caller_cache_invalidation final: clang::TemplateInstantiationCallback {
    ast::caller_cache *cache;

    explicit caller_cache_invalidation(ast::caller_cache *cache): cache(cache) {
      assert(cache);
    }

    // Clang makes all four callbacks pure virtual; only completion matters
    // here.
    void initialize(const clang::Sema &) override {}
    void finalize(const clang::Sema &) override {}
    void atTemplateBegin(const clang::Sema &,
      const clang::Sema::CodeSynthesisContext &) override {}

    void atTemplateEnd(const clang::Sema &,
      const clang::Sema::CodeSynthesisContext &context) override {
      if (context.Kind == clang::Sema::CodeSynthesisContext::Memoization)
        return;

      // Pattern selection can enter class instantiation for an undefined trait
      // without adding a definition. Nested synthesis notifies us separately.
      const auto *record =
        llvm::dyn_cast_or_null<clang::CXXRecordDecl>(context.Entity);
      if (context.Kind
          == clang::Sema::CodeSynthesisContext::TemplateInstantiation
        && record && !record->getDefinition() && !record->isInvalidDecl())
        return;

      this->cache->clear();
    }
  };

  auto &callbacks = sema.TemplateInstCallbacks;
  callbacks.push_back(std::make_unique<caller_cache_invalidation>(callers));
  const llvm::scope_exit remove_callback{[&callbacks] {
    callbacks.pop_back();
  }};

  auto *std_namespace = sema.getStdNamespace();
  if (!std_namespace)
    return std::nullopt;

  clang::EnterExpressionEvaluationContext evaluation(sema,
    clang::Sema::ExpressionEvaluationContext::ConstantEvaluated);
  clang::Sema::ContextRAII context(sema, sema.Context.getTranslationUnitDecl());

  // These are synthetic queries, not source expressions. SFINAE alone does
  // not trap errors inside trait bodies; keep those errors local to the probe.
  auto &diagnostics = sema.getDiagnostics();
  const bool suppressed = diagnostics.getSuppressAllDiagnostics();
  diagnostics.setSuppressAllDiagnostics(true);
  const llvm::scope_exit restore_diagnostics{
    [&diagnostics, suppressed] {
      diagnostics.setSuppressAllDiagnostics(suppressed);
    }};

  const auto lookup = [&sema, location](clang::DeclContext *owner,
                        std::string_view name) -> clang::NamedDecl * {
    clang::LookupResult result(sema,
      &sema.Context.Idents.get(llvm::StringRef{name}),
      location,
      clang::Sema::LookupOrdinaryName);
    result.suppressDiagnostics();
    if (!sema.LookupQualifiedName(result, owner) || !result.isSingleResult()
      || (owner->isRecord() && clang::AS_public != result.begin().getAccess()))
      return nullptr;

    return result.getFoundDecl()->getUnderlyingDecl();
  };

  auto *omni_namespace = llvm::dyn_cast_or_null<clang::NamespaceDecl>(
    lookup(sema.Context.getTranslationUnitDecl(), "omni"));
  if (!omni_namespace)
    return std::nullopt;

  // std::array is homogeneous: its existing value_type route is constant
  // cost. Enumerating tuple_element would scale with the buffer's length.
  if (const auto *specialization =
        llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(record)) {
    const auto *array = llvm::dyn_cast_or_null<clang::ClassTemplateDecl>(
      lookup(std_namespace, "array"));
    if (array
      && array->getCanonicalDecl()
        == specialization->getSpecializedTemplate()->getCanonicalDecl())
      return std::nullopt;
  }

  for (const auto &[size_name, element_name] :
    std::array{std::pair{"tuple_size"sv, "tuple_element"sv},
      std::pair{"variant_size"sv, "variant_alternative"sv}}) {
    clang::Sema::SFINAETrap substitution(sema, /*WithAccessChecking=*/true);
    clang::DiagnosticErrorTrap errors(diagnostics);
    auto *size_template = llvm::dyn_cast_or_null<clang::ClassTemplateDecl>(
      lookup(omni_namespace, size_name));
    auto *element_template = llvm::dyn_cast_or_null<clang::ClassTemplateDecl>(
      lookup(omni_namespace, element_name));
    if (!size_template || !element_template)
      continue;

    const clang::QualType type = sema.Context.getCanonicalTagType(record);
    const auto specialize =
      [&sema, location, type](clang::ClassTemplateDecl *declaration,
        std::optional<std::size_t> index) {
        clang::TemplateArgumentListInfo arguments;
        if (index) {
          const clang::QualType size_type = sema.Context.getSizeType();
          const clang::TemplateArgument value(sema.Context,
            sema.Context.MakeIntValue(*index, size_type),
            size_type);
          arguments.addArgument(
            sema.getTrivialTemplateArgumentLoc(value, size_type, location));
        }
        arguments.addArgument(
          sema.getTrivialTemplateArgumentLoc(clang::TemplateArgument(type),
            {},
            location));
        return sema.CheckTemplateIdType(clang::ElaboratedTypeKeyword::None,
          clang::TemplateName(declaration),
          location,
          arguments,
          /*Scope=*/nullptr,
          /*ForNestedNameSpecifier=*/false);
      };

    const clang::QualType size_type = specialize(size_template, std::nullopt);
    if (size_type.isNull() || !sema.isCompleteType(location, size_type)
      || errors.hasErrorOccurred() || substitution.hasErrorOccurred())
      continue;

    auto *size_record = size_type->getAsCXXRecordDecl();
    clang::LookupResult size_lookup(sema,
      &sema.Context.Idents.get("value"),
      location,
      clang::Sema::LookupMemberName);
    size_lookup.suppressDiagnostics();
    if (!sema.LookupQualifiedName(size_lookup, size_record)
      || !size_lookup.isSingleResult())
      continue;

    const auto size_expression =
      sema.BuildDeclarationNameExpr(clang::CXXScopeSpec{},
        size_lookup,
        /*NeedsADL=*/false);
    clang::Expr::EvalResult size;
    if (size_expression.isInvalid()
      || !size_expression.get()->EvaluateAsInt(size, sema.Context)
      || size.Val.getInt().isNegative()
      || size.Val.getInt().getActiveBits() > sizeof(std::size_t) * 8)
      continue;

    compound_protocol protocol{
      .is_variant = element_name == "variant_alternative",
      .elements = {},
    };
    for (std::size_t index = 0; index < size.Val.getInt().getZExtValue();
      ++index) {
      const clang::QualType element = specialize(element_template, index);
      if (element.isNull() || !sema.isCompleteType(location, element)
        || errors.hasErrorOccurred() || substitution.hasErrorOccurred())
        return std::nullopt;

      const auto *member = llvm::dyn_cast_or_null<clang::TypeDecl>(
        lookup(element->getAsCXXRecordDecl(), "type"));
      if (!member || substitution.hasErrorOccurred())
        return std::nullopt;

      const clang::QualType element_type =
        sema.Context.getTypeDeclType(clang::ElaboratedTypeKeyword::None,
          clang::NestedNameSpecifier(element.getTypePtr()),
          member);
      protocol.elements.push_back(
        sema.Context.getCanonicalType(element_type.getUnqualifiedType())
          .getTypePtr());
    }

    if (!substitution.hasErrorOccurred() && !errors.hasErrorOccurred())
      return protocol;
  }

  return std::nullopt;
}

struct collected_dependencies {
  std::vector<const clang::TagType *> types;
  std::map<meta::type_id, std::set<meta::type_id>> dependencies_by_type;
  std::map<meta::type_id, meta::type_access_path> public_access_path_by_type;
  std::set<meta::type_id> skipped_virtual_base_dependencies;
};

bool template_argument_requires_undefined_type(
  const clang::TemplateArgument &arg) {
  if (clang::TemplateArgument::Type == arg.getKind()) {
    const clang::QualType type = arg.getAsType();
    const auto *record = type->getAsCXXRecordDecl();
    if (!record)
      return type->isIncompleteType();

    if (record->getDefinition())
      return false;

    const auto *specialization =
      llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(record);
    return !specialization
      || std::ranges::any_of(specialization->getTemplateArgs().asArray(),
        template_argument_requires_undefined_type);
  }

  return clang::TemplateArgument::Pack == arg.getKind()
    && std::ranges::any_of(arg.getPackAsArray(),
      template_argument_requires_undefined_type);
}

// TODO: Collect type warnings for finalization and emit each diagnostic once
// per translation unit, even across reflected calls; retain distinct causes
// and member/field warnings for the same type.
void log_skipped_dependency(const diagnostics &log,
  const clang::ASTContext &ast,
  const clang::CXXRecordDecl &record,
  std::string_view reason) {
  log(log_level::warning, [&ast, &record, reason] {
    return std::format("\nreflection dependency '{}' skipped: {}.",
      meta::canonical_type_id(ast,
        meta::map_decl_to_canonical_type(ast, &record)),
      reason);
  });
}

// TODO(high): Add customization to exclude types from recursive dependency
// reflection, e.g. c4 string views serialized directly without their metadata.
collected_dependencies recursively_collect_dependency_types(
  const diagnostics &log,
  clang::Sema &sema,
  clang::SourceLocation point_of_instantiation,
  const clang::ASTContext &ast,
  const std::set<meta::type_id> &resolved_concrete_types,
  const std::set<meta::type_id> &metadata_skips,
  clang::CXXRecordDecl &root,
  ast::caller_cache &callers) {
  struct pending_record {
    const clang::TagType *parent;
    clang::CXXRecordDecl *record;
    std::optional<meta::type_access_path> public_access_path;
    bool is_root;
  };

  const clang::TagType *root_type =
    meta::map_decl_to_canonical_type(ast, &root);

  std::set<const clang::TagType *> collected;
  std::map<meta::type_id, std::set<meta::type_id>> dependencies_by_type;
  std::map<meta::type_id, meta::type_access_path> public_access_path_by_type;
  std::set<meta::type_id> skipped_virtual_base_dependencies;
  std::set<std::pair<const clang::TagType *, const clang::CXXRecordDecl *>>
    visited;

  // Only CXXRecordDecl may have dependencies.
  std::stack<pending_record> to_visit;
  to_visit.push({
    .parent = root_type,
    .record = &root,
    .public_access_path = meta::type_access_path{},
    .is_root = true,
  });

  const auto concrete_id = [&ast](const clang::TagType *type) {
    return meta::canonical_type_id(ast, type);
  };

  auto protocol_for =
    [&sema,
      point_of_instantiation,
      &callers,
      compound_protocols = std::map<const clang::CXXRecordDecl *,
        std::optional<compound_protocol>>{}](
      const clang::CXXRecordDecl *record) mutable
    -> const std::optional<compound_protocol> & {
    const auto key = record->getCanonicalDecl();
    if (const auto found = compound_protocols.find(key);
      found != compound_protocols.end())
      return found->second;

    return compound_protocols
      .emplace(key,
        lookup_compound_protocol(sema,
          point_of_instantiation, record, &callers))
      .first->second;
  };

  // refactorme: consider extracting reusable type-support classification. Most
  // checks that reject reflected_call arguments also apply while resolving
  // dependencies, where unsupported types are skipped instead of diagnosed as
  // usage errors.
  const auto enqueue = //
    [&ast,
      &collected,
      &dependencies_by_type,
      &public_access_path_by_type,
      &resolved_concrete_types,
      &metadata_skips,
      &skipped_virtual_base_dependencies,
      &protocol_for,
      &to_visit](const clang::TagType *parent,
      const clang::Type *type,
      std::optional<meta::type_access_path> public_access_path) {
      const clang::TagType *dependency = type->getAs<clang::TagType>();

      if (!dependency)
        return;

      auto *record = dependency->getAsCXXRecordDecl();

      // Exclusion suppresses metadata, not the dependency discovery protocol.
      if (dependency->getDecl()->isInStdNamespace()
        || (record && protocol_for(record))
        || (!metadata_skips.empty()
          && metadata_skips.contains(
            meta::reflectable_type_id(ast, dependency)))) {
        if (record) {
          to_visit.push({
            .parent = parent,
            .record = record,
            .public_access_path = std::move(public_access_path),
            .is_root = false,
          });
        }

        return;
      }

      if (record && !record->getDefinition()) {
        to_visit.push({
          .parent = parent,
          .record = record,
          .public_access_path = std::move(public_access_path),
          .is_root = false,
        });

        return;
      }

      const meta::type_id id = meta::canonical_type_id(ast, dependency);

      if (record && meta::has_virtual_bases(*record)) {
        skipped_virtual_base_dependencies.emplace(id);

        return;
      }

      dependencies_by_type[meta::canonical_type_id(ast, parent)].emplace(id);

      if (public_access_path && !public_access_path->steps.empty()) {
        public_access_path_by_type.try_emplace(id, *public_access_path);
      }

      if (resolved_concrete_types.contains(id))
        return;

      collected.emplace(dependency);

      if (record) {
        to_visit.push({
          .parent = parent,
          .record = record,
          .public_access_path = std::move(public_access_path),
          .is_root = false,
        });
      }
    };

  while (!to_visit.empty()) {
    const pending_record pending = to_visit.top();
    clang::CXXRecordDecl *cur_decl = pending.record;

    to_visit.pop();

    const auto &protocol = protocol_for(cur_decl);
    // A user trait can instantiate the wrapper while resolving its elements.
    clang::CXXRecordDecl *cur_definition = cur_decl->getDefinition();
    const bool is_compound_dependency = protocol.has_value();
    const bool is_variant = protocol && protocol->is_variant;

    if (!cur_definition) {
      auto *specialization =
        llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(cur_decl);

      const bool is_partial = specialization
        && specialization->getSpecializedTemplateOrPartial()
             .dyn_cast<clang::ClassTemplatePartialSpecializationDecl *>();
      const bool is_explicit = specialization
        && clang::TSK_ExplicitSpecialization
          == specialization->getSpecializationKind();
      const bool has_incomplete_argument = specialization
        && std::ranges::any_of(specialization->getTemplateArgs().asArray(),
          template_argument_requires_undefined_type);

      if (is_partial && !is_compound_dependency) {
        log_skipped_dependency(log,
          ast,
          *cur_decl,
          "partial template specializations are not supported");

        continue;
      }

      if (is_explicit && !is_compound_dependency) {
        log_skipped_dependency(log,
          ast,
          *cur_decl,
          "explicit template specializations are not supported");

        continue;
      }

      const clang::CXXRecordDecl *primary_definition = specialization
        ? specialization->getSpecializedTemplate()
            ->getTemplatedDecl()
            ->getDefinition()
        : nullptr;

      // Do not ask Clang to instantiate a specialization around an incomplete
      // argument. Some standard-library templates fail inside Sema before it
      // can return an invalid declaration.
      if (has_incomplete_argument) {
        log_skipped_dependency(log,
          ast,
          *cur_decl,
          "template specialization has an incomplete type argument");

        if (!is_compound_dependency)
          continue;
      }

      // Indexed protocols do not need storage bases. User tuple records still
      // need their own record metadata; non-protocol wrappers retain discovery
      // through inherited aliases.
      const bool needs_bases = !is_compound_dependency
        || (!is_variant && !cur_decl->isInStdNamespace());

      // Complete otherwise-unused wrappers when supported aliases need them.
      if (primary_definition && !is_partial && !is_explicit
        && !has_incomplete_argument
        && (!member_aliases_view(*primary_definition).empty()
          || (needs_bases && 0 != primary_definition->getNumBases()))) {
        // Optional alias discovery can encounter ill-formed storage. Isolate
        // synthetic diagnostics just as for indexed protocol queries above.
        auto &diagnostics = sema.getDiagnostics();
        const bool suppressed = diagnostics.getSuppressAllDiagnostics();
        diagnostics.setSuppressAllDiagnostics(true);
        const llvm::scope_exit restore_diagnostics{
          [&diagnostics, suppressed] {
            diagnostics.setSuppressAllDiagnostics(suppressed);
          }};
        clang::Sema::SFINAETrap substitution(sema,
          /*WithAccessChecking=*/true);
        clang::DiagnosticErrorTrap errors(diagnostics);

        callers.clear();
        const bool failed = sema.InstantiateClassTemplateSpecialization(
          point_of_instantiation,
          specialization,
          clang::TSK_ImplicitInstantiation,
          /*Complain=*/false,
          specialization->hasStrictPackMatch());
        cur_definition = cur_decl->getDefinition();

        if (failed || errors.hasErrorOccurred()
          || substitution.hasErrorOccurred()
          || specialization->isInvalidDecl()
          || !cur_definition
          || cur_definition->isInvalidDecl()) {
          log_skipped_dependency(log,
            ast,
            *cur_decl,
            "template specialization could not be instantiated");

          cur_definition = nullptr;
          if (!is_compound_dependency)
            continue;
        }
      }
    }

    if (!cur_definition && !is_compound_dependency) {
      log(log_level::info, [cur_decl] {
        return std::format(
          "\nincomplete dependency type skipped: '{}'. "
          "Include the definition if this dependency should be reflected.",
          cur_decl->getQualifiedNameAsString());
      });

      continue;
    }

    if (cur_definition)
      cur_decl = cur_definition;

    const clang::TagType *cur_type =
      meta::map_decl_to_canonical_type(ast, cur_decl);

    const bool in_std = cur_decl->isInStdNamespace();
    const bool is_excluded = !pending.is_root
      && !metadata_skips.empty()
      && metadata_skips.contains(
        meta::reflectable_type_id(ast, cur_type));

    // Virtual bases prevent record metadata, not discovery through aliases.
    if (cur_definition && !is_excluded && meta::has_virtual_bases(*cur_decl)) {
      skipped_virtual_base_dependencies.emplace(concrete_id(cur_type));

      continue;
    }

    const clang::TagType *dependency_parent =
      in_std || is_variant || is_excluded || !cur_definition
        ? pending.parent
        : cur_type;

    // The caller registers roots; std records and explicit metadata skips
    // expose discovery protocols without metadata of their own.
    // Variant alternatives are discovered without reflecting their storage.
    if (!pending.is_root && !in_std && !is_variant
      && !is_excluded && cur_definition) {
      dependencies_by_type[concrete_id(pending.parent)].emplace(
        concrete_id(cur_type));

      if (pending.public_access_path
        && !pending.public_access_path->steps.empty()) {
        public_access_path_by_type.try_emplace(concrete_id(cur_type),
          *pending.public_access_path);
      }

      if (resolved_concrete_types.contains(concrete_id(cur_type)))
        continue;

      collected.emplace(cur_type);
    }

    if (!visited.emplace(dependency_parent, cur_decl).second)
      continue;

    for (std::string_view name : meta::k_supported_member_aliases) {
      clang::LookupResult lookup(sema,
        &ast.Idents.get(llvm::StringRef{name}),
        point_of_instantiation,
        clang::Sema::LookupMemberName);
      // Optional protocols follow C++ lookup, including inheritance and hiding.
      lookup.suppressDiagnostics();
      if (!cur_definition || !sema.LookupQualifiedName(lookup, cur_decl)
        || !lookup.isSingleResult()
        || clang::AS_public != lookup.begin().getAccess())
        continue;

      const auto *alias = llvm::dyn_cast<clang::TypedefNameDecl>(
        lookup.getFoundDecl()->getUnderlyingDecl());
      if (!alias)
        continue;

      std::optional public_access_path = pending.public_access_path;

      if (public_access_path) {
        public_access_path->steps.emplace_back(
          meta::type_access_path::member_type{
            .name = alias->getNameAsString(),
          });
      }

      enqueue(dependency_parent,
        ast.getCanonicalType(alias->getUnderlyingType().getUnqualifiedType())
          .getTypePtr(),
        std::move(public_access_path));
    }

    if (protocol) {
      for (const auto &[index, type] :
        protocol->elements | std_c::views::enumerate) {
        std::optional public_access_path = pending.public_access_path;
        if (public_access_path) {
          public_access_path->steps.emplace_back(
            meta::type_access_path::template_arg{
              .index = static_cast<std::size_t>(index),
              .is_variant = protocol->is_variant,
            });
        }
        enqueue(dependency_parent, type, std::move(public_access_path));
      }
    }

    // Standard-library and excluded records expose protocol aliases above,
    // without reflecting their own fields, bases, or methods. Some standard
    // declarations also lack definition data required by Clang's bases().
    if (in_std || is_variant || is_excluded || !cur_definition)
      continue;

    // bases
    for (const clang::CXXRecordDecl *base : public_bases_view(cur_decl)) {
      if (base->isInStdNamespace()) {
        log(log_level::warning, [base, cur_decl] {
          return std::format(
            "\nstandard-library public base '{}' of '{}' ignored. "
            "Inherited fields from this base will not be reflected.",
            base->getQualifiedNameAsString(),
            cur_decl->getQualifiedNameAsString());
        });

        continue;
      }

      enqueue(dependency_parent,
        ast.getCanonicalTagType(base).getTypePtr(),
        std::nullopt);
    }

    const auto enqueue_signature_type =
      [&ast, &enqueue, dependency_parent](clang::QualType type) {
        // Reflection dependencies ignore reference and top-level cv.
        const clang::QualType value_type = type->isReferenceType()
          ? type->getPointeeType()
          : type;
        enqueue(dependency_parent,
          ast.getCanonicalType(value_type.getUnqualifiedType()).getTypePtr(),
          std::nullopt);
      };

    const auto enqueue_signature =
      [&enqueue_signature_type,
        &sema,
        &log,
        &ast,
        &callers,
        point_of_instantiation](const clang::FunctionDecl *function) {
        // Completing a class specialization leaves unused auto-return members
        // undeduced. Sema must instantiate the body before its result can be
        // discovered; its API updates the declaration in place.
        // Leave invalid-code diagnostics to the compiler; report the skipped
        // dependency here without adding a compilation error.
        if (function->getReturnType()->isUndeducedType())
          callers.clear();

        const bool deduction_failed =
          function->getReturnType()->isUndeducedType()
          && sema.DeduceReturnType(const_cast<clang::FunctionDecl *>(function),
            point_of_instantiation,
            /*Diagnose=*/false);

        if (deduction_failed || function->getReturnType()->isUndeducedType()) {
          log(log_level::warning, [&ast, function, deduction_failed] {
            const auto *pattern = function->getTemplateInstantiationPattern();
            const std::string_view reason =
              !function->isDefined() && (!pattern || !pattern->isDefined())
              ? "function definition is unavailable for return-type deduction"
              : deduction_failed
                ? "return-type deduction failed"
                : "return type remains undeduced";

            return std::format("\nreturn dependency of '{}' skipped at {}: {}.",
              function->getQualifiedNameAsString(),
              function->getLocation().printToString(ast.getSourceManager()),
              reason);
          });
        } else {
          enqueue_signature_type(function->getReturnType());
        }

        std::ranges::for_each(function->parameters(),
          enqueue_signature_type,
          &clang::ParmVarDecl::getType);
      };

    std::ranges::for_each(
      public_fields_view(cur_decl) //
        | std::views::transform(meta::impl::function_from_field_tag)
        | std::views::filter([](const auto *function) {
            return nullptr != function;
          }),
      enqueue_signature);

    std::ranges::for_each(public_methods_view(cur_decl), enqueue_signature);

    // public fields
    for (const clang::DeclaratorDecl *field : public_fields_view(cur_decl)
        | std::views::filter([](const clang::DeclaratorDecl *field) {
            return !meta::impl::function_tag(field->getType());
          })) {
      std::optional public_access_path = pending.public_access_path;

      if (public_access_path) {
        public_access_path->steps.emplace_back(meta::type_access_path::field{
          .name = field->getNameAsString(),
        });
      }

      enqueue(dependency_parent,
        field->getType().getTypePtr(),
        std::move(public_access_path));
    }
  }

  collected.erase(root_type);
  return {
    .types = {collected.begin(), collected.end()},
    .dependencies_by_type = std::move(dependencies_by_type),
    .public_access_path_by_type = std::move(public_access_path_by_type),
    .skipped_virtual_base_dependencies =
      std::move(skipped_virtual_base_dependencies),
  };
}

auto meta::record_data::from_type(const clang::ASTContext &ast,
  const clang::RecordType *t) -> record_data {
  assert(t);

  const clang::RecordDecl &r_decl = *t->getDecl();
  const clang::CXXRecordDecl *cxx_decl = t->getAsCXXRecordDecl();
  auto aggregate_fields = r_decl.fields() //
    | std::views::filter(std::not_fn(&clang::FieldDecl::isUnnamedBitField));
  const std::vector public_field_decls =
    public_fields_view(&r_decl) | std::ranges::to<std::vector>();

  return {
    .public_bases = cxx_decl //
      ? public_bases_view(cxx_decl) //
        | std::views::filter([](const clang::CXXRecordDecl *base) {
            return !base->isInStdNamespace();
          })
        | std::views::transform([&ast](const clang::CXXRecordDecl *rd) {
            const auto *type = clang::cast<clang::TagType>(
              ast.getCanonicalTagType(rd).getTypePtr());

            return meta::reflectable_reference{
              .id = meta::reflectable_type_id(ast, type),
              .concrete_id = meta::canonical_type_id(ast, type),
            };
          })
        | std::ranges::to<std::vector>()
      : std::vector<meta::reflectable_reference>{},

    .public_fields = public_field_decls
      | std::views::transform(
        std::bind_front(meta::field_data::from_decl, std::cref(ast)))
      | std::ranges::to<std::vector>(),

    .public_function_fields = public_field_decls
      | std::views::transform([](const clang::DeclaratorDecl *field) {
          return std::pair{field, meta::impl::function_from_field_tag(field)};
        })
      | std::views::filter(
        [](const auto &entry) { return nullptr != entry.second; })
      | std::views::transform([&ast](const auto &entry) {
          return meta::impl::function_data_from(ast,
            entry.first->getNameAsString(),
            *entry.second,
            /*member_method=*/false);
        })
      | std::ranges::to<std::vector>(),

    .public_methods = cxx_decl //
      ? public_methods_view(cxx_decl) //
        | std::views::transform([&ast](const clang::CXXMethodDecl *method) {
            return meta::impl::function_data_from(ast,
              method->getNameAsString(),
              *method,
              /*member_method=*/true);
          })
        | std::ranges::to<std::vector>()
      : std::vector<meta::function_data>{},

    .declared_member_names = r_decl.getDefinitionOrSelf()->lookups()
      | std::views::filter(
        [](auto declarations) { return !declarations.empty(); })
      | std::views::transform([](auto declarations) {
          return declarations.front()->getNameAsString();
        })
      | std::ranges::to<std::set>(),

    .skipped_overloaded_methods = cxx_decl
      ? skipped_overloaded_public_method_names(cxx_decl)
      : std::set<std::string>{},

    .type = meta::impl::record_kind_from_decl(r_decl),

    // Unlike public_bases, this includes bases that are not reflected.
    .has_bases = cxx_decl && !cxx_decl->bases().empty(),

    // Designators can name only direct non-static data members. Bases and
    // unnamed members cannot be represented by the generated initializer;
    // positional initialization places base subobjects before members. The
    // current field-only renderer therefore rejects both cases. Union active
    // member selection is not part of the Fields protocol.
    .is_aggregatable = cxx_decl && cxx_decl->isAggregate() && !r_decl.isUnion()
      && cxx_decl->bases().empty()
      && std::ranges::none_of(public_field_decls,
        [](const clang::DeclaratorDecl *field) {
          return llvm::isa<clang::FieldDecl>(field)
            && nullptr != meta::impl::function_from_field_tag(field);
        })
      && std::ranges::all_of(aggregate_fields,
        [](const clang::FieldDecl *field) {
          return field->getIdentifier() != nullptr;
        }),

    .has_template_parent =
      cxx_decl && has_template_record_parent(cxx_decl->getDeclContext()),

    .template_info =
      fn::maybe(llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(&r_decl))
        .transform(
          std::bind_front(meta::template_data::from_decl, std::cref(ast))),
  };
}

auto meta::enum_data::from_type(const clang::EnumType *t) -> enum_data {
  assert(t);

  const clang::EnumDecl &ed = *t->getDecl();
  util::viewable_range_of<std::string> auto names = //
    ed.enumerators() //
    | std::views::transform(&clang::EnumDecl::getName)
    | std::views::transform(omni::fn::as<std::string_view>());

  // ad hoc: `underlying_type` is emitted into a private, target-specific
  // generated header which, as of this writing, is not intended for
  // distribution. Using the canonical target spelling is assumed safe and
  // avoids aliases whose declarations appear only after the header is
  // force-included.
  return {
    .is_scoped = ed.isScoped(),
    .is_fixed = ed.isFixed(),
    .underlying_type = ed.isFixed() //
      ? ed.getIntegerType().getCanonicalType().getAsString()
      : "",
    .enumerators = names | std::ranges::to<std::vector<std::string>>(),
  };
}

// refactorme: this exists only because of std::variant clumsy initialization
meta::reflectable match_reflectable_type(const diagnostics &log,
  const clang::ASTContext &ast,
  const clang::TagType *t) {
  assert(t);

  using record_or_enum = std::variant<meta::record_data, meta::enum_data>;
  static_assert(std::same_as<record_or_enum, decltype(meta::reflectable::data)>,
    "Inconsistency for reflectable types detected.");

  const meta::type_id concrete_id = meta::canonical_type_id(ast, t);
  record_or_enum data = clang::isa<clang::EnumType>(t)
    ? record_or_enum(
        meta::enum_data::from_type(clang::cast<clang::EnumType>(t)))
    : record_or_enum(
        meta::record_data::from_type(ast, clang::cast<clang::RecordType>(t)));

  if (const auto *record = std::get_if<meta::record_data>(&data)) {
    for (const meta::field_data &field : record->public_fields
        | std::views::filter([](const meta::field_data &candidate) {
            return candidate.has_default_member_initializer
              && !candidate.default_initializer;
          })) {
      log(log_level::warning, [&concrete_id, &field] {
        return std::format(
          "\ndefault value for field '{}::{}' skipped: its initializer "
          "cannot be copied safely into generated metadata.",
          concrete_id,
          field.declaration.name);
      });
    }

    for (const meta::field_data &field : record->public_fields
        | std::views::filter([](const meta::field_data &candidate) {
            return candidate.is_bitfield && !candidate.bit_width;
          })) {
      log(log_level::warning, [&concrete_id, &field] {
        return std::format(
          "\nbit width for field '{}::{}' skipped: template-dependent "
          "width expressions are not supported yet.",
          concrete_id,
          field.declaration.name);
      });
    }
  }

  return {
    .id = meta::reflectable_type_id(ast, t),
    .concrete_id = concrete_id,
    .public_access_path = {},
    .annotation = std::invoke([&ast, t] {
      const auto *spec =
        llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(t->getDecl());

      return meta::annotation_from_decl(ast,
        spec ? static_cast<const clang::Decl *>(spec->getSpecializedTemplate())
             : static_cast<const clang::Decl *>(t->getDecl()));
    }),
    .data = std::move(data),
    .definition = resolve_definition(ast, t->getDecl()),
  };
}

auto meta::resolve_reflected_type(const diagnostics &log,
  clang::QualType template_arg,
  clang::Sema &sema,
  clang::SourceLocation point_of_instantiation,
  const clang::ASTContext &ast,
  const std::set<type_id> &resolved_concrete_types,
  const std::set<type_id> &metadata_skips,
  ast::caller_cache &callers)
  -> std::expected<reflected_type_info, std::string> {
  const auto match_record_type = //
    [&ast, &log](const std::string &id, const clang::RecordType *t)
    -> std::variant<reflectable, non_reflectable, already_reflected> {
    if (t->getDecl()->isInStdNamespace())
      return non_reflectable{
        .id = id,
        .concrete_id = canonical_type_id(ast, t),
      };

    return match_reflectable_type(log, ast, t);
  };

  while (template_arg->isReferenceType())
    template_arg = template_arg->getPointeeType();

  const clang::Type &template_arg_type =
    *ast.getCanonicalType(template_arg.getUnqualifiedType()).getTypePtr();

  // todo: C-arrays, pointers?

  // not a struct|class|union|enum
  if (!clang::isa<clang::TagType>(template_arg_type)) {
    const type_id type = canonical_type_id(ast, &template_arg_type);

    return reflected_type_info{
      .type =
        non_reflectable{
          .id = type,
          .concrete_id = type,
        },
      .dependencies = {},
      .dependencies_by_type = {},
      .public_access_path_by_type = {},
    };
  }

  const auto *tag_type = clang::cast<clang::TagType>(&template_arg_type);
  const meta::type_id id = reflectable_type_id(ast, tag_type);
  const meta::type_id concrete_id = canonical_type_id(ast, tag_type);

  if (resolved_concrete_types.contains(concrete_id)) {
    return reflected_type_info{
      .type =
        already_reflected{
          .id = id,
          .concrete_id = concrete_id,
        },
      .dependencies = {}, //< refactorme: dependencies here make no sense
      .dependencies_by_type = {},
      .public_access_path_by_type = {},
    };
  }

  if (clang::isa<clang::EnumType>(template_arg_type)) {
    const auto *enum_type = clang::cast<clang::EnumType>(&template_arg_type);
    return reflected_type_info{
      .type =
        reflectable{
          .id = id,
          .concrete_id = concrete_id,
          .public_access_path = {},
          .annotation = annotation_from_decl(ast, enum_type->getDecl()),
          .data = enum_data::from_type(enum_type),
          .definition = resolve_definition(ast, enum_type->getDecl()),
        },
      .dependencies = {},
      .dependencies_by_type = {},
      .public_access_path_by_type = {},
    };
  }

  const auto *record_type = clang::cast<clang::RecordType>(&template_arg_type);
  const clang::RecordDecl *record_decl = record_type->getDecl();
  if (llvm::isa<clang::ClassTemplatePartialSpecializationDecl>(record_decl)) {
    return std::unexpected(
      std::format("unsupported partial record template specialization '{}' "
                  "reached resolution after reflected_call argument validation",
        id));
  }

  if (const auto *spec =
        llvm::dyn_cast<clang::ClassTemplateSpecializationDecl>(record_decl)) {
    if (clang::TSK_ExplicitSpecialization == spec->getSpecializationKind()) {
      return std::unexpected(std::format(
        "unsupported explicit record template specialization '{}' "
        "reached resolution after reflected_call argument validation",
        id));
    }
  }

  if (has_template_record_parent(record_decl->getDeclContext())) {
    return std::unexpected(std::format(
      "unsupported record '{}' nested inside a template record reached "
      "resolution after reflected_call argument validation",
      id));
  }

  collected_dependencies dependencies =
    recursively_collect_dependency_types(log,
      sema,
      point_of_instantiation,
      ast,
      resolved_concrete_types,
      metadata_skips,
      *record_type->getAsCXXRecordDecl(),
      callers);

  return reflected_type_info{
    .type = match_record_type(id, record_type),
    .dependencies = dependencies.types
      | std::views::transform(
        [&ast, &dependencies, &log](const clang::TagType *type) {
          meta::reflectable reflected = match_reflectable_type(log, ast, type);

          if ((meta::type_definition::non_public
                & reflected.definition.definition_flags)
            && dependencies.public_access_path_by_type.contains(
              reflected.concrete_id)) {
            reflected.public_access_path =
              dependencies.public_access_path_by_type.at(reflected.concrete_id);
          }

          return reflected;
        })
      | std::ranges::to<std::vector>(),
    .dependencies_by_type = std::move(dependencies.dependencies_by_type),
    .public_access_path_by_type =
      std::move(dependencies.public_access_path_by_type),
    .skipped_virtual_base_dependencies =
      std::move(dependencies.skipped_virtual_base_dependencies),
  };
}

namespace render::impl {

std::string escaped_string_literal_content(std::string_view s) {
  std::string out;
  llvm::raw_string_ostream{out}.write_escaped(s);
  return out;
}

std::string documentation_method(std::string_view documentation,
  std::string_view indent = "  ") {
  return std::format(
    "\n{1}static constexpr auto documentation() noexcept"
    "\n{1}  -> const char(&)[sizeof(\"{0}\")] {{"
    "\n{1}  return \"{0}\";"
    "\n{1}}}",
    escaped_string_literal_content(documentation),
    indent);
}

// render `_omni_{root}_as_root` for `root::inner_type` as input
std::string enclosing_root_as_dependent(const meta::nm_qual_type &inner_type) {
  assert(!inner_type.enclosing_records.empty());
  assert(!inner_type.enclosing_records.front().empty()
    && "can't access unnamed root");

  std::vector elems = //
    inner_type.namespaces //
    | std::views::transform(&meta::namespace_component::name)
    | std::views::transform(omni::fn::as<std::string_view>())
    | std::views::filter([](std::string_view s) { return !s.empty(); })
    | std::ranges::to<std::vector>();

  elems.push_back(inner_type.enclosing_records.front());

  return std::format("_omni_{}_as_root",
    elems | std_c::views::join_with("_"sv) | util::format_range);
}

// Makes a qualified type name dependent so it can be used in SFINAE even when
// the root type is only forward-declared.
// Example: `typename _omni_get_outer<Inner>::inner` denotes `outer::inner`.
// Intended to defer nested-name lookup until the enclosing type is complete.
std::string declaration_for_enclosing_root_as_dependent(
  const meta::nm_qual_type &inner_type) {
  std::vector elems = //
    inner_type.namespaces //
    | std::views::transform(&meta::namespace_component::name)
    | std::views::transform(omni::fn::as<std::string_view>())
    | std::views::filter([](std::string_view s) { return !s.empty(); })
    | std::ranges::to<std::vector>();

  elems.push_back(inner_type.enclosing_records.front());

  return std::format(
    "template <typename Inner>"
    "\nusing {} = typename _wrt<{}, Inner>::type;",
    enclosing_root_as_dependent(inner_type),
    elems | std_c::views::join_with("::"sv) | util::format_range);
}

std::string forward_declaration_for_enclosing_root(
  const meta::nm_qual_type &inner_type) {
  assert(!inner_type.enclosing_records.empty());
  assert(inner_type.enclosing_root_kind);

  return std::format(
    "{}"
    "{};"
    "{}",
    inner_type.namespaces //
      | std::views::transform([](const meta::namespace_component &ns) {
          return std::format("{}\n", namespace_opening(ns));
        }) //
      | util::format_range,
    std::format("{} {}", *inner_type.enclosing_root_kind,
      inner_type.enclosing_records.front()),
    inner_type.namespaces //
      | std::views::reverse //
      | std::views::transform([](const meta::namespace_component &ns) {
          return std::format("\n}} // namespace {}", ns.name);
        }) //
      | util::format_range);
}

std::string format_qualified_inner_type_from_root(const std::string &root,
  const meta::nm_qual_type &inner_type) {
  assert(inner_type.name && "unnamed types are not yet supported");
  const std::string leaf = inner_type.name->contains('<')
    ? std::format("template {}", *inner_type.name)
    : *inner_type.name;

  const std::array spans{
    std::span<const std::string>{&root, 1},
    std::span<const std::string>{inner_type.enclosing_records}.subspan(1),
    std::span<const std::string>{&leaf, 1},
  };

  return std::format("{}",
    spans //
      | std::views::join //
      | std_c::views::join_with("::"sv) //
      | util::format_range);
}

// render `typename _omni_{root}_as_root<{param}>::inner`
std::string qualified_inner_type_from_fwd_root(
  const meta::nm_qual_type &inner_type,
  std::string_view param) {
  assert(inner_type.name && "unnamed types are not yet supported");
  const std::string root =
    std::format("{}<{}>", enclosing_root_as_dependent(inner_type), param);

  return std::format("typename {}",
    format_qualified_inner_type_from_root(root, inner_type));
}

template <meta::reflectable_data Data>
std::string reflectable_tag(const Data &d) {
  if constexpr (std::same_as<meta::record_data, Data>) {
    return std::format("{}", d.type);
  } else {
    static_assert(std::same_as<meta::enum_data, Data>);
    // Scoped and unscoped enum type references both use `enum E`;
    // `enum class E` is valid only when declaring the enum.
    return "enum";
  }
}

template <meta::reflectable_data Data>
std::string_view reflectable_entity(const Data &) {
  if constexpr (std::same_as<meta::record_data, Data>)
    return "record";
  else {
    static_assert(std::same_as<meta::enum_data, Data>);
    return "enumeration";
  }
}

template <meta::reflectable_data Data>
std::string reflectable_head(const meta::nm_qual_type &t,
  std::string_view annotation,
  const Data &d) {
  // to support, I need to store the decl name for `decltype(instance)`
  assert(t.name && "unnamed structs not supported");

  if constexpr (std::same_as<meta::record_data, Data>) {
    if (d.template_info) {
      const std::string template_args = format_template_args(*d.template_info);
      const std::string reflected_type_name =
        format_primary_template_type_name(t, d.template_info->primary_name);

      const std::string reflected_qualified_type_name =
        format_primary_template_qualified_type_name(t,
          d.template_info->primary_name);

      const std::string generated_type_name =
        std::format("{}<{}>", reflected_qualified_type_name, template_args);

      // todo: when/if explicit or partial specializations are implemented,
      // reflected type names and namespace-qualified names must describe the
      // selected specialization. For primary templates, returning the primary
      // template name is intentional.
      return std::format(
        "{4}"
        "\nstruct _reflected<{0} {1}, omnirefl_binding> {{"
        "\n  // Alias the tag for MSVC; typedef also supports older MinGW."
        "\n  typedef {0} {1} source_type;"
        "\n  static_assert(std::is_same<source_type, omnirefl_binding>::value,"
        "\n    \"omnirefl: unexpected types mismatch, try regenerating\");"
        "\n"
        "\n  // Keep field inspection dependent until the source type is complete."
        "\n  using type = omnirefl_binding;"
        "\n"
        "\n  static constexpr omni::reflected_entity entity() noexcept {{"
        "\n    return omni::reflected_entity::{2};"
        "\n  }}"
        "\n"
        "\n  static constexpr auto type_name() noexcept"
        "\n    -> const char(&)[sizeof(\"{3}\")] {{"
        "\n    return \"{3}\";"
        "\n  }}"
        "\n"
        "\n  static constexpr auto qualified_type_name() noexcept"
        "\n    -> const char(&)[sizeof(\"{5}\")] {{"
        "\n    return \"{5}\";"
        "\n  }}"
        "{6}",

        // 0
        reflectable_tag(d),

        // 1
        generated_type_name,

        // 2
        reflectable_entity(d),

        // 3
        reflected_type_name,

        // 4
        std::format("template <\n  {},\n  typename omnirefl_binding\n>",
          format_template_params(d.template_info->params, 1)),

        // 5
        reflected_qualified_type_name,

        // 6
        documentation_method(annotation));
    }
  }

  return std::format(
    "template <typename T>"
    "\nstruct _reflected<{0} {1}, T> {{"
    "\n  // Alias the tag for MSVC; typedef also supports older MinGW."
    "\n  typedef {0} {1} source_type;"
    "\n  static_assert(std::is_same<source_type, T>::value,"
    "\n    \"omnirefl: unexpected types mismatch, try regenerating\");"
    "\n"
    "\n  // Keep field inspection dependent until the source type is complete."
    "\n  using type = T;"
    "\n"
    "\n  static constexpr omni::reflected_entity entity() noexcept {{"
    "\n    return omni::reflected_entity::{2};"
    "\n  }}"
    "\n"
    "\n  static constexpr auto type_name() noexcept"
    "\n    -> const char(&)[sizeof(\"{3}\")] {{"
    "\n    return \"{3}\";"
    "\n  }}"
    "\n"
    "\n  static constexpr auto qualified_type_name() noexcept"
    "\n    -> const char(&)[sizeof(\"{4}\")] {{"
    "\n    return \"{4}\";"
    "\n  }}"
    "{5}",

    // 0
    reflectable_tag(d),

    // 1
    meta::format(t),

    // 2
    reflectable_entity(d),

    // 3
    meta::format_type_name(t),

    // 4
    meta::format(t),

    // 5
    documentation_method(annotation));
}

// FIXME: [low] Keep saved access paths consistent with their rendering root.
// For root::type = owner and owner::value_type = item, replaying [type,
// value_type] from owner produces owner::type::value_type instead of the valid
// owner::value_type. This uncommon route is avoidable by reflecting owner
// directly. See alias_dependency.DISABLED_indirect_public_alias_exposes_type.
std::string format_accessed_type(std::string root,
  const meta::type_access_path &path) {
  return std::ranges::fold_left(path.steps,
    std::move(root),
    [](std::string type, const auto &step) -> std::string {
      return std::visit(
        [&type]<typename Step>(const Step &access) -> std::string {
          if constexpr (std::same_as<meta::type_access_path::field, Step>) {
            return std::format("decltype(std::declval<{}>().{})",
              type,
              access.name);
          } else if constexpr (std::same_as<meta::type_access_path::member_type,
                                 Step>) {
            return type.starts_with("typename ")
              ? std::format("{}::{}", type, access.name)
              : std::format("typename {}::{}", type, access.name);
          } else {
            static_assert(
              std::same_as<meta::type_access_path::template_arg, Step>);
            return std::format("typename ::omni::{}<{}, {}>::type",
              access.is_variant ? "variant_alternative" : "tuple_element",
              access.index,
              type);
          }
        },
        step);
    });
}

// SFINAE specialization for inner types of forward-declared types.
template <meta::reflectable_data Data>
std::string inner_reflectable_head(const meta::nm_qual_type &t,
  const meta::type_access_path &public_access_path,
  std::string_view annotation,
  const Data &d) {
  assert(t.name && "unnamed inner structs not supported");

  const std::string access_root_for =
    std::format("{}<T>", enclosing_root_as_dependent(t));

  const std::string matched_type = public_access_path.steps.empty()
    ? std::format("typename {}",
        format_qualified_inner_type_from_root(access_root_for, t))
    : format_accessed_type(access_root_for, public_access_path);

  return std::format(
    "template <typename T>"
    "\nstruct _reflected<T, typename std::enable_if<"
    "\n  std::is_same<T, {0}>::value, T>::type> {{"
    "\n  "
    "\n  // Internal discovery hook for the reflected C++ type."
    "\n  using type = T;"
    "\n"
    "\n  static constexpr omni::reflected_entity entity() noexcept {{"
    "\n    return omni::reflected_entity::{1};"
    "\n  }}"
    "\n"
    "\n  static constexpr auto type_name() noexcept"
    "\n    -> const char(&)[sizeof(\"{2}\")] {{"
    "\n    return \"{2}\";"
    "\n  }}"
    "\n"
    "\n  static constexpr auto qualified_type_name() noexcept"
    "\n    -> const char(&)[sizeof(\"{3}\")] {{"
    "\n    return \"{3}\";"
    "\n  }}"
    "{4}",

    // 0
    matched_type,

    // 1
    reflectable_entity(d),

    // 2
    meta::format_type_name(t),

    // 3
    meta::format(t),

    // 4
    documentation_method(annotation));
}

std::string aggregate_into_head(const meta::nm_qual_type &t,
  const meta::record_data &d) {
  assert(t.name && "unnamed structs not supported");

  if (d.template_info) {
    const std::string template_args = format_template_args(*d.template_info);
    const std::string generated_type_name = std::format("{}<{}>",
      format_primary_template_qualified_type_name(t,
        d.template_info->primary_name),
      template_args);

    return std::format(
      "template <\n  {2},\n  typename T\n>"
      "\nstruct aggregate_into_t<{0} {1}, T> {{"
      "\n  // Alias the tag for MSVC; typedef also supports older MinGW."
      "\n  typedef {0} {1} source_type;"
      "\n  static_assert(std::is_same<source_type, T>::value,"
      "\n    \"omnirefl: unexpected types mismatch, try regenerating\");",
      reflectable_tag(d),
      generated_type_name,
      format_template_params(d.template_info->params, 1));
  }

  return std::format(
    "template <typename T>"
    "\nstruct aggregate_into_t<{0} {1}, T> {{"
    "\n  // Alias the tag for MSVC; typedef also supports older MinGW."
    "\n  typedef {0} {1} source_type;"
    "\n  static_assert(std::is_same<source_type, T>::value,"
    "\n    \"omnirefl: unexpected types mismatch, try regenerating\");",
    reflectable_tag(d),
    meta::format(t));
}

std::string inner_aggregate_into_head(const meta::nm_qual_type &t,
  const meta::type_access_path &public_access_path) {
  const std::string access_root_for =
    std::format("{}<T>", enclosing_root_as_dependent(t));
  const std::string matched_type = public_access_path.steps.empty()
    ? std::format("typename {}",
        format_qualified_inner_type_from_root(access_root_for, t))
    : format_accessed_type(access_root_for, public_access_path);

  return std::format(
    "template <typename T>"
    "\nstruct aggregate_into_t<T, typename std::enable_if<"
    "\n  std::is_same<T, {}>::value, T>::type> {{",
    matched_type);
}

std::string reflectable_body(const meta::enum_data &d) {
  return std::format(
    "\n  static constexpr bool has_fixed_underlying_type() noexcept {{"
    " return {}; }}"
    "\n  constexpr static auto enumerators() noexcept"
    "\n    -> ::omni::compat::array<::omni::compat::pair<type, const char*>, {}> {{"
    "\n      return {{{{"
    "\n        {},"
    "\n      }}}};"
    "\n    }}"
    "\n}};",
    d.is_fixed,
    d.enumerators.size(),
    d.enumerators //
      | std::views::transform([](std::string_view e) {
          return std::format("{{type::{0}, \"{0}\"}}", e);
        })
      | std_c::views::join_with(",\n        "sv) //
      | util::format_range);
}

std::string function_parameter_metadata(
  const meta::value_declaration_data &parameter,
  std::size_t index) {
  return std::format(
    "    struct arg{0}_t {{"
    "\n      using type = typename std::tuple_element<{0},"
    "\n        typename function_sig::argument_types>::type;"
    "\n"
    "\n      static constexpr auto name() noexcept"
    "\n        -> const char(&)[sizeof(\"{1}\")] {{"
    "\n        return \"{1}\";"
    "\n      }}"
    "\n"
    "\n      static constexpr auto type_name() noexcept"
    "\n        -> const char(&)[sizeof(\"{2}\")] {{"
    "\n        return \"{2}\";"
    "\n      }}"
    "\n"
    "\n      static constexpr auto qualified_type_name() noexcept"
    "\n        -> const char(&)[sizeof(\"{3}\")] {{"
    "\n        return \"{3}\";"
    "\n      }}"
    "{4}"
    "\n    }};",

    // 0
    index,

    // 1
    escaped_string_literal_content(parameter.name),

    // 2
    escaped_string_literal_content(parameter.spelled_type_name),

    // 3
    escaped_string_literal_content(parameter.spelled_qualified_type_name),

    // 4
    documentation_method(parameter.annotation, "      "));
}

std::string function_return_metadata(
  const meta::value_declaration_data &result) {
  return std::format(
    "    struct ret_t {{"
    "\n      using type = typename function_sig::return_type;"
    "\n"
    "\n      static constexpr auto type_name() noexcept"
    "\n        -> const char(&)[sizeof(\"{0}\")] {{"
    "\n        return \"{0}\";"
    "\n      }}"
    "\n"
    "\n      static constexpr auto qualified_type_name() noexcept"
    "\n        -> const char(&)[sizeof(\"{1}\")] {{"
    "\n        return \"{1}\";"
    "\n      }}"
    "{2}"
    "\n    }};",

    // 0
    escaped_string_literal_content(result.spelled_type_name),

    // 1
    escaped_string_literal_content(result.spelled_qualified_type_name),

    // 2
    documentation_method(result.annotation, "      "));
}

std::string function_metadata(const meta::function_data &function,
  std::string_view generated_name) {
  const std::string pointer = function.member_method
    ? std::format("&_T::{}", function.name)
    : std::format(
        "omni::traits::template_value("
        "\n        omni::compat::decay_t<decltype("
        "\n          std::declval<_T &>().{})>{{}})",
        function.name);

  const std::string invocation = function.member_method
    ? std::format(
        "\n\n    template <typename _T, typename... Argument>"
        "\n    static constexpr auto invoke(_T &record, Argument &&...argument)"
        "\n      -> decltype(record.{0}(std::forward<Argument>(argument)...)) {{"
        "\n      return record.{0}(std::forward<Argument>(argument)...);"
        "\n    }}",
        function.name)
    : std::string{};

  return std::format(
    "  struct {0} {{"
    "\n    using owner_type = typename _reflected::type;"
    "\n    template <typename _T = typename _reflected::type>"
    "\n    static constexpr auto pointer() noexcept"
    "\n      -> decltype({1}) {{"
    "\n      return {1};"
    "\n    }}"
    "\n"
    "\n    using function_sig ="
    "\n      omni::traits::function_signature<decltype(pointer())>;"
    "\n"
    "\n{2}"
    "\n"
    "\n{3}"
    "\n"
    "\n    using params_t = std::tuple<{4}>;"
    "\n"
    "\n    static constexpr auto name() noexcept"
    "\n      -> const char(&)[sizeof(\"{5}\")] {{"
    "\n      return \"{5}\";"
    "\n    }}"
    "{6}"
    "\n    static constexpr bool is_static() noexcept {{ return {7}; }}"
    "{8}"
    "\n  }};",

    // 0
    generated_name,

    // 1
    pointer,

    // 2
    function.params | std_c::views::enumerate //
      | std::views::transform([](const auto &indexed) {
          const auto &[index, parameter] = indexed;
          return function_parameter_metadata(parameter, index);
        })
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 3
    function_return_metadata(function.result),

    // 4
    std::views::iota(std::size_t{0}, function.params.size()) //
      | std::views::transform([](std::size_t index) {
          return std::format("omni::function_param_meta_t<arg{}_t>", index);
        })
      | std_c::views::join_with(",\n      "sv) //
      | util::format_range,

    // 5
    escaped_string_literal_content(function.name),

    // 6
    documentation_method(function.annotation, "    "),

    // 7
    function.is_static,

    // 8
    invocation);
}

std::string indent_lines(std::string_view source) {
  return source //
    | std::views::split('\n')
    | std::views::transform([](auto line) {
        const std::string text = line | std::ranges::to<std::string>();
        return text.empty() ? text : "  " + text;
      })
    | std_c::views::join_with("\n"sv)
    | std::ranges::to<std::string>();
}

// TODO: [high] Add an "as static" access path for static members without a
// record object; preserve the existing record-based access and bindings.
std::string reflectable_body(const meta::record_data &d) {
  const auto format_field = //
    [&d](const meta::field_data &f) {
      const meta::value_declaration_data &declaration = f.declaration;

      const auto function = std::ranges::find(d.public_function_fields,
        declaration.name,
        &meta::function_data::name);

      const std::string callable_metadata = std::format(
        "\n    static constexpr bool has_callable_metadata() noexcept"
        " {{ return {}; }}"
        "{}",
        function != d.public_function_fields.end(),
        function != d.public_function_fields.end()
          ? std::format( //
              "\n\n{}\n"
              "    using callable_metadata ="
              " omni::function_meta_t<callable_t>;",
              indent_lines(function_metadata(*function, "callable_t")))
          : std::string{});

      const std::string default_value = std::format(
        "\n"
        "\n    static constexpr bool has_default_member_initializer() noexcept"
        " {{ return {0}; }}"
        "\n    static constexpr bool has_default_value_access() noexcept"
        " {{ return {1}; }}"
        "{2}",
        f.has_default_member_initializer,
        f.default_initializer.has_value(),
        f.default_initializer
          ? std::format( //
              "\n"
              "\n    static const type &default_value() {{"
              "\n      static const type value {};"
              "\n      return value;"
              "\n    }}",
              *f.default_initializer)
          : std::string{});

      const std::string accessors = std::invoke([&f, &declaration] {
        // Misaligned packed raw arrays emit metadata without accessors.
        if (meta::field_data::value_access::misaligned_array == f.access)
          return std::string{};

        const bool by_reference =
          meta::field_data::value_access::reference == f.access;

        const std::string value_type = //
          by_reference
          ? std::format("decltype((t.{}))", declaration.name)
          : std::format("omni::compat::remove_cvref_t<decltype(t.{})>",
              declaration.name);

        return std::format(
          "\n\n    // Emitted for reference and copy access."
          "\n    // Lvalue access preserves bound-record qualification."
          "\n    template <typename _T>"
          "\n    static constexpr auto value(const _T &t) noexcept"
          "\n      -> {1} {{"
          "\n      return {2};"
          "\n    }}"
          "\n\n    // Emitted for reference and copy access."
          "\n    // Supports assignment through the public writable-field wrapper."
          "\n    template <typename _T, typename V>"
          "\n    static void set_value(_T &t, V &&v) {{"
          "\n      t.{0} = std::forward<V>(v);"
          "\n    }}"
          "{3}",
          declaration.name,
          value_type,
          std::format("t.{}", declaration.name),
          by_reference
            ? std::format(
                "\n\n    // Emitted only for fields that can bind to a reference."
                "\n    template <typename _T>"
                "\n    static constexpr auto ref(_T &t) noexcept"
                "\n      -> decltype((t.{0})) {{"
                "\n      return t.{0};"
                "\n    }}",
                declaration.name)
            : std::string{});
      });

      const std::string type_alias = std::format(
        "\n    using type ="
        "\n      decltype(_reflected::type::{});",
        declaration.name);

      // Ad hoc: inspecting a deprecated member's type instantiates a reference
      // that warns even when the user only reads metadata.
      // TODO: [medium] Keep generated metadata inspection warning-neutral
      // without suppressing diagnostics for actual deprecated-member access.
      const std::string field_type = f.is_deprecated
        ? std::format(
            "\n    // Internal type inspection of an intentionally deprecated member."
            "\n#if defined(_MSC_VER)"
            "\n#  pragma warning(push)"
            "\n#  pragma warning(disable: 4996)"
            "\n#elif defined(__GNUC__) || defined(__clang__)"
            "\n#  pragma GCC diagnostic push"
            "\n#  pragma GCC diagnostic ignored \"-Wdeprecated-declarations\""
            "\n#endif"
            "{}"
            "\n#if defined(_MSC_VER)"
            "\n#  pragma warning(pop)"
            "\n#elif defined(__GNUC__) || defined(__clang__)"
            "\n#  pragma GCC diagnostic pop"
            "\n#endif",
            type_alias)
        : type_alias;

      return std::format(
        "  struct {0}_t {{"
        "{14}"
        "\n"
        "\n    static constexpr auto name() noexcept"
        "\n      -> const char(&)[sizeof(\"{0}\")] {{"
        "\n      return \"{0}\";"
        "\n    }}"
        "\n"
        "\n    static constexpr auto type_name() noexcept"
        "\n      -> const char(&)[sizeof(\"{5}\")] {{"
        "\n      return \"{5}\";"
        "\n    }}"
        "\n"
        "\n    static constexpr auto qualified_type_name() noexcept"
        "\n      -> const char(&)[sizeof(\"{6}\")] {{"
        "\n      return \"{6}\";"
        "\n    }}"
        "{7}"
        "\n"
        "\n    static constexpr bool is_const() noexcept"
        " {{ return std::is_const<type>::value; }}"
        "\n    static constexpr bool is_mutable() noexcept {{ return {1}; }}"
        "\n    static constexpr bool is_volatile() noexcept"
        " {{ return std::is_volatile<type>::value; }}"
        "\n    static constexpr bool has_value_access() noexcept"
        " {{ return {2}; }}"
        "\n    static constexpr bool has_reference_access() noexcept"
        " {{ return {3}; }}"
        "\n    static constexpr bool is_deprecated() noexcept"
        " {{ return {4}; }}"
        "{8}"
        "{9}"
        "{10}"
        "\n    static constexpr bool is_static() noexcept {{ return {11}; }}"
        "\n    static constexpr bool is_bitfield() noexcept {{ return {12}; }}"
        "{13}"
        "\n  }};",
        // 0
        declaration.name,

        // 1
        bool(meta::field_data::as_mutable == f.qualified),

        // 2
        meta::field_data::value_access::misaligned_array != f.access,

        // 3
        meta::field_data::value_access::reference == f.access,

        // 4
        f.is_deprecated,

        // 5
        escaped_string_literal_content(declaration.spelled_type_name),

        // 6
        escaped_string_literal_content(declaration.spelled_qualified_type_name),

        // 7
        documentation_method(declaration.annotation, "    "),

        // 8
        default_value,

        // 9
        accessors,

        // 10
        callable_metadata,

        // 11
        f.is_static,

        // 12
        f.is_bitfield,

        // 13
        f.bit_width
          ? std::format(
              "\n    static constexpr unsigned bit_width() noexcept"
              " {{ return {}; }}",
              *f.bit_width)
          : std::string{},

        // 14
        field_type);
    };

  const std::string fields = d.public_fields.empty()
    ? std::string("  // no reflectable fields detected")
    : std::format("  struct fields {{\n{}\n  }};",
        indent_lines(d.public_fields //
          | std::views::transform(format_field)
          | std_c::views::join_with("\n\n"sv)
          | std::ranges::to<std::string>()));

  const std::string methods = d.public_methods.empty()
    ? std::string("  // no reflectable methods detected")
    : std::format("  struct methods {{\n{}\n  }};",
        indent_lines(d.public_methods //
          | std::views::transform([](const auto &function) {
              return function_metadata(function, function.generated_name);
            })
          | std_c::views::join_with("\n\n"sv)
          | std::ranges::to<std::string>()));

  // Non-emitted declarations (for example enumerators or consteval functions)
  // still hide inherited members with the same name.
  const std::string declared_names = std::format(
    "\n\n  static constexpr bool declares_member_name(const char *{}) noexcept {{"
    "\n    return {};"
    "\n  }}",
    d.declared_member_names.empty() ? "" : "name",
    d.declared_member_names.empty() //
      ? "false"
      : d.declared_member_names //
        | std::views::transform([](std::string_view name) {
            return std::format("omni::detail::_same_field_name(name, \"{}\")",
              escaped_string_literal_content(name));
          })
        | std_c::views::join_with(" ||\n      "sv)
        | std::ranges::to<std::string>());

  // REFACTORME: Consider rendering named subparts, as fields and methods
  // already do, to shorten the format call and keep placeholders near their
  // arguments.
  return std::format(
    "{}"
    "\n"
    // todo: consider a comment here for ignored fields
    "\n  using own_public_fields_t ="
    "\n    std::tuple<{}>;"
    "\n"
    "\n{}"
    "\n"
    "\n  using own_public_methods_t ="
    "\n    std::tuple<{}>;"
    "\n"
    "\n  static constexpr bool has_bases() noexcept {{ return {}; }}"
    "\n  static constexpr bool is_aggregatable() noexcept {{ return {}; }}"
    "\n  static constexpr bool is_union() noexcept {{ return {}; }}"
    "\n  static constexpr bool is_template() noexcept {{ return {}; }}"
    "\n}};",

    fields + declared_names,

    d.public_fields //
      | std::views::transform([](const auto &field) {
          return std::format("omni::data_member_meta_t<typename fields::{}_t>",
            field.declaration.name);
        }) //
      | std_c::views::join_with(",\n      "sv) //
      | util::format_range,

    methods,

    d.public_methods //
      | std::views::transform([](const auto &function) {
          return std::format("omni::function_meta_t<typename methods::{}>",
            function.generated_name);
        })
      | std_c::views::join_with(",\n      "sv) //
      | util::format_range,

    d.has_bases,
    d.is_aggregatable,
    meta::record_kind::is_union == d.type,
    d.template_info.has_value());
}

std::string aggregate_into_body(const meta::record_data &d) {
  // filter_view caches its first matching iterator, so iteration is non-const.
  auto fields = d.public_fields //
    | std::views::filter([](const auto &field) { return !field.is_static; });

  const auto get_field = [](const meta::field_data &field) {
    return std::format(
      "omni::refl::get<typename omni::detail::_meta<T>::fields::{0}_t>(fields)",
      field.declaration.name);
  };

  const std::string designated_fields = fields //
    | std::views::transform([&get_field](const meta::field_data &field) {
        return std::format(".{0} = {1}",
          field.declaration.name,
          get_field(field));
      }) //
    | std_c::views::join_with(",\n      "sv) //
    | std::ranges::to<std::string>();

  const std::string positional_fields = fields //
    | std::views::transform(get_field) //
    | std_c::views::join_with(",\n      "sv) //
    | std::ranges::to<std::string>();

  return std::format(
    "\n"
    "\n  template <typename Fields>"
    "\n  static T from(Fields &&{3}) {{"
    "\n#if defined(__cpp_designated_initializers) \\"
    "\n  && 201707L <= __cpp_designated_initializers"
    "\n    return T{{{0}{1}}};"
    "\n#else"
    "\n    return T{{{0}{2}}};"
    "\n#endif"
    "\n  }}"
    "\n}};",

    // 0
    fields.empty() ? "" : "\n      ",

    // 1
    fields.empty() ? "" : designated_fields + "\n    ",

    // 2
    fields.empty() ? "" : positional_fields + "\n    ",

    // 3
    fields.empty() ? "" : "fields");
}

} // namespace render::impl

template <typename S>
std::string render_reflectable_head(const S &r) {
  using rc = render::reflection_context;
  const auto &type_name = r.type.definition.type_name;

  return std::visit(
    [&](const meta::reflectable_data auto &d) {
      if constexpr (std::same_as<rc::forward_declarable, S>)
        return render::impl::reflectable_head(type_name, r.type.annotation, d);
      else {
        static_assert(std::same_as<rc::nested_type, S>);
        return render::impl::inner_reflectable_head(type_name,
          r.type.public_access_path,
          r.type.annotation,
          d);
      }
    },
    r.type.data);
}

// FIXME: [high] Shared primary-template metadata freezes the first
// specialization's dependent bases and promoted using-declaration properties.
// Member names, data/function categories, types, and traits can differ across
// specializations, producing incorrect metadata or ill-formed accessors.
// Consider comparing accessible base members across encountered
// specializations: a data/function category mismatch could be an error; other
// differences could warn. Detection is deferred because its implementation
// effort is not currently justified.
std::string render_public_bases(
  const std::map<meta::type_id, meta::nm_qual_type> &type_name_by_id,
  const meta::record_data &r) {
  const auto fetch = [&type_name_by_id](
                       const meta::type_id &id) -> const meta::nm_qual_type & {
    return type_name_by_id.at(id);
  };

  const auto format = //
    [](const meta::nm_qual_type &t) {
      if (t.enclosing_records.empty())
        return meta::format(t);
      return render::impl::qualified_inner_type_from_fwd_root(t, "T");
    };

  return std::format("\n  using public_bases_t = std::tuple<{}>;",
    r.public_bases //
      | std::views::transform(&meta::reflectable_reference::id)
      | std::views::transform(fetch) //
      | std::views::transform(format) //
      | std_c::views::join_with(",\n    "sv) //
      | util::format_range);
}

std::string render_reflectable_body(
  const std::map<meta::type_id, meta::nm_qual_type> &type_name_by_id,
  const meta::reflectable &r) {
  return std::visit(
    [&type_name_by_id]<meta::reflectable_data Data>(const Data &d) {
      if constexpr (std::same_as<meta::enum_data, Data>)
        return render::impl::reflectable_body(d);
      else {
        static_assert(std::same_as<meta::record_data, Data>);
        return std::format(
          "{}"
          "\n{}",
          render_public_bases(type_name_by_id, d),
          render::impl::reflectable_body(d));
      }
    },
    r.data);
}

template <typename T>
std::string render_reflectable(
  const std::map<meta::type_id, meta::nm_qual_type> &type_name_by_id,
  const T &d) {
  return std::format(
    "{}"
    "\n{}",
    render_reflectable_head(d),
    render_reflectable_body(type_name_by_id, d.type));
}

template <typename S>
std::string render_aggregate_into(const S &r) {
  using rc = render::reflection_context;
  const auto *record = std::get_if<meta::record_data>(&r.type.data);
  if (!record || !record->is_aggregatable)
    return {};

  const std::string head = std::invoke([&] {
    if constexpr (std::same_as<rc::forward_declarable, S>) {
      return render::impl::aggregate_into_head(r.type.definition.type_name,
        *record);
    } else {
      static_assert(std::same_as<rc::nested_type, S>);
      return render::impl::inner_aggregate_into_head(
        r.type.definition.type_name,
        r.type.public_access_path);
    }
  });

  return head + render::impl::aggregate_into_body(*record);
}

auto render::generate_reflection(reflection_context ctx, std::ofstream file)
  -> std::expected<reflection_context, std::string> {
  const bool has_enums = std::invoke(
    [](const auto &...rs) {
      return (std::ranges::any_of(rs, [](const auto &r) {
        return std::holds_alternative<meta::enum_data>(r.type.data);
      }) || ...);
    },
    ctx.fwd_declarables,
    ctx.nested);

  const std::vector required_includes = //
    std::to_array<std::string_view>({
      "omnirefl/reflected_scope.hpp",
      has_enums ? "array" : "",
      has_enums ? "omnirefl/compat/pair.hpp" : "",
    }) //
    | std::views::filter([](std::string_view s) { return !s.empty(); })
    | std::ranges::to<std::vector>();

  for (std::string_view message : ctx.skip_request_messages)
    std::format_to(std::ostreambuf_iterator<char>(file), "// {}\n", message);

  std::format_to(std::ostreambuf_iterator<char>(file),
    "// This file was generated by the omnirefl tool on {0:%F %T}."
    "\n// Do not modify the contents of this file."
    "\n"
    "\n#define OMNI_INCLUDED_GENERATED_REFLECTION_HEADER" //< must come before
                                                          // omni headers
    "\n"
    "\n// _wrt means \"with respect to\"."
    "\n// _wrt<U, T>::type == U, but the selected type syntactically depends on T."
    "\n// Generated reflection uses it to name nested types through a forward-declared"
    "\n// root while delaying nested-name lookup until SFINAE substitution. Without"
    "\n// the dependent wrapper, some compilers perform early non-SFINAE lookup for"
    "\n// `U::...` and reject the generated header while U is still incomplete."
    "\ntemplate <typename U, typename>"
    "\nstruct _wrt {{ using type = U; }};"
    "\n"
    "\n{1}"
    "\n"
    "\n#if defined(__GNUC__) && !defined(__clang__) && 16 <= __GNUC__"
    "\n// GCC 16 diagnoses the intentional incomplete-type SFINAE used to"
    "\n// discover nested reflected types. Existing nested metadata tests validate"
    "\n// specialization selection; keep this workaround monitored."
    "\n#  pragma GCC diagnostic push"
    "\n#  pragma GCC diagnostic ignored \"-Wsfinae-incomplete\""
    "\n#endif"
    "\n"
    "\n// -- forward declarable reflected types --------"
    "\n{2}"
    "\n"
    "\n// -- enclosing root forward declarations --------"
    "\n{3}"
    "\n"
    "\n// -- enclosing root type accessors --------"
    "\n{4}"
    "\n"
    "\nnamespace omni {{"
    "\nnamespace detail {{"
    "\nnamespace {{"
    "\n"
    "\n// -- reflected types --------"
    "\n{5}"
    "\n"
    "\n// -- reflected inner types --------"
    "\n{6}"
    "\n"
    "\n}} // namespace"
    "\n}} // namespace detail"
    "\n}} // namespace omni"
    "\n"
    "\nnamespace omni {{"
    "\nnamespace refl {{"
    "\nnamespace detail {{"
    "\n"
    "\n// -- generated aggregate initializers --------"
    "\n{7}"
    "\n"
    "\n{8}"
    "\n"
    "\n}} // namespace detail"
    "\n}} // namespace refl"
    "\n}} // namespace omni"
    "\n"
    "\ntemplate <typename T, typename>"
    "\nstruct omni::is_reflected : std::false_type {{}};"
    "\n"
    "\ntemplate <typename T>"
    "\nstruct omni::is_reflected<"
    "\n    T,"
    "\n    omni::compat::void_t<typename omni::detail::_reflected<"
    "omni::compat::decay_t<T>>::type>"
    "\n> : std::true_type {{}};"
    "\n"
    "\n#if defined(__GNUC__) && !defined(__clang__) && 16 <= __GNUC__"
    "\n#  pragma GCC diagnostic pop"
    "\n#endif"
    "\n"
    "\n",

    // 0:
    std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()),

    // 1:
    required_includes //
      | std::views::transform(
        [](std::string_view s) { return std::format("#include <{}>", s); })
      | std_c::views::join_with("\n"sv) //
      | util::format_range,

    // 2:
    ctx.fwd_declarables //
      | std::views::transform(&reflection_context::forward_declarable::type)
      | std::views::transform(render::impl::forward_declaration) //
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 3:
    ctx.enclosing_roots //
      | std::views::transform(
        render::impl::forward_declaration_for_enclosing_root) //
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 4:
    ctx.enclosing_roots //
      | std::views::transform(
        render::impl::declaration_for_enclosing_root_as_dependent) //
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 5:
    ctx.fwd_declarables //
      | std::views::transform(std::bind_front(
        render_reflectable<render::reflection_context::forward_declarable>,
        std::cref(ctx.type_name_by_id)))
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 6:
    ctx.nested //
      | std::views::transform(std::bind_front(
        render_reflectable<render::reflection_context::nested_type>,
        std::cref(ctx.type_name_by_id)))
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 7:
    ctx.fwd_declarables //
      | std::views::transform(
        render_aggregate_into<reflection_context::forward_declarable>) //
      | std::views::filter([](std::string_view s) { return !s.empty(); }) //
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range,

    // 8:
    ctx.nested //
      | std::views::transform(
        render_aggregate_into<reflection_context::nested_type>) //
      | std::views::filter([](std::string_view s) { return !s.empty(); }) //
      | std_c::views::join_with("\n\n"sv) //
      | util::format_range);

  // todo: check if file has errors

  return ctx;
}

} // namespace
