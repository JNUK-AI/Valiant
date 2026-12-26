#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/project_model.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace valiant::codegen {

/// @brief Canonical source and build path bundle shared across emission helpers.
/// @satisfies REQ-VL-013
struct EmitPaths {
    /// @brief Canonical source root path.
    /// @satisfies REQ-VL-013
    std::filesystem::path abs_src;
    /// @brief Canonical build root path.
    /// @satisfies REQ-VL-013
    std::filesystem::path abs_build;
    /// @brief Relative path from build directory to source directory.
    /// @satisfies REQ-VL-013
    std::filesystem::path src_from_build;
};

/// @brief Path validation, escaping, and naming helpers for `POSIX.1-2024` `Makefile` emission.
/// @satisfies REQ-VL-016
class MakefilePaths {
public:
    /// @brief Return the output artefact filename for a `Target`.
    /// @param target Target model descriptor.
    /// @return Artefact filename relative to the `Makefile` directory.
    /// @satisfies REQ-VL-016
    static std::string artifact_name(const model::Target& target)
    {
        switch (target.type) {
        case model::TargetType::Executable:
            return target.name;
        case model::TargetType::StaticLibrary:
            return "lib" + target.name + ".a";
        case model::TargetType::SharedLibrary:
            return "lib" + target.name + ".so";
        default:
            return target.name;
        }
    }

    /// @brief Encode one path segment so parent hops and `__`-prefixed names stay distinct.
    /// @param seg Normalised single path segment.
    /// @return Collision-free encoded segment string.
    /// @satisfies REQ-VL-016
    static std::string encode_object_segment(const std::string& seg)
    {
        if (seg == "..") {
            return "__up__";
        }
        if (seg.starts_with("__")) {
            return "_" + seg;
        }
        return seg;
    }

    /// @brief Map a target name and source path to a collision-free `build/` object path.
    /// @param target_name Target identifier.
    /// @param source_path Source file path (relative or absolute).
    /// @return Object file path contained strictly under `build/<target>/`.
    /// @satisfies REQ-VL-016
    static std::string object_path_for(std::string_view target_name, std::string_view source_path)
    {
        const std::filesystem::path norm = std::filesystem::path(source_path).lexically_normal();
        std::filesystem::path sanitized;
        if (norm.is_absolute()) {
            sanitized /= "__abs__";
            if (norm.has_root_name() && !norm.root_name().empty()) {
                sanitized /= ("__root_" + macro_prefix(norm.root_name().string()));
            }
        }
        for (const std::filesystem::path& part : norm) {
            if ((part == norm.root_name()) || (part == norm.root_directory())) {
                continue;
            }
            const std::string s = part.generic_string();
            if (s.empty() || (s == ".")) {
                continue;
            }
            sanitized /= encode_object_segment(s);
        }
        sanitized += ".o";
        return (std::filesystem::path("build") / macro_prefix(target_name) / sanitized).generic_string();
    }

    /// @brief Return whether a source file path has a supported `C`, `C++`, or `ASM` extension.
    /// @param source_path Source file path to inspect.
    /// @return `true` for `.c`, `.cpp`, `.s`, or `.S` extensions.
    /// @satisfies REQ-VL-017
    static bool is_supported_source(std::string_view source_path)
    {
        const std::string ext = std::filesystem::path(source_path).extension().string();
        return (ext == ".c") || (ext == ".cpp") || (ext == ".s") || (ext == ".S");
    }

    /// @brief Quote an arbitrary argument token safely for `POSIX.1-2024` `make` recipes.
    /// @param raw Argument text to escape.
    /// @return Shell-quoted and `make`-escaped argument token.
    /// @satisfies REQ-VL-022
    static std::string shell_quote(std::string_view raw)
    {
        std::string escaped;
        escaped.reserve(raw.size());
        bool safe = !raw.empty();
        for (const char c : raw) {
            if (c == '$') {
                escaped.append("$$");
                safe = false;
                continue;
            }
            escaped.push_back(c);
            if (!is_safe_shell_char(c)) {
                safe = false;
            }
        }
        if (safe) {
            return escaped;
        }
        std::string quoted;
        quoted.reserve(escaped.size() + 2);
        quoted.push_back('\'');
        for (const char c : escaped) {
            if (c == '\'') {
                quoted.append("'\\''");
            } else {
                quoted.push_back(c);
            }
        }
        quoted.push_back('\'');
        return quoted;
    }

    /// @brief Return whether `c` is safe unquoted inside a `POSIX` shell token.
    /// @param c Character to inspect.
    /// @return `true` when `c` needs no shell quoting.
    /// @satisfies REQ-VL-022
    static bool is_safe_shell_char(char c) noexcept
    {
        return (std::isalnum(static_cast<unsigned char>(c)) != 0)
            || (std::string_view("_./:=+-").find(c) != std::string_view::npos);
    }
    /// @brief Return whether a source file path is a `C` source.
    /// @param source_path Source file path to inspect.
    /// @return `true` when the extension equals `.c`.
    /// @satisfies REQ-VL-017
    static bool is_c_source(std::string_view source_path)
    {
        return std::filesystem::path(source_path).extension() == ".c";
    }

    /// @brief Return whether a source file path is a `C++` source.
    /// @param source_path Source file path to inspect.
    /// @return `true` when the extension equals `.cpp`.
    /// @satisfies REQ-VL-017
    static bool is_cxx_source(std::string_view source_path)
    {
        return std::filesystem::path(source_path).extension() == ".cpp";
    }

    /// @brief Return whether a source file path is an `ASM` source.
    /// @param source_path Source file path to inspect.
    /// @return `true` when the extension equals `.s` or `.S`.
    /// @satisfies REQ-VL-017
    static bool is_asm_source(std::string_view source_path)
    {
        const std::string ext = std::filesystem::path(source_path).extension().string();
        return (ext == ".s") || (ext == ".S");
    }

    /// @brief Return true when `c` is safe inside a `POSIX.1-2024` `Make` path token.
    /// @param c Character to inspect.
    /// @return `true` for ASCII alphanumerics and safe path punctuation.
    /// @satisfies REQ-VL-016
    static bool is_safe_make_path_char(char c) noexcept
    {
        return (std::isalnum(static_cast<unsigned char>(c)) != 0)
            || (std::string_view("_./+@~,-").find(c) != std::string_view::npos);
    }

    /// @brief Reject empty or metacharacter-bearing `Make` target and prerequisite tokens.
    /// @param loc Source location for error diagnostics.
    /// @param token Path or symbol emitted into `Makefile` rule syntax.
    /// @param role Diagnostic label describing the token purpose.
    /// @satisfies REQ-VL-016
    static void validate_make_token(const ast::SourceLocation& loc, std::string_view token, std::string_view role)
    {
        if (token.empty()) {
            throw std::runtime_error(loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column)
                + ": empty " + std::string(role) + " path in Makefile emission");
        }
        for (const char c : token) {
            if (!is_safe_make_path_char(c)) {
                throw std::runtime_error(loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column)
                    + ": unsupported character in " + std::string(role) + " '" + std::string(token) + "'");
            }
        }
    }

    /// @brief Return true when a path contains any `.` or `..` segment.
    /// @param p Path object to inspect component by component.
    /// @return `true` when any component equals `.` or `..`.
    /// @satisfies REQ-VL-016
    static bool has_dot_or_parent_segment(const std::filesystem::path& p) noexcept
    {
        for (const std::filesystem::path& part : p) {
            const std::string seg = part.generic_string();
            if ((seg == ".") || (seg == "..")) {
                return true;
            }
        }
        return false;
    }

    /// @brief Return true when a normalised path stays strictly contained inside `build_dir`.
    /// @param norm Normalised path string to verify.
    /// @return `true` when relative and free of `.`, `..`, and reserved prefixes.
    /// @satisfies REQ-VL-016
    static bool is_contained_rel_path(std::string_view norm) noexcept
    {
        if (norm.empty() || norm.starts_with('/') || norm.ends_with('/')) {
            return false;
        }
        const std::filesystem::path p(norm);
        if (p.is_absolute() || p.has_root_name() || p.has_root_directory()) {
            return false;
        }
        if (has_dot_or_parent_segment(p)) {
            return false;
        }
        return (norm != "Makefile") && (norm != "build") && !norm.starts_with("build/");
    }

    /// @brief Accumulator state used while traversing transitive link dependencies.
    /// @satisfies REQ-VL-014
    struct LinkTraversalState {
        /// @brief Discovered internal targets.
        /// @satisfies REQ-VL-014
        std::vector<const model::Target*> internal;
        /// @brief Discovered external library flags.
        /// @satisfies REQ-VL-014
        std::vector<std::string> external;
        /// @brief Deduplication set for internal targets.
        /// @satisfies REQ-VL-014
        std::unordered_set<std::string> seen_internal;
        /// @brief Deduplication set for external libraries.
        /// @satisfies REQ-VL-014
        std::unordered_set<std::string> seen_external;
        /// @brief Breadth-first traversal queue.
        /// @satisfies REQ-VL-014
        std::queue<const model::Target*> work;
    };

    /// @brief Record one batch of link items into traversal state.
    /// @param project `Project` model.
    /// @param items Link item identifiers to inspect.
    /// @param state Mutable traversal state.
    /// @satisfies REQ-VL-014
    static void enqueue_link_items(
        const model::Project& project, const std::vector<std::string>& items, LinkTraversalState& state)
    {
        for (const std::string& item : items) {
            const model::Target* dep = project.find_target(item);
            if (dep != nullptr) {
                if (state.seen_internal.insert(item).second) {
                    state.internal.push_back(dep);
                    state.work.push(dep);
                }
                continue;
            }
            const model::ImportedTarget* imp = project.find_imported_target(item);
            if (imp != nullptr) {
                for (const std::string& lib : imp->links) {
                    if (state.seen_external.insert(lib).second) {
                        state.external.push_back(lib);
                    }
                }
                continue;
            }
            if (state.seen_external.insert(item).second) {
                state.external.push_back(item);
            }
        }
    }

    /// @brief Collect transitive internal and external link items in link order.
    /// @param project `Project` model.
    /// @param target Root target to resolve links for.
    /// @return Ordered list of link items (consumers before dependencies).
    /// @satisfies REQ-VL-014
    static std::vector<std::string> collect_transitive_links(const model::Project& project, const model::Target& target)
    {
        LinkTraversalState state;
        enqueue_link_items(project, target.links, state);
        while (!state.work.empty()) {
            const model::Target* dep = state.work.front();
            state.work.pop();
            enqueue_link_items(
                project, dep->type == model::TargetType::StaticLibrary ? dep->links : dep->public_links, state);
        }

        std::sort(state.internal.begin(), state.internal.end(), [](const model::Target* a, const model::Target* b) {
            return (a->topo_order != b->topo_order) ? (a->topo_order > b->topo_order) : (a->name < b->name);
        });

        std::vector<std::string> result;
        result.reserve(state.internal.size() + state.external.size());
        for (const model::Target* dep : state.internal) {
            result.push_back(dep->name);
        }
        for (const std::string& ext : state.external) {
            result.push_back(ext);
        }
        return result;
    }

    /// @brief Collect unique include directories across target and transitive public links.
    /// @param project `Project` model.
    /// @param target Target to resolve includes for.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @return Ordered list of rebased include directories.
    /// @satisfies REQ-VL-014
    static std::vector<std::string> collect_target_includes(
        const model::Project& project, const model::Target& target, const std::filesystem::path& src_from_build)
    {
        std::vector<std::string> result;
        std::unordered_set<std::string> seen_dirs;
        const auto add_dir = [&](const std::string& dir) {
            const std::string rebased = rebase_path(dir, src_from_build);
            if (seen_dirs.insert(rebased).second) {
                result.push_back(rebased);
            }
        };

        for (const std::string& dir : target.include_dirs) {
            add_dir(dir);
        }
        for (const std::string& link : target.links) {
            const model::ImportedTarget* imp = project.find_imported_target(link);
            if (imp != nullptr) {
                for (const std::string& dir : imp->include_dirs) {
                    add_dir(dir);
                }
            }
        }
        for (const std::string& link : collect_transitive_links(project, target)) {
            const model::Target* dep = project.find_target(link);
            if (dep != nullptr) {
                for (const std::string& dir : dep->public_include_dirs) {
                    add_dir(dir);
                }
            }
        }
        return result;
    }

    /// @brief Validate names, artefacts, tokens, and object uniqueness for one target.
    /// @param project `Project` model under generation.
    /// @param target Target descriptor to verify.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-016
    static void validate_single_target_paths(
        const model::Project& project, const model::Target& target, const EmitPaths& paths)
    {
        if (!model::ProjectModelBuilder::is_valid_target_name(target.name)) {
            throw std::runtime_error(target.loc.file + ":" + std::to_string(target.loc.line) + ":"
                + std::to_string(target.loc.column) + ": invalid or reserved target name '" + target.name + "'");
        }
        const std::string art = artifact_name(target);
        if ((!is_contained_rel_path(art)) || (art.find('/') != std::string::npos)) {
            throw std::runtime_error(target.loc.file + ":" + std::to_string(target.loc.line) + ":"
                + std::to_string(target.loc.column) + ": artefact escapes build directory: '" + art + "'");
        }
        validate_make_token(target.loc, art, "artefact");
        std::unordered_set<std::string> seen_objects;
        for (const std::string& src : target.sources) {
            validate_make_token(target.loc, rebase_path(src, paths.src_from_build), "source");
            const std::string obj = object_path_for(target.name, src);
            validate_make_token(target.loc, obj, "object");
            if (!seen_objects.insert(obj).second) {
                throw std::runtime_error(target.loc.file + ":" + std::to_string(target.loc.line) + ":"
                    + std::to_string(target.loc.column) + ": duplicate object path '" + obj + "' in target '"
                    + target.name + "'");
            }
        }
        for (const std::string& inc : collect_target_includes(project, target, paths.src_from_build)) {
            validate_make_token(target.loc, inc, "include directory");
        }
        for (const std::string& hdr : target.header_deps) {
            validate_make_token(target.loc, normalize_make_path(hdr, project, paths), "header dependency");
        }
    }

    /// @brief Validate all target names, artefacts, and rule paths before emission.
    /// @param project `Project` model under generation.
    /// @param targets Targets sorted in topological order.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-016
    static void validate_project_paths(
        const model::Project& project, const std::vector<const model::Target*>& targets, const EmitPaths& paths)
    {
        for (const model::Target* target : targets) {
            validate_single_target_paths(project, *target, paths);
        }
        validate_custom_paths(project, paths);
    }

    /// @brief Validate custom target names, custom command outputs, and dependencies.
    /// @param project `Project` model under generation.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-016
    static void validate_custom_paths(const model::Project& project, const EmitPaths& paths)
    {
        for (const model::CustomTarget& ct : project.custom_targets) {
            if (!model::ProjectModelBuilder::is_valid_target_name(ct.name)) {
                throw std::runtime_error(ct.loc.file + ":" + std::to_string(ct.loc.line) + ":"
                    + std::to_string(ct.loc.column) + ": invalid or reserved custom target name '" + ct.name + "'");
            }
            validate_make_token(ct.loc, ct.name, "custom target");
            for (const std::string& dep : ct.depends) {
                validate_make_token(ct.loc, normalize_make_path(dep, project, paths), "custom target dependency");
            }
        }
        for (const model::CustomCommand& cc : project.custom_commands) {
            for (const std::string& raw_out : cc.outputs) {
                const std::string norm = normalize_make_path(raw_out, project, paths);
                if (!is_contained_rel_path(norm)) {
                    throw std::runtime_error(cc.loc.file + ":" + std::to_string(cc.loc.line) + ":"
                        + std::to_string(cc.loc.column) + ": custom output escapes build directory: '" + norm + "'");
                }
                validate_make_token(cc.loc, norm, "custom output");
            }
            for (const std::string& dep : cc.depends) {
                validate_make_token(cc.loc, normalize_make_path(dep, project, paths), "custom command dependency");
            }
        }
    }

    /// @brief Encode a target name bijectively into a valid `Make` macro prefix.
    /// @param name Target identifier.
    /// @return Collision-free macro-safe prefix string.
    /// @satisfies REQ-VL-013
    static std::string macro_prefix(std::string_view name)
    {
        static constexpr char kHex[] = "0123456789abcdef";
        std::string out;
        out.reserve(name.size() * 2);
        for (const char c : name) {
            const unsigned char uc = static_cast<unsigned char>(c);
            if (std::isalnum(uc) != 0) {
                out.push_back(c);
            } else if (c == '_') {
                out.append("__");
            } else if (c == '-') {
                out.append("_d");
            } else if (c == '+') {
                out.append("_p");
            } else if (c == '.') {
                out.append("_t");
            } else {
                out.append("_x");
                out.push_back(kHex[(static_cast<unsigned int>(uc) >> 4U) & 0x0FU]);
                out.push_back(kHex[static_cast<unsigned int>(uc) & 0x0FU]);
            }
        }
        return out;
    }

    /// @brief Rebase a relative source or include path relative to the build directory.
    /// @param rel_path Path relative to the source directory.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @return Path relative to the build directory.
    /// @satisfies REQ-VL-016
    static std::string rebase_path(std::string_view rel_path, const std::filesystem::path& src_from_build)
    {
        const std::filesystem::path p = std::filesystem::path(rel_path).lexically_normal();
        if (p.is_absolute() || src_from_build.empty()) {
            return p.generic_string();
        }
        return (src_from_build / p).lexically_normal().generic_string();
    }

    /// @brief Normalise a custom rule output or dependency path relative to `build_dir`.
    /// @param raw_path Raw path or target name.
    /// @param project `Project` model context.
    /// @param paths Source and build directory path bundle.
    /// @return Normalised `Makefile` path or target name.
    /// @satisfies REQ-VL-022
    static std::string normalize_make_path(
        std::string_view raw_path, const model::Project& project, const EmitPaths& paths)
    {
        for (const model::CustomTarget& ct : project.custom_targets) {
            if (ct.name == raw_path) {
                return ct.name;
            }
        }
        const model::Target* target = project.find_target(raw_path);
        if (target != nullptr) {
            return artifact_name(*target);
        }
        const std::filesystem::path p = std::filesystem::path(raw_path).lexically_normal();
        if (p.is_absolute()) {
            const std::filesystem::path rel_build = p.lexically_relative(paths.abs_build).lexically_normal();
            if (!rel_build.empty() && rel_build != "." && !has_dot_or_parent_segment(rel_build)) {
                return rel_build.generic_string();
            }
            const std::filesystem::path rel_src = p.lexically_relative(paths.abs_src).lexically_normal();
            if (!rel_src.empty() && rel_src != "." && !has_dot_or_parent_segment(rel_src)) {
                return rebase_path(rel_src.generic_string(), paths.src_from_build);
            }
        }
        return p.generic_string();
    }
};

} // namespace valiant::codegen
