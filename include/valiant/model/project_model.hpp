#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/host_discovery.hpp"
#include "valiant/model/script_evaluator.hpp"
#include "valiant/parser/parser.hpp"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace valiant::model {

/// @brief Number of `CMake` commands supported in `Valiant`.
/// @satisfies REQ-VL-012
inline constexpr std::size_t kSupportedCommandCount = ast::kSupportedCommandCount;

/// @brief Supported build target types.
/// @satisfies REQ-VL-008
enum class TargetType : uint8_t {
    /// @brief Executable binary target.
    /// @satisfies REQ-VL-008
    Executable = 0,
    /// @brief Static archive library target.
    /// @satisfies REQ-VL-008
    StaticLibrary = 1,
    /// @brief Shared dynamic library target.
    /// @satisfies REQ-VL-008
    SharedLibrary = 2,
};

/// @brief Dependency propagation scope for target property commands.
/// @satisfies REQ-VL-009
enum class VisibilityScope : uint8_t {
    /// @brief Private target-only property scope.
    /// @satisfies REQ-VL-009
    Private = 0,
    /// @brief Public transitive property scope.
    /// @satisfies REQ-VL-009
    Public = 1,
};

/// @brief Programming languages supported in `Valiant`.
/// @satisfies REQ-VL-012
enum class EnabledLanguage : uint8_t {
    /// @brief `C` programming language.
    /// @satisfies REQ-VL-012
    C = 0,
    /// @brief `C++` programming language.
    /// @satisfies REQ-VL-012
    CXX = 1,
    /// @brief Assembly (`ASM`) language.
    /// @satisfies REQ-VL-012
    ASM = 2,
};

/// @brief Directed link dependency edge from a dependent target to a library target.
/// @satisfies REQ-VL-011
struct TargetDependencyEdge {
    /// @brief Dependent consumer target name.
    /// @satisfies REQ-VL-011
    std::string dependent_target;
    /// @brief Dependency library target name.
    /// @satisfies REQ-VL-011
    std::string dependency_target;
    /// @brief Visibility scope of the link dependency.
    /// @satisfies REQ-VL-009
    VisibilityScope visibility = VisibilityScope::Private;
};

/// @brief Custom build rule generating one or more output artefacts.
/// @satisfies REQ-VL-021
struct CustomCommand {
    /// @brief Generated output file paths.
    /// @satisfies REQ-VL-021
    std::vector<std::string> outputs;
    /// @brief Ordered command argument vectors executed sequentially.
    /// @satisfies REQ-VL-021
    std::vector<std::vector<std::string>> commands;
    /// @brief Prerequisite files or target names.
    /// @satisfies REQ-VL-021
    std::vector<std::string> depends;
    /// @brief Optional diagnostic comment emitted before execution.
    /// @satisfies REQ-VL-021
    std::string comment;
    /// @brief Optional working directory override.
    /// @satisfies REQ-VL-021
    std::string working_directory;
    /// @brief Source location of the command declaration.
    /// @satisfies REQ-VL-021
    ast::SourceLocation loc;
};

/// @brief Named phony custom target executing commands or driving dependencies.
/// @satisfies REQ-VL-021
struct CustomTarget {
    /// @brief Unique target name.
    /// @satisfies REQ-VL-021
    std::string name;
    /// @brief True when included in the default `all` target.
    /// @satisfies REQ-VL-021
    bool all = false;
    /// @brief Ordered command argument vectors executed sequentially.
    /// @satisfies REQ-VL-021
    std::vector<std::vector<std::string>> commands;
    /// @brief Prerequisite files or target names.
    /// @satisfies REQ-VL-021
    std::vector<std::string> depends;
    /// @brief Optional diagnostic comment emitted before execution.
    /// @satisfies REQ-VL-021
    std::string comment;
    /// @brief Optional working directory override.
    /// @satisfies REQ-VL-021
    std::string working_directory;
    /// @brief Source location of the custom target declaration.
    /// @satisfies REQ-VL-021
    ast::SourceLocation loc;
};

/// @brief Imported external library target discovered on the host system.
/// @satisfies REQ-VL-024
struct ImportedTarget {
    /// @brief Qualified imported target identifier.
    /// @satisfies REQ-VL-024
    std::string name;
    /// @brief External linker library names without `-l` prefix.
    /// @satisfies REQ-VL-024
    std::vector<std::string> links;
    /// @brief Header search directories exported by the imported target.
    /// @satisfies REQ-VL-024
    std::vector<std::string> include_dirs;
};

/// @brief Registered test entry executed by the `POSIX.1-2024` `test` target.
/// @satisfies REQ-VL-024
struct TestSpec {
    /// @brief Unique test identifier.
    /// @satisfies REQ-VL-024
    std::string name;
    /// @brief Command token vector executing the test.
    /// @satisfies REQ-VL-024
    std::vector<std::string> command;
    /// @brief Optional working directory override.
    /// @satisfies REQ-VL-024
    std::string working_directory;
    /// @brief Source location of the test registration.
    /// @satisfies REQ-VL-024
    ast::SourceLocation loc;
};

/// @brief Single executable or library build target in the project model.
/// @satisfies REQ-VL-008
struct Target {
    /// @brief Unique target name.
    /// @satisfies REQ-VL-008
    std::string name;
    /// @brief Target artefact type.
    /// @satisfies REQ-VL-008
    TargetType type = TargetType::Executable;
    /// @brief Ordered list of source file paths relative to project root.
    /// @satisfies REQ-VL-010
    std::vector<std::string> sources;
    /// @brief Header dependency paths attached to this target's compile rules.
    /// @satisfies REQ-VL-026
    std::vector<std::string> header_deps;
    /// @brief Private and public include directories for this target.
    /// @satisfies REQ-VL-009
    std::vector<std::string> include_dirs;
    /// @brief Public include directories propagated to dependents.
    /// @satisfies REQ-VL-009
    std::vector<std::string> public_include_dirs;
    /// @brief Private and public compile option flags.
    /// @satisfies REQ-VL-024
    std::vector<std::string> compile_options;
    /// @brief Public compile option flags propagated to dependents.
    /// @satisfies REQ-VL-024
    std::vector<std::string> public_compile_options;
    /// @brief Linked library names or internal target names.
    /// @satisfies REQ-VL-009
    std::vector<std::string> links;
    /// @brief Public linked libraries propagated to dependents.
    /// @satisfies REQ-VL-009
    std::vector<std::string> public_links;
    /// @brief Link search directories.
    /// @satisfies REQ-VL-009
    std::vector<std::string> link_dirs;
    /// @brief Topological rank assigned during `DAG` validation.
    /// @satisfies REQ-VL-011
    std::size_t topo_order = 0;
    /// @brief Source location of the target declaration.
    /// @satisfies REQ-VL-008
    ast::SourceLocation loc;
};

/// @brief Complete in-memory build model constructed from a parsed `File` `AST`.
/// @satisfies REQ-VL-012
struct Project {
    /// @brief Project name declared by `project`.
    /// @satisfies REQ-VL-012
    std::string name;
    /// @brief Minimum required `CMake` version string.
    /// @satisfies REQ-VL-012
    std::string minimum_required_version;
    /// @brief Optional project version string.
    /// @satisfies REQ-VL-012
    std::string version;
    /// @brief Optional `C++` standard version string.
    /// @satisfies REQ-VL-024
    std::string cxx_standard;
    /// @brief Flag enabling `GNU` `C++` language extensions.
    /// @satisfies REQ-VL-024
    bool cxx_extensions = true;
    /// @brief Optional `C` standard version string.
    /// @satisfies REQ-VL-024
    std::string c_standard;
    /// @brief Flag recording whether `enable_testing` was invoked.
    /// @satisfies REQ-VL-024
    bool testing_enabled = false;
    /// @brief Enabled programming languages.
    /// @satisfies REQ-VL-012
    std::vector<EnabledLanguage> languages { EnabledLanguage::C, EnabledLanguage::CXX };
    /// @brief Registered build targets in declaration order.
    /// @satisfies REQ-VL-008
    std::vector<Target> targets;
    /// @brief Registered custom build commands.
    /// @satisfies REQ-VL-021
    std::vector<CustomCommand> custom_commands;
    /// @brief Registered phony custom targets.
    /// @satisfies REQ-VL-021
    std::vector<CustomTarget> custom_targets;
    /// @brief Registered imported external library targets.
    /// @satisfies REQ-VL-024
    std::vector<ImportedTarget> imported_targets;
    /// @brief Registered sequential test specifications.
    /// @satisfies REQ-VL-024
    std::vector<TestSpec> tests;
    /// @brief Directed internal dependency edges between targets.
    /// @satisfies REQ-VL-011
    std::vector<TargetDependencyEdge> dependency_edges;
    /// @brief Per-source extra compiler flags keyed by resolved source path.
    /// @satisfies REQ-VL-026
    std::unordered_map<std::string, std::vector<std::string>> source_compile_options;
    /// @brief Source location of the project root `File`.
    /// @satisfies REQ-VL-012
    ast::SourceLocation loc;

    /// @brief Look up a mutable `Target` pointer by exact target name.
    /// @param target_name Target identifier to locate.
    /// @return Pointer to matching `Target`, or `nullptr`.
    /// @satisfies REQ-VL-009
    Target* find_target(std::string_view target_name)
    {
        for (auto& target : targets) {
            if (target.name == target_name) {
                return &target;
            }
        }
        return nullptr;
    }

    /// @brief Look up a const `Target` pointer by exact target name.
    /// @param target_name Target identifier to locate.
    /// @return Const pointer to matching `Target`, or `nullptr`.
    /// @satisfies REQ-VL-009
    const Target* find_target(std::string_view target_name) const
    {
        for (const auto& target : targets) {
            if (target.name == target_name) {
                return &target;
            }
        }
        return nullptr;
    }

    /// @brief Look up a const `ImportedTarget` pointer by exact name.
    /// @param target_name Imported target identifier to locate.
    /// @return Const pointer to matching `ImportedTarget`, or `nullptr`.
    /// @satisfies REQ-VL-024
    const ImportedTarget* find_imported_target(std::string_view target_name) const
    {
        for (const auto& imported : imported_targets) {
            if (imported.name == target_name) {
                return &imported;
            }
        }
        return nullptr;
    }

    /// @brief Return whether any build, custom, or imported target matches `target_name`.
    /// @param target_name Target identifier to query.
    /// @return `true` when registered in any target table.
    /// @satisfies REQ-VL-021
    bool has_any_target(std::string_view target_name) const
    {
        if (find_target(target_name) != nullptr || find_imported_target(target_name) != nullptr) {
            return true;
        }
        for (const auto& ct : custom_targets) {
            if (ct.name == target_name) {
                return true;
            }
        }
        return false;
    }
};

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
    explicit ProjectModelBuilder(
        std::filesystem::path project_root = ".",
        std::unordered_set<std::string> generated_sources = { },
        std::filesystem::path build_dir = { },
        std::string cmake_command = "valiant")
        : project_root_(std::move(project_root))
        , build_dir_(build_dir.empty() ? project_root_ : std::move(build_dir))
        , generated_sources_(std::move(generated_sources))
        , cmake_command_(std::move(cmake_command))
    {
    }

    /// @brief Interpret a parsed `File` `AST` into a validated `Project` model.
    /// @param file Parsed Phase 1 `File` `AST` node.
    /// @return Validated `Project` model.
    /// @satisfies REQ-VL-012
    Project build(const ast::File& file) const
    {
        Project project;
        project.loc = file.loc;

        ScriptState state;
        const std::filesystem::path abs_src = std::filesystem::weakly_canonical(project_root_);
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

        std::unordered_map<std::string, FunctionDef> functions;
        std::unordered_set<std::string> custom_outputs;
        std::unordered_set<std::string> test_names;
        std::unordered_set<std::string> dynamic_generated = generated_sources_;

        execute_commands(
            file.commands, 0, file.commands.size(),
            state, functions, project, custom_outputs, test_names, dynamic_generated, abs_src, 0, 0, 0);

        verify_sources(project, dynamic_generated);
        validate_acyclic_graph(project);
        return project;
    }

    /// @brief Execute a standalone `CMake` script file in `-P` mode.
    /// @param file Parsed script `File` `AST` node.
    /// @param defines Initial command-line `-D` variable definitions.
    /// @satisfies REQ-VL-025
    void run_script(
        const ast::File& file,
        const std::vector<std::pair<std::string, std::string>>& defines = { }) const
    {
        Project project;
        project.loc = file.loc;
        ScriptState state;
        const std::filesystem::path list_file = std::filesystem::weakly_canonical(
            file.loc.file.empty() ? std::filesystem::path("script.cmake") : std::filesystem::path(file.loc.file));
        const std::filesystem::path list_dir = list_file.parent_path().empty() ? std::filesystem::path(".") : list_file.parent_path();
        state.set("CMAKE_SOURCE_DIR", list_dir.generic_string());
        state.set("CMAKE_BINARY_DIR", std::filesystem::current_path().generic_string());
        state.set("CMAKE_CURRENT_SOURCE_DIR", list_dir.generic_string());
        state.set("CMAKE_CURRENT_BINARY_DIR", std::filesystem::current_path().generic_string());
        state.set("CMAKE_CURRENT_LIST_FILE", list_file.generic_string());
        state.set("CMAKE_CURRENT_LIST_DIR", list_dir.generic_string());
        state.set("CMAKE_COMMAND", cmake_command_);
        state.set("CMAKE_SYSTEM_PROCESSOR", HostDiscovery::system_processor());
        state.set("CMAKE_DL_LIBS", "dl");
        for (const auto& [k, v] : defines) {
            state.set_global(k, v);
        }

        std::unordered_map<std::string, FunctionDef> functions;
        std::unordered_set<std::string> custom_outputs;
        std::unordered_set<std::string> test_names;
        std::unordered_set<std::string> dynamic_generated = generated_sources_;
        execute_commands(
            file.commands, 0, file.commands.size(),
            state, functions, project, custom_outputs, test_names, dynamic_generated, list_dir, 0, 0, 0);
    }

private:
    /// @brief Execute a slice of `AST` commands with scoping and depth guards.
    /// @param cmds Command vector.
    /// @param start Inclusive start index.
    /// @param end Exclusive end index.
    /// @param state Active variable scope store.
    /// @param functions Registered user-defined functions.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param test_names Seen test name set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @param include_depth Current include nesting depth.
    /// @param call_depth Current function call depth.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @satisfies REQ-VL-019
    static void execute_commands(
        const std::vector<ast::Command>& cmds,
        std::size_t start,
        std::size_t end,
        ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& test_names,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src,
        std::size_t include_depth,
        std::size_t call_depth,
        std::size_t subdir_depth)
    {
        for (std::size_t i = start; i < end; ++i) {
            const ast::Command& cmd = cmds[i];
            const std::string lower = ScriptState::to_lower(cmd.name);

            if (lower == "function") {
                i = handle_function(cmds, i, state, functions);
                continue;
            }
            if (lower == "foreach") {
                i = handle_foreach(
                    cmds, i, state, functions, project, custom_outputs, test_names,
                    dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
                continue;
            }
            if (lower == "if") {
                i = handle_if(
                    cmds, i, state, functions, project, custom_outputs, test_names,
                    dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
                continue;
            }
            if (lower == "endfunction" || lower == "endforeach" || lower == "elseif" || lower == "else" || lower == "endif") {
                throw_error(cmd.loc, "unmatched '" + cmd.name + "'");
            }

            const std::vector<ExpandedArg> args = state.expand_args(cmd.args);
            if (lower == "cmake_minimum_required") {
                handle_cmake_minimum_required(cmd.loc, args, project);
            } else if (lower == "project") {
                handle_project(cmd.loc, args, state, project, subdir_depth);
            } else if (lower == "add_executable") {
                handle_add_executable(cmd.loc, args, state, project, abs_src);
            } else if (lower == "add_library") {
                handle_add_library(cmd.loc, args, state, project, abs_src);
            } else if (lower == "target_link_libraries") {
                handle_target_link_libraries(cmd.loc, args, project);
            } else if (lower == "target_include_directories") {
                handle_target_include_directories(cmd.loc, args, state, project, abs_src);
            } else if (lower == "target_compile_options") {
                handle_target_compile_options(cmd.loc, args, project);
            } else if (lower == "target_compile_features") {
                handle_target_compile_features(cmd.loc, args, project);
            } else if (lower == "set_source_files_properties") {
                handle_set_source_files_properties(cmd.loc, args, state, project, abs_src);
            } else if (lower == "option") {
                handle_option(cmd.loc, args, state);
            } else if (lower == "set") {
                handle_set(cmd.loc, args, state, project);
            } else if (lower == "list") {
                handle_list(cmd.loc, args, state);
            } else if (lower == "string") {
                handle_string(cmd.loc, args, state);
            } else if (lower == "math") {
                handle_math(cmd.loc, args, state);
            } else if (lower == "message") {
                handle_message(cmd.loc, args);
            } else if (lower == "get_filename_component") {
                handle_get_filename_component(cmd.loc, args, state);
            } else if (lower == "cmake_parse_arguments") {
                handle_cmake_parse_arguments(cmd.loc, args, state);
            } else if (lower == "include") {
                handle_include(
                    cmd.loc, args, state, functions, project, custom_outputs, test_names,
                    dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
            } else if (lower == "add_subdirectory") {
                handle_add_subdirectory(
                    cmd.loc, args, state, functions, project, custom_outputs, test_names,
                    dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
            } else if (lower == "add_custom_command") {
                handle_add_custom_command(cmd.loc, args, project, custom_outputs, dynamic_generated, abs_src);
            } else if (lower == "add_custom_target") {
                handle_add_custom_target(cmd.loc, args, project);
            } else if (lower == "find_package") {
                handle_find_package(cmd.loc, args, state, project);
            } else if (lower == "find_program") {
                handle_find_program(cmd.loc, args, state);
            } else if (lower == "configure_file") {
                handle_configure_file(cmd.loc, args, state);
            } else if (lower == "execute_process") {
                handle_execute_process(cmd.loc, args, state);
            } else if (lower == "file") {
                handle_file(cmd.loc, args, state);
            } else if (lower == "enable_testing") {
                handle_enable_testing(project);
            } else if (lower == "add_test") {
                handle_add_test(cmd.loc, args, project, test_names);
            } else if (const auto fn_it = functions.find(lower); fn_it != functions.end()) {
                invoke_function(
                    cmd.loc, fn_it->second, args, state, functions, project, custom_outputs,
                    test_names, dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
            } else {
                throw_error(cmd.loc, "unsupported command '" + cmd.name + "'");
            }
        }
    }

    /// @brief Register a user-defined function and return its `endfunction` index.
    /// @param cmds Command vector.
    /// @param start Index of the `function` header command.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @return Index of the matching `endfunction` command.
    /// @satisfies REQ-VL-019
    static std::size_t handle_function(
        const std::vector<ast::Command>& cmds,
        std::size_t start,
        const ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions)
    {
        const std::size_t end_idx = ScriptState::find_matching_end(cmds, start, "function", "endfunction");
        const std::vector<ExpandedArg> args = state.expand_args(cmds[start].args);
        if (args.empty()) {
            throw_error(cmds[start].loc, "function requires a name");
        }
        FunctionDef def;
        def.name = ScriptState::to_lower(args[0].text);
        for (std::size_t i = 1; i < args.size(); ++i) {
            def.params.push_back(args[i].text);
        }
        def.body.assign(cmds.begin() + static_cast<std::ptrdiff_t>(start + 1),
            cmds.begin() + static_cast<std::ptrdiff_t>(end_idx));
        functions[def.name] = std::move(def);
        return end_idx;
    }

    /// @brief Invoke a user-defined function inside a fresh lexical scope.
    /// @param loc Call-site source location.
    /// @param def Function definition to run.
    /// @param args Expanded call arguments.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param test_names Seen test name set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @param include_depth Current include nesting depth.
    /// @param call_depth Current function call depth.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @satisfies REQ-VL-019
    static void invoke_function(
        const ast::SourceLocation& loc,
        const FunctionDef& def,
        const std::vector<ExpandedArg>& args,
        ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& test_names,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src,
        std::size_t include_depth,
        std::size_t call_depth,
        std::size_t subdir_depth)
    {
        if (call_depth + 1 > kMaxCallDepth) {
            throw_error(loc, "maximum function call depth exceeded for '" + def.name + "'");
        }
        state.push_scope();
        std::vector<std::string> argv;
        std::vector<std::string> argn;
        argv.reserve(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            argv.push_back(args[i].text);
            state.set("ARGV" + std::to_string(i), args[i].text);
            if (i < def.params.size()) {
                state.set(def.params[i], args[i].text);
            } else {
                argn.push_back(args[i].text);
            }
        }
        state.set("ARGC", std::to_string(args.size()));
        state.set("ARGV", ScriptState::join_list(argv));
        state.set("ARGN", ScriptState::join_list(argn));
        if (const auto list_dir = state.get("CMAKE_CURRENT_LIST_DIR")) {
            state.set("CMAKE_CURRENT_FUNCTION_LIST_DIR", *list_dir);
        }

        try {
            execute_commands(
                def.body, 0, def.body.size(),
                state, functions, project, custom_outputs, test_names,
                dynamic_generated, abs_src, include_depth, call_depth + 1, subdir_depth);
        } catch (...) {
            state.pop_scope();
            throw;
        }
        state.pop_scope();
    }

    /// @brief Execute a `foreach` loop block and return its `endforeach` index.
    /// @param cmds Command vector.
    /// @param start Index of the `foreach` header command.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param test_names Seen test name set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @param include_depth Current include nesting depth.
    /// @param call_depth Current function call depth.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @return Index of the matching `endforeach` command.
    /// @satisfies REQ-VL-019
    static std::size_t handle_foreach(
        const std::vector<ast::Command>& cmds,
        std::size_t start,
        ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& test_names,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src,
        std::size_t include_depth,
        std::size_t call_depth,
        std::size_t subdir_depth)
    {
        const std::size_t end_idx = ScriptState::find_matching_end(cmds, start, "foreach", "endforeach");
        const std::vector<ExpandedArg> args = state.expand_args(cmds[start].args);
        if (args.empty()) {
            throw_error(cmds[start].loc, "foreach requires a loop variable");
        }
        const std::string& loop_var = args[0].text;
        std::vector<std::string> items;
        if (args.size() >= 3 && args[1].text == "IN" && args[2].text == "LISTS") {
            for (std::size_t i = 3; i < args.size(); ++i) {
                if (const auto val = state.get(args[i].text)) {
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

        for (const auto& item : items) {
            state.set(loop_var, item);
            execute_commands(
                cmds, start + 1, end_idx,
                state, functions, project, custom_outputs, test_names,
                dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
        }
        return end_idx;
    }

    /// @brief Execute an `if`/`elseif`/`else`/`endif` block and return its `endif` index.
    /// @param cmds Command vector.
    /// @param start Index of the `if` header command.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param test_names Seen test name set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @param include_depth Current include nesting depth.
    /// @param call_depth Current function call depth.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @return Index of the matching `endif` command.
    /// @satisfies REQ-VL-019
    static std::size_t handle_if(
        const std::vector<ast::Command>& cmds,
        std::size_t start,
        ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& test_names,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src,
        std::size_t include_depth,
        std::size_t call_depth,
        std::size_t subdir_depth)
    {
        std::size_t end_idx = start;
        const std::vector<IfBranchRange> branches = ScriptState::split_if_branches(cmds, start, end_idx);
        const auto target_exists = [&project](const std::string& name) { return project.has_any_target(name); };

        for (const auto& branch : branches) {
            bool take = true;
            if (branch.condition_index.has_value()) {
                const ast::Command& header = cmds[*branch.condition_index];
                const std::vector<ExpandedArg> cond_args = state.expand_args(header.args);
                take = state.eval_if_condition(cond_args, target_exists, header.loc);
            }
            if (take) {
                execute_commands(
                    cmds, branch.body_start, branch.body_end,
                    state, functions, project, custom_outputs, test_names,
                    dynamic_generated, abs_src, include_depth, call_depth, subdir_depth);
                break;
            }
        }
        return end_idx;
    }

    /// @brief Parse and execute an included `CMake` script file or built-in module.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param test_names Seen test name set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @param include_depth Current include nesting depth.
    /// @param call_depth Current function call depth.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @satisfies REQ-VL-019
    static void handle_include(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& test_names,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src,
        std::size_t include_depth,
        std::size_t call_depth,
        std::size_t subdir_depth)
    {
        if (args.empty()) {
            throw_error(loc, "include requires a script path");
        }
        if (include_depth + 1 > kMaxIncludeDepth) {
            throw_error(loc, "maximum include nesting depth exceeded");
        }

        const std::string& raw_path = args[0].text;
        if (raw_path == "CTest") {
            if (!state.get("BUILD_TESTING").has_value()) {
                state.set_global("BUILD_TESTING", "ON");
            }
            if (ScriptState::is_truthy(state.get("BUILD_TESTING").value_or("OFF"))) {
                handle_enable_testing(project);
            }
            return;
        }

        bool optional = false;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].text == "OPTIONAL") {
                optional = true;
            } else {
                throw_error(args[i].loc, "unsupported include option '" + args[i].text + "'");
            }
        }

        std::filesystem::path target_path(raw_path);
        if (target_path.is_relative()) {
            const std::filesystem::path base_dir = state.get("CMAKE_CURRENT_LIST_DIR").value_or(".");
            target_path = base_dir / target_path;
        }
        target_path = std::filesystem::weakly_canonical(target_path);

        if (!std::filesystem::exists(target_path)) {
            if (optional) {
                return;
            }
            throw_error(loc, "included file not found: '" + target_path.string() + "'");
        }

        const std::string inc_text = HostDiscovery::read_file(target_path, loc);
        parser::Parser inc_parser(inc_text, target_path.generic_string());
        const ast::File inc_ast = inc_parser.parse();

        const auto prev_file = state.get("CMAKE_CURRENT_LIST_FILE");
        const auto prev_dir = state.get("CMAKE_CURRENT_LIST_DIR");
        state.set("CMAKE_CURRENT_LIST_FILE", target_path.generic_string());
        state.set("CMAKE_CURRENT_LIST_DIR", target_path.parent_path().generic_string());

        try {
            execute_commands(
                inc_ast.commands, 0, inc_ast.commands.size(),
                state, functions, project, custom_outputs, test_names,
                dynamic_generated, abs_src, include_depth + 1, call_depth, subdir_depth);
        } catch (...) {
            if (prev_file.has_value()) {
                state.set("CMAKE_CURRENT_LIST_FILE", *prev_file);
            }
            if (prev_dir.has_value()) {
                state.set("CMAKE_CURRENT_LIST_DIR", *prev_dir);
            }
            throw;
        }

        if (prev_file.has_value()) {
            state.set("CMAKE_CURRENT_LIST_FILE", *prev_file);
        }
        if (prev_dir.has_value()) {
            state.set("CMAKE_CURRENT_LIST_DIR", *prev_dir);
        }
    }

    /// @brief Parse and evaluate a child `CMakeLists.txt` directory in a new scope.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param functions Registered function map.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param test_names Seen test name set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @param include_depth Current include nesting depth.
    /// @param call_depth Current function call depth.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @satisfies REQ-VL-026
    static void handle_add_subdirectory(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state,
        std::unordered_map<std::string, FunctionDef>& functions,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& test_names,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src,
        std::size_t include_depth,
        std::size_t call_depth,
        std::size_t subdir_depth)
    {
        if (args.empty()) {
            throw_error(loc, "add_subdirectory requires a source directory");
        }
        if (subdir_depth + 1 > kMaxIncludeDepth) {
            throw_error(loc, "maximum subdirectory nesting depth exceeded");
        }

        const std::filesystem::path cur_src = state.get("CMAKE_CURRENT_SOURCE_DIR").value_or(".");
        const std::filesystem::path cur_bin = state.get("CMAKE_CURRENT_BINARY_DIR").value_or(".");
        std::filesystem::path sub_src(args[0].text);
        if (sub_src.is_relative()) {
            sub_src = cur_src / sub_src;
        }
        sub_src = std::filesystem::weakly_canonical(sub_src);

        std::filesystem::path sub_bin = cur_bin / args[0].text;
        if (args.size() >= 2) {
            sub_bin = std::filesystem::path(args[1].text);
            if (sub_bin.is_relative()) {
                sub_bin = cur_bin / sub_bin;
            }
        }
        sub_bin = std::filesystem::weakly_canonical(sub_bin);

        const std::filesystem::path cmake_file = sub_src / "CMakeLists.txt";
        if (!std::filesystem::exists(cmake_file)) {
            throw_error(loc, "subdirectory CMakeLists.txt not found: '" + cmake_file.string() + "'");
        }
        const std::string sub_text = HostDiscovery::read_file(cmake_file, loc);
        parser::Parser sub_parser(sub_text, cmake_file.generic_string());
        const ast::File sub_ast = sub_parser.parse();

        state.push_scope();
        state.set("CMAKE_CURRENT_SOURCE_DIR", sub_src.generic_string());
        state.set("CMAKE_CURRENT_BINARY_DIR", sub_bin.generic_string());
        state.set("CMAKE_CURRENT_LIST_DIR", sub_src.generic_string());
        state.set("CMAKE_CURRENT_LIST_FILE", cmake_file.generic_string());
        try {
            execute_commands(
                sub_ast.commands, 0, sub_ast.commands.size(),
                state, functions, project, custom_outputs, test_names,
                dynamic_generated, abs_src, include_depth, call_depth, subdir_depth + 1);
        } catch (...) {
            state.pop_scope();
            throw;
        }
        state.pop_scope();
    }

    /// @brief Return whether a file path is a header dependency rather than a source.
    /// @param path File path string to inspect.
    /// @return `true` for common `C` and `C++` header extensions.
    /// @satisfies REQ-VL-026
    static bool is_header_file(std::string_view path)
    {
        const std::string ext = std::filesystem::path(path).extension().string();
        return ext == ".h" || ext == ".hpp" || ext == ".hh" || ext == ".hxx" || ext == ".inl";
    }

    /// @brief Resolve a source or include path relative to the root project directory.
    /// @param raw Raw path string from the current directory scope.
    /// @param state Active variable scope store.
    /// @param abs_src Absolute root project source directory.
    /// @return Root-relative path when inside `abs_src`, else normalised path.
    /// @satisfies REQ-VL-026
    static std::string resolve_source_path(
        std::string_view raw,
        const ScriptState& state,
        const std::filesystem::path& abs_src)
    {
        std::filesystem::path p(raw);
        if (p.is_relative()) {
            const std::filesystem::path cur_src = state.get("CMAKE_CURRENT_SOURCE_DIR").value_or(".");
            p = (cur_src / p).lexically_normal();
        } else {
            p = p.lexically_normal();
        }
        if (const auto bin_opt = state.get("CMAKE_BINARY_DIR")) {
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
        constexpr std::string_view kBuildPrefix = "$<BUILD_INTERFACE:";
        constexpr std::string_view kInstallPrefix = "$<INSTALL_INTERFACE:";
        if (raw.starts_with(kInstallPrefix) && raw.ends_with(">")) {
            return std::nullopt;
        }
        if (raw.starts_with(kBuildPrefix) && raw.ends_with(">")) {
            return std::string(raw.substr(kBuildPrefix.size(), raw.size() - kBuildPrefix.size() - 1));
        }
        return std::string(raw);
    }

    /// @brief Throw a formatted `std::runtime_error` with `file:line:col` context.
    /// @param loc Source location of the error.
    /// @param message Diagnostic message.
    /// @satisfies REQ-VL-008
    [[noreturn]] static void throw_error(const ast::SourceLocation& loc, const std::string& message)
    {
        throw std::runtime_error(
            loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) + ": " + message);
    }

    /// @brief Interpret `cmake_minimum_required` and record version metadata.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_cmake_minimum_required(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project)
    {
        if (args.size() < 2 || args[0].text != "VERSION") {
            throw_error(loc, "cmake_minimum_required requires VERSION <ver>");
        }
        if (args.size() > 3 || (args.size() == 3 && args[2].text != "FATAL_ERROR")) {
            throw_error(args[2].loc, "unexpected argument '" + args[2].text + "' in cmake_minimum_required");
        }
        project.minimum_required_version = args[1].text;
    }

    /// @brief Interpret `project` and record name, version, and languages.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param subdir_depth Current subdirectory nesting depth.
    /// @satisfies REQ-VL-012
    static void handle_project(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state,
        Project& project,
        std::size_t subdir_depth)
    {
        if (args.empty()) {
            throw_error(loc, "project requires a project name");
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
                if (i + 1 >= args.size()) {
                    throw_error(args[i].loc, "project VERSION requires a value");
                }
                if (subdir_depth == 0) {
                    project.version = args[++i].text;
                } else {
                    ++i;
                }
            } else if (tok == "LANGUAGES") {
                reading_langs = true;
                saw_languages = true;
            } else if (reading_langs) {
                if (tok == "C") {
                    explicit_langs.push_back(EnabledLanguage::C);
                } else if (tok == "CXX") {
                    explicit_langs.push_back(EnabledLanguage::CXX);
                } else if (tok == "ASM") {
                    explicit_langs.push_back(EnabledLanguage::ASM);
                } else if (tok != "NONE") {
                    throw_error(args[i].loc, "unsupported language '" + tok + "'");
                }
            } else {
                throw_error(args[i].loc, "unexpected project argument '" + tok + "'");
            }
        }
        if (saw_languages && subdir_depth == 0) {
            project.languages = std::move(explicit_langs);
        }
    }

    /// @brief Register an executable `Target` from `add_executable`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param abs_src Absolute root project source directory.
    /// @satisfies REQ-VL-008
    static void handle_add_executable(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        const ScriptState& state,
        Project& project,
        const std::filesystem::path& abs_src)
    {
        if (args.size() < 2) {
            throw_error(loc, "add_executable requires a target name and at least one source");
        }
        const std::string& name = args[0].text;
        if (project.has_any_target(name)) {
            throw_error(loc, "duplicate target name '" + name + "'");
        }
        Target target;
        target.name = name;
        target.type = TargetType::Executable;
        target.loc = loc;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string resolved = resolve_source_path(args[i].text, state, abs_src);
            if (is_header_file(resolved)) {
                target.header_deps.push_back(resolved);
            } else {
                target.sources.push_back(resolved);
            }
        }
        if (target.sources.empty()) {
            throw_error(loc, "add_executable '" + name + "' requires at least one source file");
        }
        project.targets.push_back(std::move(target));
    }

    /// @brief Register a static or shared library `Target` from `add_library`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @param abs_src Absolute root project source directory.
    /// @satisfies REQ-VL-008
    static void handle_add_library(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        const ScriptState& state,
        Project& project,
        const std::filesystem::path& abs_src)
    {
        if (args.size() < 2) {
            throw_error(loc, "add_library requires a target name and at least one source");
        }
        const std::string& name = args[0].text;
        if (project.has_any_target(name)) {
            throw_error(loc, "duplicate target name '" + name + "'");
        }

        Target target;
        target.name = name;
        target.type = TargetType::StaticLibrary;
        target.loc = loc;

        std::size_t src_start = 1;
        const std::string& maybe_type = args[1].text;
        if (maybe_type == "STATIC") {
            target.type = TargetType::StaticLibrary;
            src_start = 2;
        } else if (maybe_type == "SHARED") {
            target.type = TargetType::SharedLibrary;
            src_start = 2;
        } else if (maybe_type == "INTERFACE" || maybe_type == "OBJECT" || maybe_type == "MODULE"
            || maybe_type == "ALIAS") {
            throw_error(args[1].loc, "unsupported library type '" + maybe_type + "'");
        }

        for (std::size_t i = src_start; i < args.size(); ++i) {
            const std::string resolved = resolve_source_path(args[i].text, state, abs_src);
            if (is_header_file(resolved)) {
                target.header_deps.push_back(resolved);
            } else {
                target.sources.push_back(resolved);
            }
        }
        if (target.sources.empty()) {
            throw_error(loc, "add_library '" + name + "' requires at least one source file");
        }
        project.targets.push_back(std::move(target));
    }

    /// @brief Add link dependencies from `target_link_libraries`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-009
    static void handle_target_link_libraries(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project)
    {
        if (args.empty()) {
            throw_error(loc, "target_link_libraries requires a target name");
        }
        const std::string& target_name = args[0].text;
        Target* target = project.find_target(target_name);
        if (target == nullptr) {
            throw_error(args[0].loc, "unknown target '" + target_name + "' in target_link_libraries");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (tok == "PRIVATE") {
                scope = VisibilityScope::Private;
                continue;
            }
            if (tok == "PUBLIC" || tok == "INTERFACE") {
                scope = VisibilityScope::Public;
                continue;
            }
            if (tok.find("::") != std::string::npos && project.find_imported_target(tok) == nullptr) {
                throw_error(args[i].loc, "unknown imported target '" + tok + "' in target_link_libraries");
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
    static void handle_target_include_directories(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        const ScriptState& state,
        Project& project,
        const std::filesystem::path& abs_src)
    {
        if (args.empty()) {
            throw_error(loc, "target_include_directories requires a target name");
        }
        const std::string& target_name = args[0].text;
        Target* target = project.find_target(target_name);
        if (target == nullptr) {
            throw_error(args[0].loc, "unknown target '" + target_name + "' in target_include_directories");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (tok == "SYSTEM" || tok == "BEFORE" || tok == "AFTER") {
                continue;
            }
            if (tok == "PRIVATE") {
                scope = VisibilityScope::Private;
                continue;
            }
            if (tok == "PUBLIC" || tok == "INTERFACE") {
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
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project)
    {
        if (args.empty()) {
            throw_error(loc, "target_compile_features requires a target name");
        }
        const std::string& target_name = args[0].text;
        if (project.find_target(target_name) == nullptr) {
            throw_error(args[0].loc, "unknown target '" + target_name + "' in target_compile_features");
        }
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (tok == "PRIVATE" || tok == "PUBLIC" || tok == "INTERFACE") {
                continue;
            }
            if (tok.starts_with("cxx_std_") && project.cxx_standard.empty()) {
                project.cxx_standard = tok.substr(8);
            } else if (tok.starts_with("c_std_") && project.c_standard.empty()) {
                project.c_standard = tok.substr(6);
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
    static void handle_set_source_files_properties(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        const ScriptState& state,
        Project& project,
        const std::filesystem::path& abs_src)
    {
        std::vector<std::string> files;
        std::size_t prop_idx = args.size();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!args[i].was_quoted && args[i].text == "PROPERTIES") {
                prop_idx = i + 1;
                break;
            }
            files.push_back(resolve_source_path(args[i].text, state, abs_src));
        }
        if (files.empty() || prop_idx >= args.size()) {
            throw_error(loc, "set_source_files_properties requires files and PROPERTIES pairs");
        }
        for (std::size_t i = prop_idx; i + 1 < args.size(); i += 2) {
            const std::string& key = args[i].text;
            const std::string& val = args[i + 1].text;
            if (key == "COMPILE_OPTIONS") {
                const std::vector<std::string> flags = ScriptState::split_list(val);
                for (const auto& f : files) {
                    auto& dst = project.source_compile_options[f];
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
    static void handle_option(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.size() < 2) {
            throw_error(loc, "option requires a variable name and help text");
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
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project)
    {
        if (args.empty()) {
            throw_error(loc, "target_compile_options requires a target name");
        }
        const std::string& target_name = args[0].text;
        Target* target = project.find_target(target_name);
        if (target == nullptr) {
            throw_error(args[0].loc, "unknown target '" + target_name + "' in target_compile_options");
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
            if (tok == "PUBLIC" || tok == "INTERFACE") {
                scope = VisibilityScope::Public;
                continue;
            }
            target->compile_options.push_back(tok);
            if (scope == VisibilityScope::Public) {
                target->public_compile_options.push_back(tok);
            }
        }
    }

    /// @brief Interpret `set` and synchronise language standard metadata.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_set(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state,
        Project& project)
    {
        if (args.empty()) {
            throw_error(loc, "set requires a variable name");
        }
        const std::string& name = args[0].text;
        bool parent_scope = false;
        std::size_t end = args.size();
        if (end > 1 && args[end - 1].text == "PARENT_SCOPE") {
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

        if (name == "CMAKE_CXX_STANDARD") {
            project.cxx_standard = joined;
        } else if (name == "CMAKE_CXX_EXTENSIONS") {
            project.cxx_extensions = ScriptState::is_truthy(joined);
        } else if (name == "CMAKE_C_STANDARD") {
            project.c_standard = joined;
        }
    }

    /// @brief Interpret `list(APPEND|REMOVE_ITEM ...)` operations.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_list(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.size() < 2) {
            throw_error(loc, "list requires a subcommand and variable name");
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
            throw_error(args[0].loc, "unsupported list subcommand '" + sub + "'");
        }
    }

    /// @brief Interpret `string(...)` manipulation commands.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-025
    static void handle_string(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        state.eval_string_op(args, loc);
    }

    /// @brief Interpret `math(EXPR <var> <expression>)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-025
    static void handle_math(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.size() < 3 || args[0].text != "EXPR") {
            throw_error(loc, "math requires EXPR <var> <expression>");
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
        std::size_t idx = 0;
        bool fatal = false;
        const std::string& mode = args[0].text;
        if (mode == "FATAL_ERROR" || mode == "SEND_ERROR") {
            fatal = true;
            idx = 1;
        } else if (mode == "STATUS" || mode == "WARNING" || mode == "AUTHOR_WARNING" || mode == "NOTICE") {
            idx = 1;
        }
        std::string text;
        for (std::size_t i = idx; i < args.size(); ++i) {
            text.append(args[i].text);
        }
        if (fatal) {
            throw_error(loc, text);
        }
        std::cerr << text << "\n";
    }

    /// @brief Interpret `get_filename_component`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_get_filename_component(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.size() < 3) {
            throw_error(loc, "get_filename_component requires <var> <file> <mode>");
        }
        state.set(args[0].text, ScriptState::get_filename_component(args[1].text, args[2].text, args[2].loc));
    }

    /// @brief Interpret `cmake_parse_arguments`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_cmake_parse_arguments(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.size() < 4) {
            throw_error(loc, "cmake_parse_arguments requires prefix, options, one-value, and multi-value lists");
        }
        std::vector<std::string> tail;
        for (std::size_t i = 4; i < args.size(); ++i) {
            tail.push_back(args[i].text);
        }
        state.parse_arguments(args[0].text, args[1].text, args[2].text, args[3].text, tail);
    }

    /// @brief Interpret `add_custom_command(OUTPUT ... COMMAND ...)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @param custom_outputs Seen custom output set.
    /// @param dynamic_generated Generated source path set.
    /// @param abs_src Absolute project source root path.
    /// @satisfies REQ-VL-021
    static void handle_add_custom_command(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project,
        std::unordered_set<std::string>& custom_outputs,
        std::unordered_set<std::string>& dynamic_generated,
        const std::filesystem::path& abs_src)
    {
        CustomCommand cc;
        cc.loc = loc;
        enum class Section : uint8_t {
            None,
            Output,
            Command,
            Depends,
            Comment,
            WorkingDir,
        };
        Section section = Section::None;
        std::vector<std::string> current_cmd;

        auto flush_cmd = [&]() {
            if (!current_cmd.empty()) {
                cc.commands.push_back(std::move(current_cmd));
                current_cmd.clear();
            }
        };

        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "OUTPUT") {
                    flush_cmd();
                    section = Section::Output;
                    continue;
                }
                if (tok == "COMMAND") {
                    flush_cmd();
                    section = Section::Command;
                    continue;
                }
                if (tok == "DEPENDS") {
                    flush_cmd();
                    section = Section::Depends;
                    continue;
                }
                if (tok == "COMMENT") {
                    flush_cmd();
                    section = Section::Comment;
                    continue;
                }
                if (tok == "WORKING_DIRECTORY") {
                    flush_cmd();
                    section = Section::WorkingDir;
                    continue;
                }
                if (tok == "VERBATIM" || tok == "APPEND") {
                    flush_cmd();
                    section = Section::None;
                    continue;
                }
            }
            if (section == Section::Output) {
                cc.outputs.push_back(tok);
            } else if (section == Section::Command) {
                current_cmd.push_back(tok);
            } else if (section == Section::Depends) {
                cc.depends.push_back(tok);
            } else if (section == Section::Comment) {
                cc.comment = tok;
                section = Section::None;
            } else if (section == Section::WorkingDir) {
                cc.working_directory = tok;
                section = Section::None;
            } else {
                throw_error(args[i].loc, "unexpected argument '" + tok + "' in add_custom_command");
            }
        }
        flush_cmd();

        if (cc.outputs.empty()) {
            throw_error(loc, "add_custom_command requires at least one OUTPUT");
        }
        if (cc.commands.empty()) {
            throw_error(loc, "add_custom_command requires at least one COMMAND");
        }
        for (const auto& out : cc.outputs) {
            if (!custom_outputs.insert(out).second) {
                throw_error(loc, "duplicate custom command output '" + out + "'");
            }
            dynamic_generated.insert(out);
            const std::filesystem::path op(out);
            if (op.is_absolute()) {
                const std::filesystem::path rel = op.lexically_relative(abs_src);
                if (!rel.empty() && !rel.generic_string().starts_with("..")) {
                    dynamic_generated.insert(rel.generic_string());
                }
            }
        }
        project.custom_commands.push_back(std::move(cc));
    }

    /// @brief Interpret `add_custom_target(<name> [ALL] ...)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-021
    static void handle_add_custom_target(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project)
    {
        if (args.empty()) {
            throw_error(loc, "add_custom_target requires a target name");
        }
        CustomTarget ct;
        ct.name = args[0].text;
        ct.loc = loc;
        if (project.has_any_target(ct.name)) {
            throw_error(loc, "duplicate target name '" + ct.name + "'");
        }

        enum class Section : uint8_t {
            None,
            Command,
            Depends,
            Comment,
            WorkingDir,
        };
        Section section = Section::None;
        std::vector<std::string> current_cmd;
        auto flush_cmd = [&]() {
            if (!current_cmd.empty()) {
                ct.commands.push_back(std::move(current_cmd));
                current_cmd.clear();
            }
        };

        std::size_t idx = 1;
        if (idx < args.size() && !args[idx].was_quoted && args[idx].text == "ALL") {
            ct.all = true;
            ++idx;
        }
        for (; idx < args.size(); ++idx) {
            const std::string& tok = args[idx].text;
            if (!args[idx].was_quoted) {
                if (tok == "COMMAND") {
                    flush_cmd();
                    section = Section::Command;
                    continue;
                }
                if (tok == "DEPENDS") {
                    flush_cmd();
                    section = Section::Depends;
                    continue;
                }
                if (tok == "COMMENT") {
                    flush_cmd();
                    section = Section::Comment;
                    continue;
                }
                if (tok == "WORKING_DIRECTORY") {
                    flush_cmd();
                    section = Section::WorkingDir;
                    continue;
                }
                if (tok == "VERBATIM") {
                    flush_cmd();
                    section = Section::None;
                    continue;
                }
            }
            if (section == Section::Command) {
                current_cmd.push_back(tok);
            } else if (section == Section::Depends) {
                ct.depends.push_back(tok);
            } else if (section == Section::Comment) {
                ct.comment = tok;
                section = Section::None;
            } else if (section == Section::WorkingDir) {
                ct.working_directory = tok;
                section = Section::None;
            } else {
                throw_error(args[idx].loc, "unexpected argument '" + tok + "' in add_custom_target");
            }
        }
        flush_cmd();
        project.custom_targets.push_back(std::move(ct));
    }

    /// @brief Interpret `find_package` for built-in verified host packages.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_find_package(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state,
        Project& project)
    {
        if (args.empty()) {
            throw_error(loc, "find_package requires a package name");
        }
        const std::string& pkg = args[0].text;
        bool required = false;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].text == "REQUIRED") {
                required = true;
            }
        }

        if (pkg == "GTest") {
            std::vector<std::string> inc_dirs;
            const bool found = HostDiscovery::find_gtest(inc_dirs);
            state.set("GTest_FOUND", found ? "TRUE" : "FALSE");
            state.set("GTEST_FOUND", found ? "TRUE" : "FALSE");
            if (!found) {
                if (required) {
                    throw_error(loc, "required package 'GTest' not found");
                }
                return;
            }
            state.set("GTest_INCLUDE_DIRS", ScriptState::join_list(inc_dirs));
            if (project.find_imported_target("GTest::gtest") == nullptr) {
                project.imported_targets.push_back(ImportedTarget { "GTest::gtest", { "gtest", "pthread" }, inc_dirs });
                project.imported_targets.push_back(ImportedTarget { "GTest::gtest_main", { "gtest_main", "gtest", "pthread" }, inc_dirs });
                project.imported_targets.push_back(ImportedTarget { "GTest::gmock", { "gmock", "gtest", "pthread" }, inc_dirs });
                project.imported_targets.push_back(ImportedTarget { "GTest::gmock_main", { "gmock_main", "gmock", "gtest", "pthread" }, inc_dirs });
            }
            return;
        }
        if (pkg == "Python3") {
            const std::optional<std::string> py = HostDiscovery::find_program({ "python3", "python" }, { });
            state.set("Python3_FOUND", py.has_value() ? "TRUE" : "FALSE");
            state.set("Python3_Interpreter_FOUND", py.has_value() ? "TRUE" : "FALSE");
            if (!py.has_value()) {
                if (required) {
                    throw_error(loc, "required package 'Python3' not found");
                }
                return;
            }
            state.set("Python3_EXECUTABLE", *py);
            return;
        }
        throw_error(loc, "unsupported package '" + pkg + "' in find_package");
    }

    /// @brief Interpret `find_program` using `POSIX` `PATH` and hint directories.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_find_program(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.size() < 2) {
            throw_error(loc, "find_program requires a variable name and executable name");
        }
        const std::string& var = args[0].text;
        std::vector<std::string> names;
        std::vector<std::string> hints;
        bool required = false;

        enum class Mode : uint8_t {
            Names,
            Hints,
        };
        Mode mode = Mode::Names;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "NAMES") {
                    mode = Mode::Names;
                    continue;
                }
                if (tok == "HINTS" || tok == "PATHS") {
                    mode = Mode::Hints;
                    continue;
                }
                if (tok == "REQUIRED") {
                    required = true;
                    continue;
                }
            }
            if (mode == Mode::Names) {
                names.push_back(tok);
            } else {
                hints.push_back(tok);
            }
        }

        const std::optional<std::string> found = HostDiscovery::find_program(names, hints);
        if (!found.has_value()) {
            state.set(var, var + "-NOTFOUND");
            if (required) {
                throw_error(loc, "required program for '" + var + "' not found");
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
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        const ScriptState& state)
    {
        if (args.size() < 2) {
            throw_error(loc, "configure_file requires input and output paths");
        }
        bool at_only = false;
        for (std::size_t i = 2; i < args.size(); ++i) {
            if (args[i].text == "@ONLY") {
                at_only = true;
            } else {
                throw_error(args[i].loc, "unsupported configure_file option '" + args[i].text + "'");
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

    /// @brief Interpret `execute_process` via `POSIX` `fork` and `execvp`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_execute_process(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        std::vector<std::string> cmd;
        std::optional<std::filesystem::path> working_dir;
        std::string out_var;
        std::string err_var;
        std::string res_var;
        bool strip_out = false;
        bool strip_err = false;

        bool reading_cmd = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "COMMAND") {
                    reading_cmd = true;
                    continue;
                }
                if (tok == "WORKING_DIRECTORY" && i + 1 < args.size()) {
                    reading_cmd = false;
                    working_dir = args[++i].text;
                    continue;
                }
                if (tok == "OUTPUT_VARIABLE" && i + 1 < args.size()) {
                    reading_cmd = false;
                    out_var = args[++i].text;
                    continue;
                }
                if (tok == "ERROR_VARIABLE" && i + 1 < args.size()) {
                    reading_cmd = false;
                    err_var = args[++i].text;
                    continue;
                }
                if (tok == "RESULT_VARIABLE" && i + 1 < args.size()) {
                    reading_cmd = false;
                    res_var = args[++i].text;
                    continue;
                }
                if (tok == "OUTPUT_STRIP_TRAILING_WHITESPACE") {
                    reading_cmd = false;
                    strip_out = true;
                    continue;
                }
                if (tok == "ERROR_STRIP_TRAILING_WHITESPACE") {
                    reading_cmd = false;
                    strip_err = true;
                    continue;
                }
            }
            if (reading_cmd) {
                cmd.push_back(tok);
            } else {
                throw_error(args[i].loc, "unexpected argument '" + tok + "' in execute_process");
            }
        }

        const ProcessResult res = HostDiscovery::execute_process(cmd, working_dir, loc);
        auto strip_trailing = [](std::string& text) {
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n')) {
                text.pop_back();
            }
        };
        std::string stdout_val = res.stdout_text;
        std::string stderr_val = res.stderr_text;
        if (strip_out) {
            strip_trailing(stdout_val);
        }
        if (strip_err) {
            strip_trailing(stderr_val);
        }
        if (!out_var.empty()) {
            state.set(out_var, std::move(stdout_val));
        }
        if (!err_var.empty()) {
            state.set(err_var, std::move(stderr_val));
        }
        if (!res_var.empty()) {
            state.set(res_var, std::to_string(res.exit_code));
        } else if (res.exit_code != 0) {
            throw_error(loc, "execute_process failed with exit code " + std::to_string(res.exit_code));
        }
    }

    /// @brief Interpret `file(MAKE_DIRECTORY|READ|WRITE ...)`.
    /// @param loc Command source location.
    /// @param args Expanded command arguments.
    /// @param state Active variable scope store.
    /// @satisfies REQ-VL-012
    static void handle_file(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        ScriptState& state)
    {
        if (args.empty()) {
            throw_error(loc, "file requires a subcommand");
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
                throw_error(loc, "file(READ) requires <filename> <variable>");
            }
            state.set(args[2].text, HostDiscovery::read_file(args[1].text, args[1].loc));
            return;
        }
        if (sub == "WRITE") {
            if (args.size() < 2) {
                throw_error(loc, "file(WRITE) requires <filename> [contents...]");
            }
            std::string content;
            for (std::size_t i = 2; i < args.size(); ++i) {
                content.append(args[i].text);
            }
            HostDiscovery::write_file(args[1].text, content, args[1].loc);
            return;
        }
        throw_error(args[0].loc, "unsupported file subcommand '" + sub + "'");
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
    static void handle_add_test(
        const ast::SourceLocation& loc,
        const std::vector<ExpandedArg>& args,
        Project& project,
        std::unordered_set<std::string>& test_names)
    {
        TestSpec spec;
        spec.loc = loc;
        enum class Section : uint8_t {
            None,
            Name,
            Command,
            WorkingDir,
        };
        Section section = Section::None;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "NAME") {
                    section = Section::Name;
                    continue;
                }
                if (tok == "COMMAND") {
                    section = Section::Command;
                    continue;
                }
                if (tok == "WORKING_DIRECTORY") {
                    section = Section::WorkingDir;
                    continue;
                }
            }
            if (section == Section::Name) {
                spec.name = tok;
                section = Section::None;
            } else if (section == Section::Command) {
                spec.command.push_back(tok);
            } else if (section == Section::WorkingDir) {
                spec.working_directory = tok;
                section = Section::None;
            } else {
                throw_error(args[i].loc, "unexpected argument '" + tok + "' in add_test");
            }
        }
        if (spec.name.empty() || spec.command.empty()) {
            throw_error(loc, "add_test requires NAME and COMMAND");
        }
        if (!test_names.insert(spec.name).second) {
            throw_error(loc, "duplicate test name '" + spec.name + "'");
        }
        project.tests.push_back(std::move(spec));
    }

    /// @brief Verify that every declared target source file exists or is generated.
    /// @param project `Project` model to check.
    /// @param generated Set of generated source paths exempt from disk checks.
    /// @satisfies REQ-VL-010
    void verify_sources(const Project& project, const std::unordered_set<std::string>& generated) const
    {
        for (const auto& target : project.targets) {
            for (const auto& src : target.sources) {
                if (generated.contains(src)) {
                    continue;
                }
                const std::filesystem::path src_path(src);
                const std::filesystem::path full_path = src_path.is_absolute() ? src_path : (project_root_ / src_path);
                if (!std::filesystem::exists(full_path)) {
                    throw_error(target.loc, "missing source file '" + src + "' for target '" + target.name + "'");
                }
            }
        }
    }

    /// @brief Check target dependency graph acyclicity and assign topological ranks.
    /// @param project `Project` model to validate.
    /// @satisfies REQ-VL-011
    static void validate_acyclic_graph(Project& project)
    {
        const std::size_t n = project.targets.size();
        std::unordered_map<std::string_view, std::size_t> name_to_idx;
        name_to_idx.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            name_to_idx[project.targets[i].name] = i;
        }

        std::vector<std::vector<std::size_t>> adj(n);
        std::vector<std::size_t> in_degree(n, 0);

        for (std::size_t i = 0; i < n; ++i) {
            for (const auto& link : project.targets[i].links) {
                const auto it = name_to_idx.find(link);
                if (it == name_to_idx.end()) {
                    continue;
                }
                const std::size_t dep_idx = it->second;
                if (dep_idx == i) {
                    throw_error(project.targets[i].loc, "cyclic dependency on self for target '" + project.targets[i].name + "'");
                }
                adj[dep_idx].push_back(i);
                ++in_degree[i];
            }
        }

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
                    throw_error(
                        project.targets[i].loc,
                        "dependency cycle involving target '" + project.targets[i].name + "'");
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
