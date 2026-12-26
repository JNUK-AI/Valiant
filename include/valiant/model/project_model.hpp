#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/host_discovery.hpp"
#include "valiant/model/host_handlers.hpp"
#include "valiant/model/project_types.hpp"
#include "valiant/model/script_evaluator.hpp"
#include "valiant/model/target_handlers.hpp"
#include "valiant/parser/parser.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace valiant::model {

/// @brief Phase 2 command interpreter, target registry, and `DAG` validator.
/// @satisfies REQ-VL-012
class ProjectModelBuilder {
public:
    /// @brief Construct a `ProjectModelBuilder` rooted at `project_root`.
    /// @param project_root Root directory for relative source path checks.
    /// @param generated_sources Optional set of generated source paths.
    /// @param build_dir Optional build output directory (defaults to `project_root`).
    /// @param cmake_command Executable path bound to `CMAKE_COMMAND`.
    /// @satisfies REQ-VL-010
    explicit ProjectModelBuilder(std::filesystem::path project_root = ".",
        std::unordered_set<std::string> generated_sources = { }, std::filesystem::path build_dir = { },
        std::string cmake_command = "valiant")
        : project_root_(std::move(project_root))
        , build_dir_(build_dir.empty() ? project_root_ : std::move(build_dir))
        , generated_sources_(std::move(generated_sources))
        , cmake_command_(std::move(cmake_command))
    {
    }

    /// @brief Interpret a parsed `File` `AST` into a validated `Project` model.
    /// @param file Parsed Phase 1 `File` `AST` node.
    /// @param defines Initial command-line `-D` variable definitions.
    /// @return Validated `Project` model.
    /// @satisfies REQ-VL-012
    Project build(const ast::File& file, const std::vector<std::pair<std::string, std::string>>& defines = { }) const
    {
        Project project;
        project.loc = file.loc;

        ScriptState state;
        const std::filesystem::path abs_src   = std::filesystem::weakly_canonical(project_root_);
        const std::filesystem::path abs_build = std::filesystem::weakly_canonical(build_dir_);
        const std::filesystem::path list_file = std::filesystem::weakly_canonical(
            file.loc.file.empty() ? (project_root_ / "CMakeLists.txt") : std::filesystem::path(file.loc.file));
        state.set("CMAKE_SOURCE_DIR", abs_src.generic_string());
        state.set("PROJECT_SOURCE_DIR", abs_src.generic_string());
        state.set("CMAKE_CURRENT_SOURCE_DIR", abs_src.generic_string());
        state.set("CMAKE_BINARY_DIR", abs_build.generic_string());
        state.set("PROJECT_BINARY_DIR", abs_build.generic_string());
        state.set("CMAKE_CURRENT_BINARY_DIR", abs_build.generic_string());
        state.set("CMAKE_CURRENT_LIST_FILE", list_file.generic_string());
        state.set("CMAKE_CURRENT_LIST_DIR", abs_src.generic_string());
        state.set("CMAKE_COMMAND", cmake_command_);
        state.set("CMAKE_SYSTEM_PROCESSOR", HostDiscovery::system_processor());
        state.set("CMAKE_DL_LIBS", "dl");
        for (const std::pair<std::string, std::string>& kv : defines) {
            state.set_global(kv.first, kv.second);
            TargetCommandHandlers::sync_standard_variable(kv.first, kv.second, project);
        }

        std::unordered_map<std::string, FunctionDef> functions;
        std::unordered_set<std::string> custom_outputs;
        std::unordered_set<std::string> test_names;
        std::unordered_set<std::string> dynamic_generated = generated_sources_;
        EvalContext ctx { state, functions, project, custom_outputs, test_names, dynamic_generated, abs_src, 0, 0, 0 };

        execute_commands(file.commands, 0, file.commands.size(), ctx);

        verify_sources(project, dynamic_generated);
        HostCommandHandlers::validate_acyclic_graph(project);
        return project;
    }

    /// @brief Execute a standalone `CMake` script file in `-P` mode.
    /// @param file Parsed script `File` `AST` node.
    /// @param defines Initial command-line `-D` variable definitions.
    /// @satisfies REQ-VL-025
    void run_script(const ast::File& file, const std::vector<std::pair<std::string, std::string>>& defines = { }) const
    {
        Project project;
        project.loc = file.loc;
        ScriptState state;
        const std::filesystem::path list_file = std::filesystem::weakly_canonical(
            file.loc.file.empty() ? std::filesystem::path("script.cmake") : std::filesystem::path(file.loc.file));
        const std::filesystem::path list_dir
            = list_file.parent_path().empty() ? std::filesystem::path(".") : list_file.parent_path();
        state.set("CMAKE_SOURCE_DIR", list_dir.generic_string());
        state.set("CMAKE_BINARY_DIR", std::filesystem::current_path().generic_string());
        state.set("CMAKE_CURRENT_SOURCE_DIR", list_dir.generic_string());
        state.set("CMAKE_CURRENT_BINARY_DIR", std::filesystem::current_path().generic_string());
        state.set("CMAKE_CURRENT_LIST_FILE", list_file.generic_string());
        state.set("CMAKE_CURRENT_LIST_DIR", list_dir.generic_string());
        state.set("CMAKE_COMMAND", cmake_command_);
        state.set("CMAKE_SYSTEM_PROCESSOR", HostDiscovery::system_processor());
        state.set("CMAKE_DL_LIBS", "dl");
        for (const std::pair<std::string, std::string>& kv : defines) {
            state.set_global(kv.first, kv.second);
        }

        std::unordered_map<std::string, FunctionDef> functions;
        std::unordered_set<std::string> custom_outputs;
        std::unordered_set<std::string> test_names;
        std::unordered_set<std::string> dynamic_generated = generated_sources_;
        EvalContext ctx { state, functions, project, custom_outputs, test_names, dynamic_generated, list_dir, 0, 0, 0 };
        execute_commands(file.commands, 0, file.commands.size(), ctx);
    }

    /// @brief Return true when `name` is a reserved `Makefile` lifecycle target name.
    /// @param name Candidate target name.
    /// @return `true` for reserved lifecycle names.
    /// @satisfies REQ-VL-008
    static bool is_reserved_target_name(std::string_view name) noexcept
    {
        return TargetCommandHandlers::is_reserved_target_name(name);
    }

    /// @brief Return true when `name` is syntactically safe and not reserved.
    /// @param name Candidate target name.
    /// @return `true` for valid target names.
    /// @satisfies REQ-VL-008
    static bool is_valid_target_name(std::string_view name) noexcept
    {
        return TargetCommandHandlers::is_valid_target_name(name);
    }

private:
    /// @brief Execute a slice of `AST` commands with scoping and depth guards.
    /// @param cmds Command vector.
    /// @param start Inclusive start index.
    /// @param end Exclusive end index.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-019
    static void execute_commands(
        const std::vector<ast::Command>& cmds, std::size_t start, std::size_t end, EvalContext& ctx)
    {
        for (std::size_t i = start; i < end; ++i) {
            const ast::Command& cmd = cmds[i];
            const std::string lower = ScriptState::to_lower(cmd.name);

            if (lower == "function") {
                i = handle_function(cmds, i, ctx.state, ctx.functions);
                continue;
            }
            if (lower == "foreach") {
                i = handle_foreach(cmds, i, ctx);
                continue;
            }
            if (lower == "if") {
                i = handle_if(cmds, i, ctx);
                continue;
            }
            if (is_block_terminator(lower)) {
                throw_model_error(cmd.loc, "unmatched '" + cmd.name + "'");
            }
            const std::vector<ExpandedArg> args = ctx.state.expand_args(cmd.args);
            dispatch_command(cmd, lower, args, ctx);
        }
    }

    /// @brief Return whether `lower` is a block-closing keyword without an opener.
    /// @param lower Lowercase command name.
    /// @return `true` for unmatched closing keywords.
    /// @satisfies REQ-VL-019
    static bool is_block_terminator(std::string_view lower) noexcept
    {
        return (lower == "endfunction") || (lower == "endforeach") || (lower == "elseif") || (lower == "else")
            || (lower == "endif");
    }

    /// @brief Dispatch one expanded command invocation to its handler.
    /// @param cmd Source `Command` node.
    /// @param lower Lowercase command name.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-012
    static void dispatch_command(
        const ast::Command& cmd, const std::string& lower, const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (dispatch_project_and_target_command(cmd.loc, lower, args, ctx)) {
            return;
        }
        if (dispatch_script_command(cmd.loc, lower, args, ctx)) {
            return;
        }
        if (dispatch_host_and_test_command(cmd.loc, lower, args, ctx)) {
            return;
        }
        const std::unordered_map<std::string, FunctionDef>::const_iterator fn_it = ctx.functions.find(lower);
        if (fn_it != ctx.functions.end()) {
            invoke_function(cmd.loc, fn_it->second, args, ctx);
            return;
        }
        throw_model_error(cmd.loc, "unsupported command '" + cmd.name + "'");
    }

    /// @brief Try dispatching project metadata and build-target commands.
    /// @param loc Command source location.
    /// @param lower Lowercase command name.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @return `true` when the command was handled.
    /// @satisfies REQ-VL-012
    static bool dispatch_project_and_target_command(const ast::SourceLocation& loc, const std::string& lower,
        const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (lower == "cmake_minimum_required") {
            TargetCommandHandlers::handle_cmake_minimum_required(loc, args, ctx.project);
        } else if (lower == "project") {
            TargetCommandHandlers::handle_project(loc, args, ctx.state, ctx.project, ctx.subdir_depth);
        } else if (lower == "add_executable") {
            TargetCommandHandlers::handle_add_executable(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else if (lower == "add_library") {
            TargetCommandHandlers::handle_add_library(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else if (lower == "target_link_libraries") {
            TargetCommandHandlers::handle_target_link_libraries(loc, args, ctx.project);
        } else if (lower == "target_include_directories") {
            TargetCommandHandlers::handle_target_include_directories(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else if (lower == "target_compile_options") {
            TargetCommandHandlers::handle_target_compile_options(loc, args, ctx.project);
        } else if (lower == "target_compile_features") {
            TargetCommandHandlers::handle_target_compile_features(loc, args, ctx.project);
        } else if (lower == "set_source_files_properties") {
            TargetCommandHandlers::handle_set_source_files_properties(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else {
            return false;
        }
        return true;
    }

    /// @brief Try dispatching variable, list, string, math, and script commands.
    /// @param loc Command source location.
    /// @param lower Lowercase command name.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @return `true` when the command was handled.
    /// @satisfies REQ-VL-012
    static bool dispatch_script_command(const ast::SourceLocation& loc, const std::string& lower,
        const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (lower == "option") {
            TargetCommandHandlers::handle_option(loc, args, ctx.state);
        } else if (lower == "set") {
            TargetCommandHandlers::handle_set(loc, args, ctx.state, ctx.project);
        } else if (lower == "list") {
            TargetCommandHandlers::handle_list(loc, args, ctx.state);
        } else if (lower == "string") {
            TargetCommandHandlers::handle_string(loc, args, ctx.state);
        } else if (lower == "math") {
            TargetCommandHandlers::handle_math(loc, args, ctx.state);
        } else if (lower == "message") {
            TargetCommandHandlers::handle_message(loc, args);
        } else if (lower == "get_filename_component") {
            TargetCommandHandlers::handle_get_filename_component(loc, args, ctx.state);
        } else if (lower == "cmake_parse_arguments") {
            TargetCommandHandlers::handle_cmake_parse_arguments(loc, args, ctx.state);
        } else if (lower == "include") {
            handle_include(loc, args, ctx);
        } else if (lower == "add_subdirectory") {
            handle_add_subdirectory(loc, args, ctx);
        } else {
            return false;
        }
        return true;
    }

    /// @brief Try dispatching custom rule, host discovery, and testing commands.
    /// @param loc Command source location.
    /// @param lower Lowercase command name.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @return `true` when the command was handled.
    /// @satisfies REQ-VL-021
    static bool dispatch_host_and_test_command(const ast::SourceLocation& loc, const std::string& lower,
        const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (lower == "add_custom_command") {
            HostCommandHandlers::handle_add_custom_command(loc, args, ctx);
        } else if (lower == "add_custom_target") {
            HostCommandHandlers::handle_add_custom_target(loc, args, ctx.project);
        } else if (lower == "find_package") {
            HostCommandHandlers::handle_find_package(loc, args, ctx.state, ctx.project);
        } else if (lower == "find_program") {
            HostCommandHandlers::handle_find_program(loc, args, ctx.state);
        } else if (lower == "configure_file") {
            HostCommandHandlers::handle_configure_file(loc, args, ctx.state);
        } else if (lower == "execute_process") {
            HostCommandHandlers::handle_execute_process(loc, args, ctx.state);
        } else if (lower == "file") {
            HostCommandHandlers::handle_file(loc, args, ctx.state);
        } else if (lower == "enable_testing") {
            HostCommandHandlers::handle_enable_testing(ctx.project);
        } else if (lower == "add_test") {
            HostCommandHandlers::handle_add_test(loc, args, ctx.project, ctx.test_names);
        } else {
            return false;
        }
        return true;
    }

    /// @brief Register a user-defined function and return its `endfunction` index.
    /// @param cmds Command vector.
    /// @param start Index of the `function` header command.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @return Index of the matching `endfunction` command.
    /// @satisfies REQ-VL-019
    static std::size_t handle_function(const std::vector<ast::Command>& cmds, std::size_t start,
        const ScriptState& state, std::unordered_map<std::string, FunctionDef>& functions)
    {
        const std::size_t end_idx           = ScriptState::find_matching_end(cmds, start, "function", "endfunction");
        const std::vector<ExpandedArg> args = state.expand_args(cmds[start].args);
        if (args.empty()) {
            throw_model_error(cmds[start].loc, "function requires a name");
        }
        FunctionDef def;
        def.name = ScriptState::to_lower(args[0].text);
        for (std::size_t i = 1; i < args.size(); ++i) {
            def.params.push_back(args[i].text);
        }
        def.body.assign(
            cmds.begin() + static_cast<std::ptrdiff_t>(start + 1), cmds.begin() + static_cast<std::ptrdiff_t>(end_idx));
        functions[def.name] = std::move(def);
        return end_idx;
    }

    /// @brief Invoke a user-defined function inside a fresh lexical scope.
    /// @param loc Call-site source location.
    /// @param def Function definition to run.
    /// @param args Expanded call arguments.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-019
    static void invoke_function(
        const ast::SourceLocation& loc, const FunctionDef& def, const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (ctx.call_depth + 1 > kMaxCallDepth) {
            throw_model_error(loc, "maximum function call depth exceeded for '" + def.name + "'");
        }
        ctx.state.push_scope();
        std::vector<std::string> argv;
        std::vector<std::string> argn;
        argv.reserve(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            argv.push_back(args[i].text);
            ctx.state.set("ARGV" + std::to_string(i), args[i].text);
            if (i < def.params.size()) {
                ctx.state.set(def.params[i], args[i].text);
            } else {
                argn.push_back(args[i].text);
            }
        }
        ctx.state.set("ARGC", std::to_string(args.size()));
        ctx.state.set("ARGV", ScriptState::join_list(argv));
        ctx.state.set("ARGN", ScriptState::join_list(argn));
        const std::optional<std::string> list_dir = ctx.state.get("CMAKE_CURRENT_LIST_DIR");
        if (list_dir.has_value()) {
            ctx.state.set("CMAKE_CURRENT_FUNCTION_LIST_DIR", *list_dir);
        }

        EvalContext child_ctx = ctx;
        ++child_ctx.call_depth;
        try {
            execute_commands(def.body, 0, def.body.size(), child_ctx);
        } catch (...) {
            ctx.state.pop_scope();
            throw;
        }
        ctx.state.pop_scope();
    }

    /// @brief Execute a `foreach` loop block and return its `endforeach` index.
    /// @param cmds Command vector.
    /// @param start Index of the `foreach` header command.
    /// @param ctx Shared evaluation context.
    /// @return Index of the matching `endforeach` command.
    /// @satisfies REQ-VL-019
    static std::size_t handle_foreach(const std::vector<ast::Command>& cmds, std::size_t start, EvalContext& ctx)
    {
        const std::size_t end_idx           = ScriptState::find_matching_end(cmds, start, "foreach", "endforeach");
        const std::vector<ExpandedArg> args = ctx.state.expand_args(cmds[start].args);
        if (args.empty()) {
            throw_model_error(cmds[start].loc, "foreach requires a loop variable");
        }
        const std::string& loop_var = args[0].text;
        std::vector<std::string> items;
        if ((args.size() >= 3) && (args[1].text == "IN") && (args[2].text == "LISTS")) {
            for (std::size_t i = 3; i < args.size(); ++i) {
                const std::optional<std::string> val = ctx.state.get(args[i].text);
                if (val.has_value()) {
                    for (std::string& entry : ScriptState::split_list(*val)) {
                        items.push_back(std::move(entry));
                    }
                }
            }
        } else {
            for (std::size_t i = 1; i < args.size(); ++i) {
                items.push_back(args[i].text);
            }
        }

        for (const std::string& item : items) {
            ctx.state.set(loop_var, item);
            execute_commands(cmds, start + 1, end_idx, ctx);
        }
        return end_idx;
    }

    /// @brief Execute an `if`/`elseif`/`else`/`endif` block and return its `endif` index.
    /// @param cmds Command vector.
    /// @param start Index of the `if` header command.
    /// @param ctx Shared evaluation context.
    /// @return Index of the matching `endif` command.
    /// @satisfies REQ-VL-019
    static std::size_t handle_if(const std::vector<ast::Command>& cmds, std::size_t start, EvalContext& ctx)
    {
        std::size_t end_idx                       = start;
        const std::vector<IfBranchRange> branches = ScriptState::split_if_branches(cmds, start, end_idx);

        for (const IfBranchRange& branch : branches) {
            bool take = true;
            if (branch.condition_index.has_value()) {
                const ast::Command& header = cmds[*branch.condition_index];
                const TargetExistsFn exists
                    = [&ctx](const std::string& name) { return ctx.project.has_any_target(name); };
                take = ctx.state.eval_if_condition(ctx.state.expand_args(header.args), exists, header.loc);
            }
            if (take) {
                execute_commands(cmds, branch.body_start, branch.body_end, ctx);
                break;
            }
        }
        return end_idx;
    }

    /// @brief Execute an already-resolved included script file and restore list variables.
    /// @param loc Command source location.
    /// @param target_path Canonical script file path.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-019
    static void execute_included_file(
        const ast::SourceLocation& loc, const std::filesystem::path& target_path, EvalContext& ctx)
    {
        const std::string inc_text = HostDiscovery::read_file(target_path, loc);
        parser::Parser inc_parser(inc_text, target_path.generic_string());
        const ast::File inc_ast = inc_parser.parse();

        const std::optional<std::string> prev_file = ctx.state.get("CMAKE_CURRENT_LIST_FILE");
        const std::optional<std::string> prev_dir  = ctx.state.get("CMAKE_CURRENT_LIST_DIR");
        ctx.state.set("CMAKE_CURRENT_LIST_FILE", target_path.generic_string());
        ctx.state.set("CMAKE_CURRENT_LIST_DIR", target_path.parent_path().generic_string());

        EvalContext child_ctx = ctx;
        ++child_ctx.include_depth;
        const auto restore_list_vars = [&]() {
            if (prev_file.has_value()) {
                ctx.state.set("CMAKE_CURRENT_LIST_FILE", *prev_file);
            }
            if (prev_dir.has_value()) {
                ctx.state.set("CMAKE_CURRENT_LIST_DIR", *prev_dir);
            }
        };
        try {
            execute_commands(inc_ast.commands, 0, inc_ast.commands.size(), child_ctx);
        } catch (...) {
            restore_list_vars();
            throw;
        }
        restore_list_vars();
    }

    /// @brief Parse and execute an included `CMake` script file or built-in module.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-019
    static void handle_include(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (args.empty()) {
            throw_model_error(loc, "include requires a script path");
        }
        if (ctx.include_depth + 1 > kMaxIncludeDepth) {
            throw_model_error(loc, "maximum include nesting depth exceeded");
        }
        const std::string& raw_path = args[0].text;
        if (raw_path == "CTest") {
            if (!ctx.state.get("BUILD_TESTING").has_value()) {
                ctx.state.set_global("BUILD_TESTING", "ON");
            }
            if (ScriptState::is_truthy(ctx.state.get("BUILD_TESTING").value_or("OFF"))) {
                HostCommandHandlers::handle_enable_testing(ctx.project);
            }
            return;
        }
        bool optional = false;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].text != "OPTIONAL") {
                throw_model_error(args[i].loc, "unsupported include option '" + args[i].text + "'");
            }
            optional = true;
        }
        std::filesystem::path target_path(raw_path);
        if (target_path.is_relative()) {
            target_path = std::filesystem::path(ctx.state.get("CMAKE_CURRENT_LIST_DIR").value_or(".")) / target_path;
        }
        target_path = std::filesystem::weakly_canonical(target_path);
        if (!std::filesystem::exists(target_path)) {
            if (optional) {
                return;
            }
            throw_model_error(loc, "included file not found: '" + target_path.string() + "'");
        }
        execute_included_file(loc, target_path, ctx);
    }

    /// @brief Resolve a possibly relative directory against `base` and canonicalise it.
    /// @param base Base directory path.
    /// @param raw Candidate relative or absolute directory string.
    /// @return Canonicalised directory path.
    /// @satisfies REQ-VL-026
    static std::filesystem::path resolve_dir_path(const std::filesystem::path& base, const std::string& raw)
    {
        std::filesystem::path p(raw);
        return std::filesystem::weakly_canonical(p.is_relative() ? (base / p) : p);
    }

    /// @brief Parse and evaluate a child `CMakeLists.txt` directory in a new scope.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-026
    static void handle_add_subdirectory(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        if (args.empty()) {
            throw_model_error(loc, "add_subdirectory requires a source directory");
        }
        if (ctx.subdir_depth + 1 > kMaxIncludeDepth) {
            throw_model_error(loc, "maximum subdirectory nesting depth exceeded");
        }
        const std::filesystem::path cur_src = ctx.state.get("CMAKE_CURRENT_SOURCE_DIR").value_or(".");
        const std::filesystem::path cur_bin = ctx.state.get("CMAKE_CURRENT_BINARY_DIR").value_or(".");
        const std::filesystem::path sub_src = resolve_dir_path(cur_src, args[0].text);
        const std::filesystem::path sub_bin = resolve_dir_path(cur_bin, args.size() >= 2 ? args[1].text : args[0].text);
        const std::filesystem::path file    = sub_src / "CMakeLists.txt";
        if (!std::filesystem::exists(file)) {
            throw_model_error(loc, "subdirectory CMakeLists.txt not found: '" + file.string() + "'");
        }
        const std::string sub_text = HostDiscovery::read_file(file, loc);
        parser::Parser sub_parser(sub_text, file.generic_string());
        const ast::File sub_ast = sub_parser.parse();

        ctx.state.push_scope();
        ctx.state.set("CMAKE_CURRENT_SOURCE_DIR", sub_src.generic_string());
        ctx.state.set("CMAKE_CURRENT_BINARY_DIR", sub_bin.generic_string());
        ctx.state.set("CMAKE_CURRENT_LIST_DIR", sub_src.generic_string());
        ctx.state.set("CMAKE_CURRENT_LIST_FILE", file.generic_string());
        EvalContext child_ctx = ctx;
        ++child_ctx.subdir_depth;
        try {
            execute_commands(sub_ast.commands, 0, sub_ast.commands.size(), child_ctx);
        } catch (...) {
            ctx.state.pop_scope();
            throw;
        }
        ctx.state.pop_scope();
    }

    /// @brief Verify that every declared target source file exists or is generated.
    /// @param project `Project` model to check.
    /// @param generated Set of generated source paths exempt from disk checks.
    /// @satisfies REQ-VL-010
    void verify_sources(const Project& project, const std::unordered_set<std::string>& generated) const
    {
        for (const Target& target : project.targets) {
            for (const std::string& src : target.sources) {
                if (generated.contains(src)) {
                    continue;
                }
                const std::filesystem::path src_path(src);
                const std::filesystem::path full_path = src_path.is_absolute() ? src_path : (project_root_ / src_path);
                if (!std::filesystem::exists(full_path)) {
                    throw_model_error(target.loc, "missing source file '" + src + "' for target '" + target.name + "'");
                }
            }
        }
    }

    /// @brief Root directory for relative source existence checks.
    /// @satisfies REQ-VL-010
    std::filesystem::path project_root_;
    /// @brief Build directory bound to `CMAKE_BINARY_DIR`.
    /// @satisfies REQ-VL-010
    std::filesystem::path build_dir_;
    /// @brief Set of generated source paths exempt from disk checks.
    /// @satisfies REQ-VL-010
    std::unordered_set<std::string> generated_sources_;
    /// @brief Executable path bound to `CMAKE_COMMAND`.
    /// @satisfies REQ-VL-012
    std::string cmake_command_;
};

} // namespace valiant::model
