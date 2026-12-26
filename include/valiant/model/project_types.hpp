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
        if ((find_target(target_name) != nullptr) || (find_imported_target(target_name) != nullptr)) {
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

/// @brief Throw a formatted `std::runtime_error` with `file:line:col` context.
/// @param loc Source location of the error.
/// @param message Diagnostic message.
/// @satisfies REQ-VL-008
[[noreturn]] inline void throw_model_error(const ast::SourceLocation& loc, const std::string& message)
{
    throw std::runtime_error(
        loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) + ": " + message);
}

} // namespace valiant::model
