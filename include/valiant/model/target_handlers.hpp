#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/project_types.hpp"
#include "valiant/model/script_evaluator.hpp"

#include <cctype>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace valiant::model {

/// @brief Command handlers for project metadata, targets, variables, and strings.
/// @satisfies REQ-VL-012
struct TargetCommandHandlers {
    /// @brief Return true when `name` matches a reserved `Makefile` lifecycle target.
    /// @param name Candidate target name.
    /// @return `true` for reserved lifecycle names.
    /// @satisfies REQ-VL-008
    static bool is_reserved_target_name(std::string_view name) noexcept
    {
        return (name == "all") || (name == "clean") || (name == "test") || (name == "install") || (name == "uninstall")
            || (name == "build") || (name == "help");
    }

    /// @brief Return true when `name` is syntactically safe and not reserved.
    /// @param name Candidate target name.
    /// @return `true` for valid target names.
    /// @satisfies REQ-VL-008
    static bool is_valid_target_name(std::string_view name) noexcept
    {
        if (name.empty() || is_reserved_target_name(name)) {
            return false;
        }
        const unsigned char first = static_cast<unsigned char>(name.front());
        if ((std::isalnum(first) == 0) && (name.front() != '_')) {
            return false;
        }
        for (const char c : name) {
            const unsigned char uc = static_cast<unsigned char>(c);
            if ((std::isalnum(uc) == 0) && (std::string_view("_.-+").find(c) == std::string_view::npos)) {
                return false;
            }
        }
        return true;
    }

    /// @brief Return whether a file path is a header dependency rather than a source.
    /// @param path File path string to inspect.
    /// @return `true` for common `C` and `C++` header extensions.
    /// @satisfies REQ-VL-026
    static bool is_header_file(std::string_view path)
    {
        const std::string ext = std::filesystem::path(path).extension().string();
        return (ext == ".h") || (ext == ".hpp") || (ext == ".hh") || (ext == ".hxx") || (ext == ".inl");
    }

    /// @brief Resolve a source or include path relative to the root project directory.
    /// @param raw Raw path string from the current directory scope.
    /// @param state Active variable scope store.
    /// @param abs_src Absolute root project source directory.
    /// @return Root-relative path when inside `abs_src`, else normalised path.
    /// @satisfies REQ-VL-026
    static std::string resolve_source_path(
        std::string_view raw, const ScriptState& state, const std::filesystem::path& abs_src)
    {
        std::filesystem::path p(raw);
        if (p.is_relative()) {
            const std::filesystem::path cur_src = state.get("CMAKE_CURRENT_SOURCE_DIR").value_or(".");
            p                                   = (cur_src / p).lexically_normal();
        } else {
            p = p.lexically_normal();
        }
        const std::optional<std::string> bin_opt = state.get("CMAKE_BINARY_DIR");
        if (bin_opt.has_value()) {
            const std::filesystem::path abs_bin(*bin_opt);
            if (abs_bin != abs_src) {
                const std::filesystem::path rel_bin = p.lexically_relative(abs_bin);
                if (!rel_bin.empty() && !rel_bin.generic_string().starts_with("..")) {
                    return p.generic_string();
                }
            }
        }
        const std::filesystem::path rel = p.lexically_relative(abs_src);
        if (!rel.empty() && !rel.generic_string().starts_with("..")) {
            return rel.generic_string();
        }
        return p.generic_string();
    }

    /// @brief Unwrap `$<BUILD_INTERFACE:...>` and omit `$<INSTALL_INTERFACE:...>`.
    /// @param raw Raw include directory entry.
    /// @return Unwrapped path, or `std::nullopt` for install-only expressions.
    /// @satisfies REQ-VL-026
    static std::optional<std::string> strip_interface_genex(std::string_view raw)
    {
        constexpr std::string_view kBuildPrefix   = "$<BUILD_INTERFACE:";
        constexpr std::string_view kInstallPrefix = "$<INSTALL_INTERFACE:";
        if (raw.starts_with(kInstallPrefix) && raw.ends_with(">")) {
            return std::nullopt;
        }
        if (raw.starts_with(kBuildPrefix) && raw.ends_with(">")) {
            return std::string(raw.substr(kBuildPrefix.size(), raw.size() - kBuildPrefix.size() - 1));
        }
        return std::string(raw);
    }

    /// @brief Interpret `cmake_minimum_required` and record version metadata.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_cmake_minimum_required(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
    {
        if ((args.size() < 2) || (args[0].text != "VERSION")) {
            throw_model_error(loc, "cmake_minimum_required requires VERSION <ver>");
        }
        if ((args.size() > 3) || ((args.size() == 3) && (args[2].text != "FATAL_ERROR"))) {
            throw_model_error(args[2].loc, "unexpected argument '" + args[2].text + "' in cmake_minimum_required");
        }
        project.minimum_required_version = args[1].text;
    }

    /// @brief Parse one `LANGUAGES` token into an `EnabledLanguage` value.
    /// @param tok Language keyword string.
    /// @param loc Token source location for diagnostics.
    /// @return Parsed language, or `std::nullopt` for `NONE`.
    /// @satisfies REQ-VL-012
    static std::optional<EnabledLanguage> parse_project_language(const std::string& tok, const ast::SourceLocation& loc)
    {
        if (tok == "C") {
            return EnabledLanguage::C;
        }
        if (tok == "CXX") {
            return EnabledLanguage::CXX;
        }
        if (tok == "ASM") {
            return EnabledLanguage::ASM;
        }
        if (tok == "NONE") {
            return std::nullopt;
        }
        throw_model_error(loc, "unsupported language '" + tok + "'");
    }

    /// @brief Interpret `project` and record name, version, and languages.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @satisfies REQ-VL-012
    static void handle_project(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state,
        Project& project, std::size_t subdir_depth)
    {
        if (args.empty()) {
            throw_model_error(loc, "project requires a project name");
        }
        state.set("PROJECT_NAME", args[0].text);
        if (subdir_depth == 0) {
            project.name = args[0].text;
        }
        bool reading_langs = false;
        bool saw_languages = false;
        std::vector<EnabledLanguage> explicit_langs;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (tok == "VERSION") {
                reading_langs = false;
                if (++i >= args.size()) {
                    throw_model_error(args[i - 1].loc, "project VERSION requires a value");
                }
                if (subdir_depth == 0) {
                    project.version = args[i].text;
                }
            } else if (tok == "LANGUAGES") {
                reading_langs = true;
                saw_languages = true;
            } else if (reading_langs) {
                const std::optional<EnabledLanguage> lang = parse_project_language(tok, args[i].loc);
                if (lang.has_value()) {
                    explicit_langs.push_back(*lang);
                }
            } else {
                throw_model_error(args[i].loc, "unexpected project argument '" + tok + "'");
            }
        }
        if (saw_languages && (subdir_depth == 0)) {
            project.languages = std::move(explicit_langs);
        }
    }

    /// @brief Reject invalid or reserved target names with source location diagnostics.
    /// @param loc Source location of the target declaration.
    /// @param name Candidate target name.
    /// @satisfies REQ-VL-008
    static void validate_target_name(const ast::SourceLocation& loc, std::string_view name)
    {
        if (!is_valid_target_name(name)) {
            throw_model_error(loc, "invalid or reserved target name '" + std::string(name) + "'");
        }
    }

    /// @brief Register an executable `Target` from `add_executable`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param abs_src Absolute root project source directory.
    /// @satisfies REQ-VL-008
    static void handle_add_executable(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args,
        const ScriptState& state, Project& project, const std::filesystem::path& abs_src)
    {
        if (args.size() < 2) {
            throw_model_error(loc, "add_executable requires a target name and at least one source");
        }
        const std::string& name = args[0].text;
        validate_target_name(args[0].loc, name);
        if (project.has_any_target(name)) {
            throw_model_error(loc, "duplicate target name '" + name + "'");
        }
        Target target;
        target.name = name;
        target.type = TargetType::Executable;
        target.loc  = loc;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string resolved = resolve_source_path(args[i].text, state, abs_src);
            if (is_header_file(resolved)) {
                target.header_deps.push_back(resolved);
            } else {
                target.sources.push_back(resolved);
            }
        }
        if (target.sources.empty()) {
            throw_model_error(loc, "add_executable '" + name + "' requires at least one source file");
        }
        project.targets.push_back(std::move(target));
    }

    /// @brief Return whether `tok` is an unsupported `add_library` type keyword.
    /// @param tok Candidate library type token.
    /// @return `true` for `INTERFACE`, `OBJECT`, `MODULE`, or `ALIAS`.
    /// @satisfies REQ-VL-008
    static bool is_unsupported_library_type(std::string_view tok) noexcept
    {
        return (tok == "INTERFACE") || (tok == "OBJECT") || (tok == "MODULE") || (tok == "ALIAS");
    }

    /// @brief Register a static or shared library `Target` from `add_library`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param abs_src Absolute root project source directory.
    /// @satisfies REQ-VL-008
    static void handle_add_library(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args,
        const ScriptState& state, Project& project, const std::filesystem::path& abs_src)
    {
        if (args.size() < 2) {
            throw_model_error(loc, "add_library requires a target name and at least one source");
        }
        const std::string& name = args[0].text;
        validate_target_name(args[0].loc, name);
        if (project.has_any_target(name)) {
            throw_model_error(loc, "duplicate target name '" + name + "'");
        }

        Target target;
        target.name           = name;
        target.type           = TargetType::StaticLibrary;
        target.loc            = loc;
        std::size_t src_start = 1;
        if ((args[1].text == "STATIC") || (args[1].text == "SHARED")) {
            target.type = (args[1].text == "SHARED") ? TargetType::SharedLibrary : TargetType::StaticLibrary;
            src_start   = 2;
        } else if (is_unsupported_library_type(args[1].text)) {
            throw_model_error(args[1].loc, "unsupported library type '" + args[1].text + "'");
        } else {
            // Omit library type keyword to default to STATIC.
        }

        for (std::size_t i = src_start; i < args.size(); ++i) {
            const std::string resolved = resolve_source_path(args[i].text, state, abs_src);
            (is_header_file(resolved) ? target.header_deps : target.sources).push_back(resolved);
        }
        if (target.sources.empty()) {
            throw_model_error(loc, "add_library '" + name + "' requires at least one source file");
        }
        project.targets.push_back(std::move(target));
    }

    /// @brief Add link dependencies from `target_link_libraries`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-009
    static void handle_target_link_libraries(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
    {
        if (args.empty()) {
            throw_model_error(loc, "target_link_libraries requires a target name");
        }
        const std::string& target_name = args[0].text;
        Target* target                 = project.find_target(target_name);
        if (target == nullptr) {
            throw_model_error(args[0].loc, "unknown target '" + target_name + "' in target_link_libraries");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (tok == "PRIVATE") {
                scope = VisibilityScope::Private;
                continue;
            }
            if ((tok == "PUBLIC") || (tok == "INTERFACE")) {
                scope = VisibilityScope::Public;
                continue;
            }
            if ((tok.find("::") != std::string::npos) && (project.find_imported_target(tok) == nullptr)) {
                throw_model_error(args[i].loc, "unknown imported target '" + tok + "' in target_link_libraries");
            }
            target->links.push_back(tok);
            if (scope == VisibilityScope::Public) {
                target->public_links.push_back(tok);
            }
            project.dependency_edges.push_back(TargetDependencyEdge { target_name, tok, scope });
        }
    }

    /// @brief Add include directories from `target_include_directories`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param abs_src Absolute root project source directory.
    /// @satisfies REQ-VL-009
    static void handle_target_include_directories(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args,
        const ScriptState& state, Project& project, const std::filesystem::path& abs_src)
    {
        if (args.empty()) {
            throw_model_error(loc, "target_include_directories requires a target name");
        }
        const std::string& target_name = args[0].text;
        Target* target                 = project.find_target(target_name);
        if (target == nullptr) {
            throw_model_error(args[0].loc, "unknown target '" + target_name + "' in target_include_directories");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if ((tok == "SYSTEM") || (tok == "BEFORE") || (tok == "AFTER")) {
                continue;
            }
            if (tok == "PRIVATE") {
                scope = VisibilityScope::Private;
                continue;
            }
            if ((tok == "PUBLIC") || (tok == "INTERFACE")) {
                scope = VisibilityScope::Public;
                continue;
            }
            const std::optional<std::string> unwrapped = strip_interface_genex(tok);
            if (!unwrapped.has_value()) {
                continue;
            }
            const std::string resolved = resolve_source_path(*unwrapped, state, abs_src);
            target->include_dirs.push_back(resolved);
            if (scope == VisibilityScope::Public) {
                target->public_include_dirs.push_back(resolved);
            }
        }
    }

    /// @brief Record `C` or `C++` standard requirements from `target_compile_features`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-026
    static void handle_target_compile_features(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
    {
        if (args.empty()) {
            throw_model_error(loc, "target_compile_features requires a target name");
        }
        const std::string& target_name = args[0].text;
        if (project.find_target(target_name) == nullptr) {
            throw_model_error(args[0].loc, "unknown target '" + target_name + "' in target_compile_features");
        }
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if ((tok == "PRIVATE") || (tok == "PUBLIC") || (tok == "INTERFACE")) {
                continue;
            }
            if (tok.starts_with("cxx_std_") && project.cxx_standard.empty()) {
                project.cxx_standard = tok.substr(8);
            } else if (tok.starts_with("c_std_") && project.c_standard.empty()) {
                project.c_standard = tok.substr(6);
            } else {
                // Ignore unrelated or already-overridden compile features.
            }
        }
    }

    /// @brief Store per-source `COMPILE_OPTIONS` from `set_source_files_properties`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param abs_src Absolute root project source directory.
    /// @satisfies REQ-VL-026
    static void handle_set_source_files_properties(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args,
        const ScriptState& state, Project& project, const std::filesystem::path& abs_src)
    {
        std::vector<std::string> files;
        std::size_t prop_idx = args.size();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!args[i].was_quoted && (args[i].text == "PROPERTIES")) {
                prop_idx = i + 1;
                break;
            }
            files.push_back(resolve_source_path(args[i].text, state, abs_src));
        }
        if (files.empty() || (prop_idx >= args.size())) {
            throw_model_error(loc, "set_source_files_properties requires files and PROPERTIES pairs");
        }
        for (std::size_t i = prop_idx; i + 1 < args.size(); i += 2) {
            const std::string& key = args[i].text;
            const std::string& val = args[i + 1].text;
            if (key == "COMPILE_OPTIONS") {
                const std::vector<std::string> flags = ScriptState::split_list(val);
                for (const std::string& f : files) {
                    std::vector<std::string>& dst = project.source_compile_options[f];
                    dst.insert(dst.end(), flags.begin(), flags.end());
                }
            }
        }
    }

    /// @brief Declare a global build option when not already defined.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-026
    static void handle_option(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.size() < 2) {
            throw_model_error(loc, "option requires a variable name and help text");
        }
        if (!state.get(args[0].text).has_value()) {
            state.set_global(args[0].text, args.size() >= 3 ? args[2].text : "OFF");
        }
    }

    /// @brief Add compiler flags from `target_compile_options`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-024
    static void handle_target_compile_options(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
    {
        if (args.empty()) {
            throw_model_error(loc, "target_compile_options requires a target name");
        }
        const std::string& target_name = args[0].text;
        Target* target                 = project.find_target(target_name);
        if (target == nullptr) {
            throw_model_error(args[0].loc, "unknown target '" + target_name + "' in target_compile_options");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (tok == "BEFORE") {
                continue;
            }
            if (tok == "PRIVATE") {
                scope = VisibilityScope::Private;
                continue;
            }
            if ((tok == "PUBLIC") || (tok == "INTERFACE")) {
                scope = VisibilityScope::Public;
                continue;
            }
            target->compile_options.push_back(tok);
            if (scope == VisibilityScope::Public) {
                target->public_compile_options.push_back(tok);
            }
        }
    }

    /// @brief Copy language standard variable values into `Project` metadata.
    /// @param name Variable identifier.
    /// @param value Variable string value.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void sync_standard_variable(const std::string& name, const std::string& value, Project& project)
    {
        if (name == "CMAKE_CXX_STANDARD") {
            project.cxx_standard = value;
        } else if (name == "CMAKE_CXX_EXTENSIONS") {
            project.cxx_extensions = ScriptState::is_truthy(value);
        } else if (name == "CMAKE_C_STANDARD") {
            project.c_standard = value;
        } else {
            // Unrelated variables do not alter project language standards.
        }
    }

    /// @brief Interpret `set` and synchronise language standard metadata.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_set(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state, Project& project)
    {
        if (args.empty()) {
            throw_model_error(loc, "set requires a variable name");
        }
        const std::string& name = args[0].text;
        bool parent_scope       = false;
        std::size_t end         = args.size();
        if ((end > 1) && (args[end - 1].text == "PARENT_SCOPE")) {
            parent_scope = true;
            --end;
        }
        if (end <= 1) {
            state.unset(name, parent_scope);
            return;
        }
        std::vector<std::string> vals;
        vals.reserve(end - 1);
        for (std::size_t i = 1; i < end; ++i) {
            vals.push_back(args[i].text);
        }
        const std::string joined = ScriptState::join_list(vals);
        state.set(name, joined, parent_scope);
        sync_standard_variable(name, joined, project);
    }

    /// @brief Interpret `list(APPEND|REMOVE_ITEM ...)` operations.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_list(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.size() < 2) {
            throw_model_error(loc, "list requires a subcommand and variable name");
        }
        const std::string& sub = args[0].text;
        const std::string& var = args[1].text;
        std::vector<std::string> items;
        for (std::size_t i = 2; i < args.size(); ++i) {
            items.push_back(args[i].text);
        }
        if (sub == "APPEND") {
            state.list_append(var, items);
        } else if (sub == "REMOVE_ITEM") {
            state.list_remove_item(var, items);
        } else {
            throw_model_error(args[0].loc, "unsupported list subcommand '" + sub + "'");
        }
    }

    /// @brief Interpret `string(...)` manipulation commands.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-025
    static void handle_string(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        state.eval_string_op(args, loc);
    }

    /// @brief Interpret `math(EXPR <var> <expression>)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-025
    static void handle_math(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if ((args.size() < 3) || (args[0].text != "EXPR")) {
            throw_model_error(loc, "math requires EXPR <var> <expression>");
        }
        const std::int64_t val = ScriptState::eval_math_expr(args[2].text, args[2].loc);
        state.set(args[1].text, std::to_string(val));
    }

    /// @brief Interpret `message([mode] ...)` diagnostics and fatal errors.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @satisfies REQ-VL-025
    static void handle_message(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args)
    {
        if (args.empty()) {
            return;
        }
        std::size_t idx         = 0;
        bool fatal              = false;
        const std::string& mode = args[0].text;
        if ((mode == "FATAL_ERROR") || (mode == "SEND_ERROR")) {
            fatal = true;
            idx   = 1;
        } else if ((mode == "STATUS") || (mode == "WARNING") || (mode == "AUTHOR_WARNING") || (mode == "NOTICE")) {
            idx = 1;
        } else {
            // Treat unrecognised leading token as message text.
        }
        std::string text;
        for (std::size_t i = idx; i < args.size(); ++i) {
            text.append(args[i].text);
        }
        if (fatal) {
            throw_model_error(loc, text);
        }
        std::cerr << text << "\n";
    }

    /// @brief Interpret `get_filename_component`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_get_filename_component(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.size() < 3) {
            throw_model_error(loc, "get_filename_component requires <var> <file> <mode>");
        }
        state.set(args[0].text, ScriptState::get_filename_component(args[1].text, args[2].text, args[2].loc));
    }

    /// @brief Interpret `cmake_parse_arguments`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_cmake_parse_arguments(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.size() < 4) {
            throw_model_error(loc, "cmake_parse_arguments requires prefix, options, one-value, and multi-value lists");
        }
        std::vector<std::string> tail;
        for (std::size_t i = 4; i < args.size(); ++i) {
            tail.push_back(args[i].text);
        }
        state.parse_arguments(args[0].text, args[1].text, args[2].text, args[3].text, tail);
    }
};

} // namespace valiant::model
