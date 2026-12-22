#pragma once

#include "valiant/ast/ast.hpp"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <queue>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace valiant::model {

/// @brief Number of `CMake` commands supported in `Valiant` v1.
/// @satisfies REQ-VL-012
inline constexpr std::size_t kSupportedCommandCount = ast::kSupportedCommandCount;

/// @brief Supported v1 build target types.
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

/// @brief Programming languages supported in `Valiant` v1.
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
    /// @brief Private and public include directories for this target.
    /// @satisfies REQ-VL-009
    std::vector<std::string> include_dirs;
    /// @brief Public include directories propagated to dependents.
    /// @satisfies REQ-VL-009
    std::vector<std::string> public_include_dirs;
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
    /// @brief Enabled programming languages.
    /// @satisfies REQ-VL-012
    std::vector<EnabledLanguage> languages { EnabledLanguage::C, EnabledLanguage::CXX };
    /// @brief Registered build targets in declaration order.
    /// @satisfies REQ-VL-008
    std::vector<Target> targets;
    /// @brief Directed internal dependency edges between targets.
    /// @satisfies REQ-VL-011
    std::vector<TargetDependencyEdge> dependency_edges;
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
};

/// @brief Phase 2 command interpreter, target registry, and `DAG` validator.
/// @satisfies REQ-VL-012
class ProjectModelBuilder {
public:
    /// @brief Construct a `ProjectModelBuilder` rooted at `project_root`.
    /// @param project_root Root directory for relative source path checks.
    /// @param generated_sources Optional set of generated source paths.
    /// @satisfies REQ-VL-010
    explicit ProjectModelBuilder(
        std::filesystem::path project_root = ".",
        std::unordered_set<std::string> generated_sources = { })
        : project_root_(std::move(project_root))
        , generated_sources_(std::move(generated_sources))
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

        for (const auto& cmd : file.commands) {
            const std::string lower = to_lower(cmd.name);
            if (lower == "cmake_minimum_required") {
                handle_cmake_minimum_required(cmd, project);
            } else if (lower == "project") {
                handle_project(cmd, project);
            } else if (lower == "add_executable") {
                handle_add_executable(cmd, project);
            } else if (lower == "add_library") {
                handle_add_library(cmd, project);
            } else if (lower == "target_link_libraries") {
                handle_target_link_libraries(cmd, project);
            } else if (lower == "target_include_directories") {
                handle_target_include_directories(cmd, project);
            } else {
                throw_error(cmd.loc, "unsupported command '" + cmd.name + "'");
            }
        }

        verify_sources(project);
        validate_acyclic_graph(project);
        return project;
    }

private:
    /// @brief Convert an ASCII string to lowercase.
    /// @param s Input string view.
    /// @return Lowercase string.
    /// @satisfies REQ-VL-012
    static std::string to_lower(std::string_view s)
    {
        std::string out;
        out.reserve(s.size());
        for (const char c : s) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return out;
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
    /// @param cmd Command `AST` node.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_cmake_minimum_required(const ast::Command& cmd, Project& project)
    {
        if (cmd.args.size() < 2 || cmd.args[0].text() != "VERSION") {
            throw_error(cmd.loc, "cmake_minimum_required requires VERSION <ver>");
        }
        if (cmd.args.size() > 3 || (cmd.args.size() == 3 && cmd.args[2].text() != "FATAL_ERROR")) {
            throw_error(cmd.args[2].loc, "unexpected argument '" + cmd.args[2].text() + "' in cmake_minimum_required");
        }
        project.minimum_required_version = cmd.args[1].text();
    }

    /// @brief Interpret `project` and record name, version, and languages.
    /// @param cmd Command `AST` node.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-012
    static void handle_project(const ast::Command& cmd, Project& project)
    {
        if (cmd.args.empty()) {
            throw_error(cmd.loc, "project requires a project name");
        }
        project.name = cmd.args[0].text();

        bool reading_langs = false;
        bool saw_languages = false;
        std::vector<EnabledLanguage> explicit_langs;
        for (std::size_t i = 1; i < cmd.args.size(); ++i) {
            const std::string& tok = cmd.args[i].text();
            if (tok == "VERSION") {
                reading_langs = false;
                if (i + 1 >= cmd.args.size()) {
                    throw_error(cmd.args[i].loc, "project VERSION requires a value");
                }
                project.version = cmd.args[++i].text();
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
                    throw_error(cmd.args[i].loc, "unsupported language '" + tok + "'");
                }
            } else {
                throw_error(cmd.args[i].loc, "unexpected project argument '" + tok + "'");
            }
        }
        if (saw_languages) {
            project.languages = std::move(explicit_langs);
        }
    }

    /// @brief Register an executable `Target` from `add_executable`.
    /// @param cmd Command `AST` node.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-008
    static void handle_add_executable(const ast::Command& cmd, Project& project)
    {
        if (cmd.args.size() < 2) {
            throw_error(cmd.loc, "add_executable requires a target name and at least one source");
        }
        const std::string& name = cmd.args[0].text();
        if (project.find_target(name) != nullptr) {
            throw_error(cmd.loc, "duplicate target name '" + name + "'");
        }
        Target target;
        target.name = name;
        target.type = TargetType::Executable;
        target.loc = cmd.loc;
        for (std::size_t i = 1; i < cmd.args.size(); ++i) {
            target.sources.push_back(cmd.args[i].text());
        }
        project.targets.push_back(std::move(target));
    }

    /// @brief Register a static or shared library `Target` from `add_library`.
    /// @param cmd Command `AST` node.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-008
    static void handle_add_library(const ast::Command& cmd, Project& project)
    {
        if (cmd.args.size() < 2) {
            throw_error(cmd.loc, "add_library requires a target name and at least one source");
        }
        const std::string& name = cmd.args[0].text();
        if (project.find_target(name) != nullptr) {
            throw_error(cmd.loc, "duplicate target name '" + name + "'");
        }

        Target target;
        target.name = name;
        target.type = TargetType::StaticLibrary;
        target.loc = cmd.loc;

        std::size_t src_start = 1;
        const std::string& maybe_type = cmd.args[1].text();
        if (maybe_type == "STATIC") {
            target.type = TargetType::StaticLibrary;
            src_start = 2;
        } else if (maybe_type == "SHARED") {
            target.type = TargetType::SharedLibrary;
            src_start = 2;
        } else if (maybe_type == "INTERFACE" || maybe_type == "OBJECT" || maybe_type == "MODULE"
            || maybe_type == "ALIAS") {
            throw_error(cmd.args[1].loc, "unsupported library type '" + maybe_type + "'");
        }

        if (src_start >= cmd.args.size()) {
            throw_error(cmd.loc, "add_library '" + name + "' requires at least one source file");
        }
        for (std::size_t i = src_start; i < cmd.args.size(); ++i) {
            target.sources.push_back(cmd.args[i].text());
        }
        project.targets.push_back(std::move(target));
    }

    /// @brief Add link dependencies from `target_link_libraries`.
    /// @param cmd Command `AST` node.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-009
    static void handle_target_link_libraries(const ast::Command& cmd, Project& project)
    {
        if (cmd.args.empty()) {
            throw_error(cmd.loc, "target_link_libraries requires a target name");
        }
        const std::string& target_name = cmd.args[0].text();
        Target* target = project.find_target(target_name);
        if (target == nullptr) {
            throw_error(cmd.args[0].loc, "unknown target '" + target_name + "' in target_link_libraries");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < cmd.args.size(); ++i) {
            const std::string& tok = cmd.args[i].text();
            if (tok == "PRIVATE") {
                scope = VisibilityScope::Private;
                continue;
            }
            if (tok == "PUBLIC" || tok == "INTERFACE") {
                scope = VisibilityScope::Public;
                continue;
            }
            target->links.push_back(tok);
            if (scope == VisibilityScope::Public) {
                target->public_links.push_back(tok);
            }
            project.dependency_edges.push_back(TargetDependencyEdge { target_name, tok, scope });
        }
    }

    /// @brief Add include directories from `target_include_directories`.
    /// @param cmd Command `AST` node.
    /// @param project Target `Project` model.
    /// @satisfies REQ-VL-009
    static void handle_target_include_directories(const ast::Command& cmd, Project& project)
    {
        if (cmd.args.empty()) {
            throw_error(cmd.loc, "target_include_directories requires a target name");
        }
        const std::string& target_name = cmd.args[0].text();
        Target* target = project.find_target(target_name);
        if (target == nullptr) {
            throw_error(cmd.args[0].loc, "unknown target '" + target_name + "' in target_include_directories");
        }

        VisibilityScope scope = VisibilityScope::Private;
        for (std::size_t i = 1; i < cmd.args.size(); ++i) {
            const std::string& tok = cmd.args[i].text();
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
            target->include_dirs.push_back(tok);
            if (scope == VisibilityScope::Public) {
                target->public_include_dirs.push_back(tok);
            }
        }
    }

    /// @brief Verify that every declared target source file exists or is generated.
    /// @param project `Project` model to check.
    /// @satisfies REQ-VL-010
    void verify_sources(const Project& project) const
    {
        for (const auto& target : project.targets) {
            for (const auto& src : target.sources) {
                if (generated_sources_.contains(src)) {
                    continue;
                }
                const std::filesystem::path full_path = project_root_ / src;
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
    /// @brief Set of generated source paths exempt from disk checks.
    /// @satisfies REQ-VL-010
    std::unordered_set<std::string> generated_sources_;
};

} // namespace valiant::model
