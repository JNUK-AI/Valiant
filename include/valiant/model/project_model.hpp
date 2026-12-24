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
        for (std::size_t i = 0; i < targets.size(); ++i) {
            if (targets[i].name == target_name) {
                return &targets[i];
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
        for (const Target& target : targets) {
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
        for (const ImportedTarget& imported : imported_targets) {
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
        for (const CustomTarget& ct : custom_targets) {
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
    explicit ProjectModelBuilder(std::filesystem::path project_root = ".",
        std::unordered_set<std::string> generated_sources = {}, std::filesystem::path build_dir = {},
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
    Project build(const ast::File& file, const std::vector<std::pair<std::string, std::string>>& defines = {}) const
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
        for (const std::pair<std::string, std::string>& kv : defines) {
            state.set_global(kv.first, kv.second);
            sync_standard_variable(kv.first, kv.second, project);
        }

        std::unordered_map<std::string, FunctionDef> functions;
        std::unordered_set<std::string> custom_outputs;
        std::unordered_set<std::string> test_names;
        std::unordered_set<std::string> dynamic_generated = generated_sources_;
        EvalContext ctx { state, functions, project, custom_outputs, test_names, dynamic_generated, abs_src, 0, 0, 0 };

        execute_commands(file.commands, 0, file.commands.size(), ctx);

        verify_sources(project, dynamic_generated);
        validate_acyclic_graph(project);
        return project;
    }

    /// @brief Execute a standalone `CMake` script file in `-P` mode.
    /// @param file Parsed script `File` `AST` node.
    /// @param defines Initial command-line `-D` variable definitions.
    /// @satisfies REQ-VL-025
    void run_script(const ast::File& file, const std::vector<std::pair<std::string, std::string>>& defines = {}) const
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

    /// @brief Return true when `name` matches a reserved `Makefile` lifecycle target.
    /// @param name Candidate target name.
    /// @return `true` for reserved lifecycle names.
    /// @satisfies REQ-VL-008
    static bool is_reserved_target_name(std::string_view name) noexcept
    {
        return name == "all" || name == "clean" || name == "test" || name == "install" || name == "uninstall"
            || name == "build" || name == "help";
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
        if (std::isalnum(first) == 0 && name.front() != '_') {
            return false;
        }
        for (const char c : name) {
            const unsigned char uc = static_cast<unsigned char>(c);
            if (std::isalnum(uc) == 0 && std::string_view("_.-+").find(c) == std::string_view::npos) {
                return false;
            }
        }
        return true;
    }

private:
    /// @brief Shared mutable context passed through recursive command evaluation.
    /// @satisfies REQ-VL-012
    struct EvalContext {
        /// @brief Active variable scope store.
        /// @satisfies REQ-VL-012
        ScriptState& state;
        /// @brief Registered user-defined function map.
        /// @satisfies REQ-VL-012
        std::unordered_map<std::string, FunctionDef>& functions;
        /// @brief Target `Project` model under construction.
        /// @satisfies REQ-VL-012
        Project& project;
        /// @brief Seen custom command output paths.
        /// @satisfies REQ-VL-012
        std::unordered_set<std::string>& custom_outputs;
        /// @brief Seen test names.
        /// @satisfies REQ-VL-012
        std::unordered_set<std::string>& test_names;
        /// @brief Generated source paths exempt from disk checks.
        /// @satisfies REQ-VL-012
        std::unordered_set<std::string>& dynamic_generated;
        /// @brief Absolute root project source directory.
        /// @satisfies REQ-VL-012
        std::filesystem::path abs_src;
        /// @brief Current include nesting depth.
        /// @satisfies REQ-VL-012
        std::size_t include_depth = 0;
        /// @brief Current function call depth.
        /// @satisfies REQ-VL-012
        std::size_t call_depth = 0;
        /// @brief Current subdirectory nesting depth.
        /// @satisfies REQ-VL-012
        std::size_t subdir_depth = 0;
    };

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
                throw_error(cmd.loc, "unmatched '" + cmd.name + "'");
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
        return lower == "endfunction" || lower == "endforeach" || lower == "elseif" || lower == "else"
            || lower == "endif";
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
        throw_error(cmd.loc, "unsupported command '" + cmd.name + "'");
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
            handle_cmake_minimum_required(loc, args, ctx.project);
        } else if (lower == "project") {
            handle_project(loc, args, ctx.state, ctx.project, ctx.subdir_depth);
        } else if (lower == "add_executable") {
            handle_add_executable(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else if (lower == "add_library") {
            handle_add_library(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else if (lower == "target_link_libraries") {
            handle_target_link_libraries(loc, args, ctx.project);
        } else if (lower == "target_include_directories") {
            handle_target_include_directories(loc, args, ctx.state, ctx.project, ctx.abs_src);
        } else if (lower == "target_compile_options") {
            handle_target_compile_options(loc, args, ctx.project);
        } else if (lower == "target_compile_features") {
            handle_target_compile_features(loc, args, ctx.project);
        } else if (lower == "set_source_files_properties") {
            handle_set_source_files_properties(loc, args, ctx.state, ctx.project, ctx.abs_src);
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
            handle_option(loc, args, ctx.state);
        } else if (lower == "set") {
            handle_set(loc, args, ctx.state, ctx.project);
        } else if (lower == "list") {
            handle_list(loc, args, ctx.state);
        } else if (lower == "string") {
            handle_string(loc, args, ctx.state);
        } else if (lower == "math") {
            handle_math(loc, args, ctx.state);
        } else if (lower == "message") {
            handle_message(loc, args);
        } else if (lower == "get_filename_component") {
            handle_get_filename_component(loc, args, ctx.state);
        } else if (lower == "cmake_parse_arguments") {
            handle_cmake_parse_arguments(loc, args, ctx.state);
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
            handle_add_custom_command(loc, args, ctx);
        } else if (lower == "add_custom_target") {
            handle_add_custom_target(loc, args, ctx.project);
        } else if (lower == "find_package") {
            handle_find_package(loc, args, ctx.state, ctx.project);
        } else if (lower == "find_program") {
            handle_find_program(loc, args, ctx.state);
        } else if (lower == "configure_file") {
            handle_configure_file(loc, args, ctx.state);
        } else if (lower == "execute_process") {
            handle_execute_process(loc, args, ctx.state);
        } else if (lower == "file") {
            handle_file(loc, args, ctx.state);
        } else if (lower == "enable_testing") {
            handle_enable_testing(ctx.project);
        } else if (lower == "add_test") {
            handle_add_test(loc, args, ctx.project, ctx.test_names);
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
            throw_error(loc, "maximum function call depth exceeded for '" + def.name + "'");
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
        if (const std::optional<std::string> list_dir = ctx.state.get("CMAKE_CURRENT_LIST_DIR")) {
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
        const std::size_t end_idx = ScriptState::find_matching_end(cmds, start, "foreach", "endforeach");
        const std::vector<ExpandedArg> args = ctx.state.expand_args(cmds[start].args);
        if (args.empty()) {
            throw_error(cmds[start].loc, "foreach requires a loop variable");
        }
        const std::string& loop_var = args[0].text;
        std::vector<std::string> items;
        if (args.size() >= 3 && args[1].text == "IN" && args[2].text == "LISTS") {
            for (std::size_t i = 3; i < args.size(); ++i) {
                if (const std::optional<std::string> val = ctx.state.get(args[i].text)) {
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
        std::size_t end_idx = start;
        const std::vector<IfBranchRange> branches = ScriptState::split_if_branches(cmds, start, end_idx);
        const auto target_exists = [&ctx](const std::string& name) { return ctx.project.has_any_target(name); };

        for (const IfBranchRange& branch : branches) {
            bool take = true;
            if (branch.condition_index.has_value()) {
                const ast::Command& header = cmds[*branch.condition_index];
                const std::vector<ExpandedArg> cond_args = ctx.state.expand_args(header.args);
                take = ctx.state.eval_if_condition(cond_args, target_exists, header.loc);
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
        const std::optional<std::string> prev_dir = ctx.state.get("CMAKE_CURRENT_LIST_DIR");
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
            throw_error(loc, "include requires a script path");
        }
        if (ctx.include_depth + 1 > kMaxIncludeDepth) {
            throw_error(loc, "maximum include nesting depth exceeded");
        }
        const std::string& raw_path = args[0].text;
        if (raw_path == "CTest") {
            if (!ctx.state.get("BUILD_TESTING").has_value()) {
                ctx.state.set_global("BUILD_TESTING", "ON");
            }
            if (ScriptState::is_truthy(ctx.state.get("BUILD_TESTING").value_or("OFF"))) {
                handle_enable_testing(ctx.project);
            }
            return;
        }
        bool optional = false;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i].text != "OPTIONAL") {
                throw_error(args[i].loc, "unsupported include option '" + args[i].text + "'");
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
            throw_error(loc, "included file not found: '" + target_path.string() + "'");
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
            throw_error(loc, "add_subdirectory requires a source directory");
        }
        if (ctx.subdir_depth + 1 > kMaxIncludeDepth) {
            throw_error(loc, "maximum subdirectory nesting depth exceeded");
        }
        const std::filesystem::path cur_src = ctx.state.get("CMAKE_CURRENT_SOURCE_DIR").value_or(".");
        const std::filesystem::path cur_bin = ctx.state.get("CMAKE_CURRENT_BINARY_DIR").value_or(".");
        const std::filesystem::path sub_src = resolve_dir_path(cur_src, args[0].text);
        const std::filesystem::path sub_bin = resolve_dir_path(cur_bin, args.size() >= 2 ? args[1].text : args[0].text);
        const std::filesystem::path cmake_file = sub_src / "CMakeLists.txt";
        if (!std::filesystem::exists(cmake_file)) {
            throw_error(loc, "subdirectory CMakeLists.txt not found: '" + cmake_file.string() + "'");
        }
        const std::string sub_text = HostDiscovery::read_file(cmake_file, loc);
        parser::Parser sub_parser(sub_text, cmake_file.generic_string());
        const ast::File sub_ast = sub_parser.parse();

        ctx.state.push_scope();
        ctx.state.set("CMAKE_CURRENT_SOURCE_DIR", sub_src.generic_string());
        ctx.state.set("CMAKE_CURRENT_BINARY_DIR", sub_bin.generic_string());
        ctx.state.set("CMAKE_CURRENT_LIST_DIR", sub_src.generic_string());
        ctx.state.set("CMAKE_CURRENT_LIST_FILE", cmake_file.generic_string());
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
        std::string_view raw, const ScriptState& state, const std::filesystem::path& abs_src)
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
    {
        if (args.size() < 2 || args[0].text != "VERSION") {
            throw_error(loc, "cmake_minimum_required requires VERSION <ver>");
        }
        if (args.size() > 3 || (args.size() == 3 && args[2].text != "FATAL_ERROR")) {
            throw_error(args[2].loc, "unexpected argument '" + args[2].text + "' in cmake_minimum_required");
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
        throw_error(loc, "unsupported language '" + tok + "'");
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
                if (++i >= args.size()) {
                    throw_error(args[i - 1].loc, "project VERSION requires a value");
                }
                if (subdir_depth == 0) {
                    project.version = args[i].text;
                }
            } else if (tok == "LANGUAGES") {
                reading_langs = true;
                saw_languages = true;
            } else if (reading_langs) {
                if (const std::optional<EnabledLanguage> lang = parse_project_language(tok, args[i].loc)) {
                    explicit_langs.push_back(*lang);
                }
            } else {
                throw_error(args[i].loc, "unexpected project argument '" + tok + "'");
            }
        }
        if (saw_languages && subdir_depth == 0) {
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
            throw_error(loc, "invalid or reserved target name '" + std::string(name) + "'");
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
            throw_error(loc, "add_executable requires a target name and at least one source");
        }
        const std::string& name = args[0].text;
        validate_target_name(args[0].loc, name);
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

    /// @brief Return whether `tok` is an unsupported `add_library` type keyword.
    /// @param tok Candidate library type token.
    /// @return `true` for `INTERFACE`, `OBJECT`, `MODULE`, or `ALIAS`.
    /// @satisfies REQ-VL-008
    static bool is_unsupported_library_type(std::string_view tok) noexcept
    {
        return tok == "INTERFACE" || tok == "OBJECT" || tok == "MODULE" || tok == "ALIAS";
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
            throw_error(loc, "add_library requires a target name and at least one source");
        }
        const std::string& name = args[0].text;
        validate_target_name(args[0].loc, name);
        if (project.has_any_target(name)) {
            throw_error(loc, "duplicate target name '" + name + "'");
        }

        Target target;
        target.name = name;
        target.type = TargetType::StaticLibrary;
        target.loc = loc;
        std::size_t src_start = 1;
        if (args[1].text == "STATIC" || args[1].text == "SHARED") {
            target.type = (args[1].text == "SHARED") ? TargetType::SharedLibrary : TargetType::StaticLibrary;
            src_start = 2;
        } else if (is_unsupported_library_type(args[1].text)) {
            throw_error(args[1].loc, "unsupported library type '" + args[1].text + "'");
        }

        for (std::size_t i = src_start; i < args.size(); ++i) {
            const std::string resolved = resolve_source_path(args[i].text, state, abs_src);
            (is_header_file(resolved) ? target.header_deps : target.sources).push_back(resolved);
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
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
    static void handle_target_include_directories(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args,
        const ScriptState& state, Project& project, const std::filesystem::path& abs_src)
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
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
    static void handle_set_source_files_properties(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args,
        const ScriptState& state, Project& project, const std::filesystem::path& abs_src)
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
    static void handle_option(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project)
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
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
        if (allow_output && tok == "OUTPUT") {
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
        if (tok == "VERBATIM" || (allow_output && tok == "APPEND")) {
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
                throw_error(loc, "duplicate custom command output '" + out + "'");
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
            section = CustomSection::None;
        } else if (section == CustomSection::WorkingDir) {
            meta.working_directory = arg.text;
            section = CustomSection::None;
        } else {
            throw_error(arg.loc, "unexpected argument '" + arg.text + "' in custom rule");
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
        cc.loc = loc;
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
            throw_error(loc, "add_custom_command requires at least one OUTPUT");
        }
        if (cc.commands.empty()) {
            throw_error(loc, "add_custom_command requires at least one COMMAND");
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
            throw_error(loc, "add_custom_target requires a target name");
        }
        CustomTarget ct;
        ct.name = args[0].text;
        ct.loc = loc;
        validate_target_name(args[0].loc, ct.name);
        if (project.has_any_target(ct.name)) {
            throw_error(loc, "duplicate target name '" + ct.name + "'");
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
        if (idx < args.size() && !args[idx].was_quoted && args[idx].text == "ALL") {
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
                throw_error(loc, "required package 'GTest' not found");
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
            handle_find_package_gtest(loc, required, state, project);
            return;
        }
        if (pkg == "Python3") {
            const std::optional<std::string> py = HostDiscovery::find_program({ "python3", "python" }, {});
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, ScriptState& state)
    {
        if (args.size() < 2) {
            throw_error(loc, "find_program requires a variable name and executable name");
        }
        const std::string& var = args[0].text;
        std::vector<std::string> names;
        std::vector<std::string> hints;
        bool required = false;
        bool reading_hints = false;

        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "NAMES") {
                    reading_hints = false;
                    continue;
                }
                if (tok == "HINTS" || tok == "PATHS") {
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
        const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, const ScriptState& state)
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
            if (!args[i].was_quoted && tok == "COMMAND") {
                reading_cmd = true;
                continue;
            }
            if (!args[i].was_quoted && tok == "OUTPUT_STRIP_TRAILING_WHITESPACE") {
                reading_cmd = false;
                opts.strip_out = true;
                continue;
            }
            if (!args[i].was_quoted && tok == "ERROR_STRIP_TRAILING_WHITESPACE") {
                reading_cmd = false;
                opts.strip_err = true;
                continue;
            }
            if (!args[i].was_quoted && i + 1 < args.size() && apply_exec_value_option(tok, args[i + 1].text, opts)) {
                reading_cmd = false;
                ++i;
                continue;
            }
            if (!reading_cmd) {
                throw_error(args[i].loc, "unexpected argument '" + tok + "' in execute_process");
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
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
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
        const ProcessResult res = HostDiscovery::execute_process(opts.cmd, opts.working_dir, loc);
        std::string stdout_val = res.stdout_text;
        std::string stderr_val = res.stderr_text;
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
            throw_error(loc, "execute_process failed with exit code " + std::to_string(res.exit_code));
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
    static void handle_add_test(const ast::SourceLocation& loc, const std::vector<ExpandedArg>& args, Project& project,
        std::unordered_set<std::string>& test_names)
    {
        TestSpec spec;
        spec.loc = loc;
        bool reading_cmd = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string& tok = args[i].text;
            if (!args[i].was_quoted) {
                if (tok == "COMMAND") {
                    reading_cmd = true;
                    continue;
                }
                if (i + 1 < args.size() && (tok == "NAME" || tok == "WORKING_DIRECTORY")) {
                    reading_cmd = false;
                    (tok == "NAME" ? spec.name : spec.working_directory) = args[++i].text;
                    continue;
                }
            }
            if (!reading_cmd) {
                throw_error(args[i].loc, "unexpected argument '" + tok + "' in add_test");
            }
            spec.command.push_back(tok);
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
        for (const Target& target : project.targets) {
            for (const std::string& src : target.sources) {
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
                    throw_error(project.targets[i].loc,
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
                    throw_error(
                        project.targets[i].loc, "dependency cycle involving target '" + project.targets[i].name + "'");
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
