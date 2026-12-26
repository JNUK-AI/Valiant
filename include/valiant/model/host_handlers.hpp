#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/host_discovery.hpp"
#include "valiant/model/project_types.hpp"
#include "valiant/model/script_evaluator.hpp"
#include "valiant/model/target_handlers.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace valiant::model {

/// @brief Command handlers for custom rules, host discovery, tests, and graph validation.
/// @satisfies REQ-VL-021
struct HostCommandHandlers {
    /// @brief Section discriminator for parsing custom command and target clauses.
    /// @satisfies REQ-VL-021
    enum class CustomSection : uint8_t {
        /// @brief No active clause.
        None,
        /// @brief Parsing `OUTPUT` paths.
        Output,
        /// @brief Parsing `COMMAND` tokens.
        Command,
        /// @brief Parsing `DEPENDS` paths.
        Depends,
        /// @brief Parsing `COMMENT` text.
        Comment,
        /// @brief Parsing `WORKING_DIRECTORY` path.
        WorkingDir,
    };

    /// @brief Match an unquoted custom rule keyword and advance the active section.
    /// @param arg Expanded argument token.
    /// @param allow_output True when `OUTPUT` and `APPEND` are valid keywords.
    /// @param section Active section updated on match.
    /// @return `true` when `arg` was consumed as a section keyword.
    /// @satisfies REQ-VL-021
    static bool try_switch_custom_section(const ExpandedArg& arg, bool allow_output, CustomSection& section) noexcept
    {
        if (arg.was_quoted) {
            return false;
        }
        const std::string& tok = arg.text;
        if (allow_output && (tok == "OUTPUT")) {
            section = CustomSection::Output;
            return true;
        }
        if (tok == "COMMAND") {
            section = CustomSection::Command;
            return true;
        }
        if (tok == "DEPENDS") {
            section = CustomSection::Depends;
            return true;
        }
        if (tok == "COMMENT") {
            section = CustomSection::Comment;
            return true;
        }
        if (tok == "WORKING_DIRECTORY") {
            section = CustomSection::WorkingDir;
            return true;
        }
        if ((tok == "VERBATIM") || (allow_output && (tok == "APPEND"))) {
            section = CustomSection::None;
            return true;
        }
        return false;
    }

    /// @brief Register unique outputs of a custom command as generated sources.
    /// @param loc Command source location.
    /// @param outputs Declared custom command output paths.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-021
    static void register_custom_outputs(
        const ast::SourceLocation& loc, const std::vector<std::string>& outputs, EvalContext& ctx)
    {
        for (const std::string& out : outputs) {
            if (!ctx.custom_outputs.insert(out).second) {
                throw_model_error(loc, "duplicate custom command output '" + out + "'");
            }
            ctx.dynamic_generated.insert(out);
            const std::filesystem::path op(out);
            if (op.is_absolute()) {
                const std::filesystem::path rel = op.lexically_relative(ctx.abs_src);
                if (!rel.empty() && !rel.generic_string().starts_with("..")) {
                    ctx.dynamic_generated.insert(rel.generic_string());
                }
            }
        }
    }

    /// @brief Target buffers populated when parsing a custom command or target.
    /// @satisfies REQ-VL-021
    struct CustomRuleMeta {
        /// @brief Reference to optional rule comment text.
        /// @satisfies REQ-VL-021
        std::string& comment;
        /// @brief Reference to optional working directory path.
        /// @satisfies REQ-VL-021
        std::string& working_directory;
    };

    /// @brief Append one value token into a custom command or target clause.
    /// @param arg Expanded argument token.
    /// @param section Active clause updated after single-value options.
    /// @param current_cmd Current command token buffer.
    /// @param depends Dependency list receiving `DEPENDS` entries.
    /// @param meta Comment and working directory references.
    /// @satisfies REQ-VL-021
    static void apply_custom_rule_value(const ExpandedArg& arg, CustomSection& section,
        std::vector<std::string>& current_cmd, std::vector<std::string>& depends, CustomRuleMeta meta)
    {
        if (section == CustomSection::Command) {
            current_cmd.push_back(arg.text);
        } else if (section == CustomSection::Depends) {
            depends.push_back(arg.text);
        } else if (section == CustomSection::Comment) {
            meta.comment = arg.text;
            section      = CustomSection::None;
        } else if (section == CustomSection::WorkingDir) {
            meta.working_directory = arg.text;
            section                = CustomSection::None;
        } else {
            throw_model_error(arg.loc, "unexpected argument '" + arg.text + "' in custom rule");
        }
    }

    /// @brief Interpret `add_custom_command(OUTPUT ... COMMAND ...)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param ctx Shared evaluation context.
    /// @satisfies REQ-VL-021
    static void handle_add_custom_command(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, EvalContext& ctx)
    {
        CustomCommand cc;
        cc.loc                = loc;
        CustomSection section = CustomSection::None;
        std::vector<std::string> current_cmd;
        const auto flush_cmd = [&]() {
            if (!current_cmd.empty()) {
                cc.commands.push_back(std::move(current_cmd));
                current_cmd.clear();
            }
        };

        for (const ExpandedArg& arg : args) {
            if (try_switch_custom_section(arg, true, section)) {
                flush_cmd();
            } else if (section == CustomSection::Output) {
                cc.outputs.push_back(arg.text);
            } else {
                apply_custom_rule_value(arg, section, current_cmd, cc.depends, { cc.comment, cc.working_directory });
            }
        }
        flush_cmd();
        if (cc.outputs.empty()) {
            throw_model_error(loc, "add_custom_command requires at least one OUTPUT");
        }
        if (cc.commands.empty()) {
            throw_model_error(loc, "add_custom_command requires at least one COMMAND");
        }
        register_custom_outputs(loc, cc.outputs, ctx);
        ctx.project.custom_commands.push_back(std::move(cc));
    }

    /// @brief Interpret `add_custom_target(<name> [ALL] ...)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-021
    static void handle_add_custom_target(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
    {
        if (args.empty()) {
            throw_model_error(loc, "add_custom_target requires a target name");
        }
        CustomTarget ct;
        ct.name = args[0].text;
        ct.loc  = loc;
        TargetCommandHandlers::validate_target_name(args[0].loc, ct.name);
        if (project.has_any_target(ct.name)) {
            throw_model_error(loc, "duplicate target name '" + ct.name + "'");
        }

        CustomSection section = CustomSection::None;
        std::vector<std::string> current_cmd;
        const auto flush_cmd = [&]() {
            if (!current_cmd.empty()) {
                ct.commands.push_back(std::move(current_cmd));
                current_cmd.clear();
            }
        };

        std::size_t idx = 1;
        if ((idx < args.size()) && !args[idx].was_quoted && (args[idx].text == "ALL")) {
            ct.all = true;
            ++idx;
        }
        for (; idx < args.size(); ++idx) {
            if (try_switch_custom_section(args[idx], false, section)) {
                flush_cmd();
            } else {
                apply_custom_rule_value(
                    args[idx], section, current_cmd, ct.depends, { ct.comment, ct.working_directory });
            }
        }
        flush_cmd();
        project.custom_targets.push_back(std::move(ct));
    }

    /// @brief Resolve `find_package(GTest)` and register imported targets.
    /// @param loc Command source location.
    /// @param required True when missing `GTest` throws an error.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_find_package_gtest(
        const ast::SourceLocation& loc, bool required, ScriptState& state, Project& project)
    {
        std::vector<std::string> inc_dirs;
        const bool found = HostDiscovery::find_gtest(inc_dirs);
        state.set("GTest_FOUND", found ? "TRUE" : "FALSE");
        state.set("GTEST_FOUND", found ? "TRUE" : "FALSE");
        if (!found) {
            if (required) {
                throw_model_error(loc, "required package 'GTest' not found");
            }
            return;
        }
        state.set("GTest_INCLUDE_DIRS", ScriptState::join_list(inc_dirs));
        if (project.find_imported_target("GTest::gtest") == nullptr) {
            project.imported_targets.push_back(ImportedTarget { "GTest::gtest", { "gtest", "pthread" }, inc_dirs });
            project.imported_targets.push_back(
                ImportedTarget { "GTest::gtest_main", { "gtest_main", "gtest", "pthread" }, inc_dirs });
            project.imported_targets.push_back(
                ImportedTarget { "GTest::gmock", { "gmock", "gtest", "pthread" }, inc_dirs });
            project.imported_targets.push_back(
                ImportedTarget { "GTest::gmock_main", { "gmock_main", "gmock", "gtest", "pthread" }, inc_dirs });
        }
    }

    /// @brief Interpret `find_package` for built-in verified host packages.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_find_package(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state, Project& project)
    {
        if (args.empty()) {
            throw_model_error(loc, "find_package requires a package name");
        }
        const std::string& pkg = args[0].text;
        bool required          = false;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].text == "REQUIRED") {
                required = true;
            }
        }
        if (pkg == "GTest") {
            handle_find_package_gtest(loc, required, state, project);
            return;
        }
        if (pkg == "Python3") {
            const std::optional<std::string> py = HostDiscovery::find_program({ "python3", "python" }, { });
            state.set("Python3_FOUND", py.has_value() ? "TRUE" : "FALSE");
            state.set("Python3_Interpreter_FOUND", py.has_value() ? "TRUE" : "FALSE");
            if (!py.has_value()) {
                if (required) {
                    throw_model_error(loc, "required package 'Python3' not found");
                }
                return;
            }
            state.set("Python3_EXECUTABLE", *py);
            return;
        }
        throw_model_error(loc, "unsupported package '" + pkg + "' in find_package");
    }

    /// @brief Interpret `find_program` using `POSIX` `PATH` and hint directories.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_find_program(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.size() < 2) {
            throw_model_error(loc, "find_program requires a variable name and executable name");
        }
        const std::string& var = args[0].text;
        std::vector<std::string> names;
        std::vector<std::string> hints;
        bool required      = false;
        bool reading_hints = false;

        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "NAMES") {
                    reading_hints = false;
                    continue;
                }
                if ((tok == "HINTS") || (tok == "PATHS")) {
                    reading_hints = true;
                    continue;
                }
                if (tok == "REQUIRED") {
                    required = true;
                    continue;
                }
            }
            (reading_hints ? hints : names).push_back(tok);
        }

        const std::optional<std::string> found = HostDiscovery::find_program(names, hints);
        if (!found.has_value()) {
            state.set(var, var + "-NOTFOUND");
            if (required) {
                throw_model_error(loc, "required program for '" + var + "' not found");
            }
            return;
        }
        state.set(var, *found);
    }

    /// @brief Interpret `configure_file(<input> <output> [@ONLY])`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_configure_file(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, const ScriptState& state)
    {
        if (args.size() < 2) {
            throw_model_error(loc, "configure_file requires input and output paths");
        }
        bool at_only = false;
        for (std::size_t i = 2; i < args.size(); ++i) {
            if (args[i].text == "@ONLY") {
                at_only = true;
            } else {
                throw_model_error(args[i].loc, "unsupported configure_file option '" + args[i].text + "'");
            }
        }

        std::filesystem::path in_path(args[0].text);
        if (in_path.is_relative()) {
            in_path = std::filesystem::path(state.get("CMAKE_CURRENT_SOURCE_DIR").value_or(".")) / in_path;
        }
        std::filesystem::path out_path(args[1].text);
        if (out_path.is_relative()) {
            out_path = std::filesystem::path(state.get("CMAKE_CURRENT_BINARY_DIR").value_or(".")) / out_path;
        }
        HostDiscovery::configure_file(in_path, out_path, state, at_only, loc);
    }

    /// @brief Parsed options for one `execute_process` invocation.
    /// @satisfies REQ-VL-012
    struct ExecuteProcessOptions {
        /// @brief Command argv vector.
        /// @satisfies REQ-VL-012
        std::vector<std::string> cmd;
        /// @brief Optional working directory override.
        /// @satisfies REQ-VL-012
        std::optional<std::filesystem::path> working_dir;
        /// @brief Optional variable receiving standard output.
        /// @satisfies REQ-VL-012
        std::string out_var;
        /// @brief Optional variable receiving standard error.
        /// @satisfies REQ-VL-012
        std::string err_var;
        /// @brief Optional variable receiving exit code.
        /// @satisfies REQ-VL-012
        std::string res_var;
        /// @brief Flag stripping trailing whitespace from standard output.
        /// @satisfies REQ-VL-012
        bool strip_out = false;
        /// @brief Flag stripping trailing whitespace from standard error.
        /// @satisfies REQ-VL-012
        bool strip_err = false;
    };

    /// @brief Parse keyword arguments for `execute_process`.
    /// @param args Expanded command arguments.
    /// @return Populated `ExecuteProcessOptions` record.
    /// @satisfies REQ-VL-012
    static ExecuteProcessOptions parse_execute_process_args(const std::vector<ExpandedArg>& args)
    {
        ExecuteProcessOptions opts;
        bool reading_cmd = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if ((!args[i].was_quoted) && (tok == "COMMAND")) {
                reading_cmd = true;
                continue;
            }
            if ((!args[i].was_quoted) && (tok == "OUTPUT_STRIP_TRAILING_WHITESPACE")) {
                reading_cmd    = false;
                opts.strip_out = true;
                continue;
            }
            if ((!args[i].was_quoted) && (tok == "ERROR_STRIP_TRAILING_WHITESPACE")) {
                reading_cmd    = false;
                opts.strip_err = true;
                continue;
            }
            if (!args[i].was_quoted && (i + 1 < args.size()) && apply_exec_value_option(tok, args[i + 1].text, opts)) {
                reading_cmd = false;
                ++i;
                continue;
            }
            if (!reading_cmd) {
                throw_model_error(args[i].loc, "unexpected argument '" + tok + "' in execute_process");
            }
            opts.cmd.push_back(tok);
        }
        return opts;
    }

    /// @brief Assign a single-value keyword option for `execute_process`.
    /// @param key Option keyword string.
    /// @param val Option argument value.
    /// @param opts Target options record.
    /// @return `true` when `key` matched a known single-value option.
    /// @satisfies REQ-VL-012
    static bool apply_exec_value_option(const std::string& key, const std::string& val, ExecuteProcessOptions& opts)
    {
        if (key == "WORKING_DIRECTORY") {
            opts.working_dir = val;
            return true;
        }
        if (key == "OUTPUT_VARIABLE") {
            opts.out_var = val;
            return true;
        }
        if (key == "ERROR_VARIABLE") {
            opts.err_var = val;
            return true;
        }
        if (key == "RESULT_VARIABLE") {
            opts.res_var = val;
            return true;
        }
        return false;
    }

    /// @brief Trim trailing ASCII whitespace from `text` in place.
    /// @param text String to trim.
    /// @satisfies REQ-VL-012
    static void strip_trailing_whitespace(std::string& text) noexcept
    {
        while (!text.empty() && (std::isspace(static_cast<unsigned char>(text.back())) != 0)) {
            text.pop_back();
        }
    }

    /// @brief Interpret `execute_process` via `POSIX` `fork` and `execvp`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_execute_process(
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        const ExecuteProcessOptions opts = parse_execute_process_args(args);
        const ProcessResult res          = HostDiscovery::execute_process(opts.cmd, opts.working_dir, loc);
        std::string stdout_val           = res.stdout_text;
        std::string stderr_val           = res.stderr_text;
        if (opts.strip_out) {
            strip_trailing_whitespace(stdout_val);
        }
        if (opts.strip_err) {
            strip_trailing_whitespace(stderr_val);
        }
        if (!opts.out_var.empty()) {
            state.set(opts.out_var, std::move(stdout_val));
        }
        if (!opts.err_var.empty()) {
            state.set(opts.err_var, std::move(stderr_val));
        }
        if (!opts.res_var.empty()) {
            state.set(opts.res_var, std::to_string(res.exit_code));
        } else if (res.exit_code != 0) {
            throw_model_error(loc, "execute_process failed with exit code " + std::to_string(res.exit_code));
        } else {
            // Non-zero exit codes are ignored only when captured in RESULT_VARIABLE.
        }
    }

    /// @brief Interpret `file(MAKE_DIRECTORY|READ|WRITE ...)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_file(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.empty()) {
            throw_model_error(loc, "file requires a subcommand");
        }
        const std::string& sub = args[0].text;
        if (sub == "MAKE_DIRECTORY") {
            std::vector<std::filesystem::path> dirs;
            for (std::size_t i = 1; i < args.size(); ++i) {
                dirs.emplace_back(args[i].text);
            }
            HostDiscovery::make_directories(dirs, loc);
            return;
        }
        if (sub == "READ") {
            if (args.size() < 3) {
                throw_model_error(loc, "file(READ) requires <filename> <variable>");
            }
            state.set(args[2].text, HostDiscovery::read_file(args[1].text, args[1].loc));
            return;
        }
        if (sub == "WRITE") {
            if (args.size() < 2) {
                throw_model_error(loc, "file(WRITE) requires <filename> [contents...]");
            }
            std::string content;
            for (std::size_t i = 2; i < args.size(); ++i) {
                content.append(args[i].text);
            }
            HostDiscovery::write_file(args[1].text, content, args[1].loc);
            return;
        }
        throw_model_error(args[0].loc, "unsupported file subcommand '" + sub + "'");
    }

    /// @brief Enable `test` target emission for the project.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-024
    static void handle_enable_testing(Project& project)
    {
        project.testing_enabled = true;
    }

    /// @brief Register a sequential test entry from `add_test`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @param test_names Seen test name set.
    /// @satisfies REQ-VL-024
    static void handle_add_test(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project,
        std::unordered_set<std::string>& test_names)
    {
        TestSpec spec;
        spec.loc         = loc;
        bool reading_cmd = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "COMMAND") {
                    reading_cmd = true;
                    continue;
                }
                if ((i + 1 < args.size()) && ((tok == "NAME") || (tok == "WORKING_DIRECTORY"))) {
                    reading_cmd                                          = false;
                    (tok == "NAME" ? spec.name : spec.working_directory) = args[++i].text;
                    continue;
                }
            }
            if (!reading_cmd) {
                throw_model_error(args[i].loc, "unexpected argument '" + tok + "' in add_test");
            }
            spec.command.push_back(tok);
        }
        if (spec.name.empty() || spec.command.empty()) {
            throw_model_error(loc, "add_test requires NAME and COMMAND");
        }
        if (!test_names.insert(spec.name).second) {
            throw_model_error(loc, "duplicate test name '" + spec.name + "'");
        }
        project.tests.push_back(std::move(spec));
    }

    /// @brief Build adjacency lists and in-degree counts for internal target links.
    /// @param project `Project` model to inspect.
    /// @param adj Output adjacency list indexed by target position.
    /// @param in_degree Output in-degree vector indexed by target position.
    /// @satisfies REQ-VL-011
    static void build_dependency_graph(
        const Project& project, std::vector<std::vector<std::size_t>>& adj, std::vector<std::size_t>& in_degree)
    {
        const std::size_t n = project.targets.size();
        std::unordered_map<std::string_view, std::size_t> name_to_idx;
        name_to_idx.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            name_to_idx[project.targets[i].name] = i;
        }
        for (std::size_t i = 0; i < n; ++i) {
            for (const std::string& link : project.targets[i].links) {
                const std::unordered_map<std::string_view, std::size_t>::const_iterator it = name_to_idx.find(link);
                if (it == name_to_idx.end()) {
                    continue;
                }
                const std::size_t dep_idx = it->second;
                if (dep_idx == i) {
                    throw_model_error(project.targets[i].loc,
                        "cyclic dependency on self for target '" + project.targets[i].name + "'");
                }
                adj[dep_idx].push_back(i);
                ++in_degree[i];
            }
        }
    }

    /// @brief Check target dependency graph acyclicity and assign topological ranks.
    /// @param project `Project` model to validate.
    /// @satisfies REQ-VL-011
    static void validate_acyclic_graph(Project& project)
    {
        const std::size_t n = project.targets.size();
        std::vector<std::vector<std::size_t>> adj(n);
        std::vector<std::size_t> in_degree(n, 0);
        build_dependency_graph(project, adj, in_degree);

        std::queue<std::size_t> ready;
        for (std::size_t i = 0; i < n; ++i) {
            if (in_degree[i] == 0) {
                ready.push(i);
            }
        }

        std::size_t visited = 0;
        while (!ready.empty()) {
            const std::size_t u = ready.front();
            ready.pop();
            project.targets[u].topo_order = visited++;
            for (const std::size_t v : adj[u]) {
                if (--in_degree[v] == 0) {
                    ready.push(v);
                }
            }
        }

        if (visited != n) {
            for (std::size_t i = 0; i < n; ++i) {
                if (in_degree[i] > 0) {
                    throw_model_error(
                        project.targets[i].loc, "dependency cycle involving target '" + project.targets[i].name + "'");
                }
            }
        }
    }
};

} // namespace valiant::model
