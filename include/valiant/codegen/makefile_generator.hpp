#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/project_model.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace valiant::codegen {

/// @brief Number of source file extensions supported by `MakefileGenerator`.
/// @satisfies REQ-VL-017
inline constexpr std::size_t kSupportedSourceExtCount = ast::kSupportedSourceExtCount;

/// @brief Phase 3 `POSIX.1-2024` `Makefile` generator.
/// @satisfies REQ-VL-013
class MakefileGenerator {
public:
    /// @brief Generate a `POSIX.1-2024` `Makefile` string from a validated `Project`.
    /// @param project Validated Phase 2 `Project` model.
    /// @param source_dir Source directory containing `CMakeLists.txt`.
    /// @param build_dir Build directory receiving the generated `Makefile`.
    /// @return Complete `Makefile` text starting with `.POSIX:`.
    /// @satisfies REQ-VL-013
    std::string generate(const model::Project& project, const std::filesystem::path& source_dir = ".",
        const std::filesystem::path& build_dir = ".") const
    {
        const std::filesystem::path abs_src = std::filesystem::weakly_canonical(source_dir).lexically_normal();
        const std::filesystem::path abs_build = std::filesystem::weakly_canonical(build_dir).lexically_normal();
        std::filesystem::path src_from_build = std::filesystem::relative(abs_src, abs_build);
        if (src_from_build == ".") {
            src_from_build.clear();
        }

        std::vector<const model::Target*> ordered_targets;
        ordered_targets.reserve(project.targets.size());
        for (const model::Target& target : project.targets) {
            ordered_targets.push_back(&target);
        }
        std::sort(ordered_targets.begin(), ordered_targets.end(), [](const model::Target* a, const model::Target* b) {
            if (a->topo_order != b->topo_order) {
                return a->topo_order < b->topo_order;
            }
            return a->name < b->name;
        });

        const EmitPaths paths { abs_src, abs_build, src_from_build };
        validate_project_paths(project, ordered_targets, paths);
        std::ostringstream out;
        emit_header(out, project);
        emit_target_variables(out, project, ordered_targets, src_from_build);
        emit_all_target(out, project, ordered_targets);
        emit_target_rules(out, project, ordered_targets);
        emit_compile_rules(out, project, ordered_targets, paths);
        emit_custom_rules(out, project, paths);
        emit_test_rule(out, project);
        emit_lifecycle_rules(out, project, ordered_targets, paths);
        return out.str();
    }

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
            if (part == norm.root_name() || part == norm.root_directory()) {
                continue;
            }
            const std::string s = part.generic_string();
            if (s.empty() || s == ".") {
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
        return ext == ".c" || ext == ".cpp" || ext == ".s" || ext == ".S";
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

private:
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

    /// @brief Return whether `c` is safe unquoted inside a `POSIX` shell token.
    /// @param c Character to inspect.
    /// @return `true` when `c` needs no shell quoting.
    /// @satisfies REQ-VL-022
    static bool is_safe_shell_char(char c) noexcept
    {
        return std::isalnum(static_cast<unsigned char>(c)) != 0
            || std::string_view("_./:=+-").find(c) != std::string_view::npos;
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
        return ext == ".s" || ext == ".S";
    }

    /// @brief Return true when `c` is safe inside a `POSIX.1-2024` `Make` path token.
    /// @param c Character to inspect.
    /// @return `true` for ASCII alphanumerics and safe path punctuation.
    /// @satisfies REQ-VL-016
    static bool is_safe_make_path_char(char c) noexcept
    {
        return std::isalnum(static_cast<unsigned char>(c)) != 0
            || std::string_view("_./+@~,-").find(c) != std::string_view::npos;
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
            if (seg == "." || seg == "..") {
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
        return norm != "Makefile" && norm != "build" && !norm.starts_with("build/");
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
        if (!is_contained_rel_path(art) || art.find('/') != std::string::npos) {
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
                out.push_back(kHex[(uc >> 4) & 0x0f]);
                out.push_back(kHex[uc & 0x0f]);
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
        if (const model::Target* target = project.find_target(raw_path)) {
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

    /// @brief Format a command token vector as a single `POSIX` shell recipe line.
    /// @param tokens Ordered command argument tokens.
    /// @param working_dir Optional working directory override.
    /// @return Formatted shell recipe line.
    /// @satisfies REQ-VL-022
    static std::string format_command(const std::vector<std::string>& tokens, const std::string& working_dir)
    {
        std::string line;
        if (!working_dir.empty()) {
            line.append("cd ");
            line.append(shell_quote(working_dir));
            line.append(" && ");
        }
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (i > 0) {
                line.push_back(' ');
            }
            line.append(shell_quote(tokens[i]));
        }
        return line;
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
            if (const model::Target* dep = project.find_target(item)) {
                if (state.seen_internal.insert(item).second) {
                    state.internal.push_back(dep);
                    state.work.push(dep);
                }
                continue;
            }
            if (const model::ImportedTarget* imp = project.find_imported_target(item)) {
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
            if (const model::ImportedTarget* imp = project.find_imported_target(link)) {
                for (const std::string& dir : imp->include_dirs) {
                    add_dir(dir);
                }
            }
        }
        for (const std::string& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                for (const std::string& dir : dep->public_include_dirs) {
                    add_dir(dir);
                }
            }
        }
        return result;
    }

    /// @brief Collect compile option flags including transitive public options.
    /// @param project `Project` model.
    /// @param target Target to resolve options for.
    /// @return Ordered list of compiler option strings.
    /// @satisfies REQ-VL-022
    static std::vector<std::string> collect_compile_options(const model::Project& project, const model::Target& target)
    {
        std::vector<std::string> opts = target.compile_options;
        for (const std::string& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                for (const std::string& opt : dep->public_compile_options) {
                    opts.push_back(opt);
                }
            }
        }
        return opts;
    }

    /// @brief Return whether a target or its transitive internal dependencies use `C++`.
    /// @param project `Project` model.
    /// @param target Target to inspect.
    /// @return `true` when any transitive source requires the `C++` linker.
    /// @satisfies REQ-VL-014
    static bool target_uses_cxx(const model::Project& project, const model::Target& target)
    {
        for (const std::string& src : target.sources) {
            if (is_cxx_source(src)) {
                return true;
            }
        }
        for (const std::string& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                for (const std::string& src : dep->sources) {
                    if (is_cxx_source(src)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    /// @brief Emit the `.POSIX:` special target and immediate `:::=` toolchain bindings.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @satisfies REQ-VL-013
    static void emit_header(std::ostringstream& out, const model::Project& project)
    {
        const std::string c_std = project.c_standard.empty() ? "c17" : ("c" + project.c_standard);
        const std::string cxx_prefix = project.cxx_extensions ? "gnu++" : "c++";
        const std::string cxx_std = project.cxx_standard.empty() ? "c++23" : (cxx_prefix + project.cxx_standard);

        out << ".POSIX:\n\n";
        out << "CC :::= cc\n";
        out << "CXX :::= c++\n";
        out << "AS :::= cc\n";
        out << "AR :::= ar\n";
        out << "CFLAGS :::= -std=" << c_std << " -O2 -Wall -Wextra\n";
        out << "CXXFLAGS :::= -std=" << cxx_std << " -O2 -Wall -Wextra\n";
        out << "ASFLAGS :::=\n\n";
    }

    /// @brief Emit per-target `_SOURCES`, `_OBJECTS`, `_INCLUDES`, and optional options bindings.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @satisfies REQ-VL-016
    static void emit_target_variables(std::ostringstream& out, const model::Project& project,
        const std::vector<const model::Target*>& targets, const std::filesystem::path& src_from_build)
    {
        for (const model::Target* target : targets) {
            const std::string prefix = macro_prefix(target->name);
            out << prefix << "_SOURCES :::=";
            for (const std::string& src : target->sources) {
                out << " " << rebase_path(src, src_from_build);
            }
            out << "\n";

            out << prefix << "_OBJECTS :::=";
            for (const std::string& src : target->sources) {
                out << " " << object_path_for(target->name, src);
            }
            out << "\n";

            out << prefix << "_INCLUDES :::=";
            for (const std::string& inc : collect_target_includes(project, *target, src_from_build)) {
                out << " " << shell_quote("-I" + inc);
            }
            out << "\n";

            const std::vector<std::string> opts = collect_compile_options(project, *target);
            if (!opts.empty()) {
                out << prefix << "_COMPILE_OPTIONS :::=";
                for (const std::string& opt : opts) {
                    out << " " << shell_quote(opt);
                }
                out << "\n";
            }
            out << "\n";
        }
    }

    /// @brief Emit the default `all` rule listing targets and `ALL` custom targets.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @satisfies REQ-VL-013
    static void emit_all_target(
        std::ostringstream& out, const model::Project& project, const std::vector<const model::Target*>& targets)
    {
        out << "all:";
        for (const model::Target* target : targets) {
            out << " " << artifact_name(*target);
        }
        for (const model::CustomTarget& ct : project.custom_targets) {
            if (ct.all) {
                out << " " << ct.name;
            }
        }
        out << "\n\n";
    }

    /// @brief Emit link or archive rule for one build target.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param target Target descriptor to emit.
    /// @satisfies REQ-VL-015
    static void emit_single_target_rule(
        std::ostringstream& out, const model::Project& project, const model::Target& target)
    {
        const std::string prefix = macro_prefix(target.name);
        std::vector<std::string> internal_deps;
        std::vector<std::string> link_inputs;
        bool has_shared_dep = false;
        for (const std::string& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                const std::string dep_art = artifact_name(*dep);
                internal_deps.push_back(dep_art);
                link_inputs.push_back(dep_art);
                has_shared_dep = has_shared_dep || dep->type == model::TargetType::SharedLibrary;
            } else {
                link_inputs.push_back("-l" + link);
            }
        }
        out << artifact_name(target) << ": $(" << prefix << "_OBJECTS)";
        for (const std::string& dep : internal_deps) {
            out << " " << dep;
        }
        out << "\n";
        if (target.type == model::TargetType::StaticLibrary) {
            out << "\t$(AR) rcs $@ $(" << prefix << "_OBJECTS)\n\n";
            return;
        }
        out << "\t" << (target_uses_cxx(project, target) ? "$(CXX) $(CXXFLAGS)" : "$(CC) $(CFLAGS)");
        if (target.type == model::TargetType::SharedLibrary) {
            out << " -shared -fPIC";
        }
        if (has_shared_dep) {
            out << " -Wl,-rpath,'$$ORIGIN'";
        }
        out << " -o $@ $(" << prefix << "_OBJECTS)";
        for (const std::string& li : link_inputs) {
            out << " " << shell_quote(li);
        }
        out << "\n\n";
    }

    /// @brief Emit link and archive rules in topological dependency order.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @satisfies REQ-VL-015
    static void emit_target_rules(
        std::ostringstream& out, const model::Project& project, const std::vector<const model::Target*>& targets)
    {
        for (const model::Target* target : targets) {
            emit_single_target_rule(out, project, *target);
        }
    }

    /// @brief Emit one object compile rule for a single source file.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param target Owning target descriptor.
    /// @param src Source path relative to the project root.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-017
    static void emit_source_compile_rule(std::ostringstream& out, const model::Project& project,
        const model::Target& target, const std::string& src, const EmitPaths& paths)
    {
        if (!is_supported_source(src)) {
            throw std::runtime_error(target.loc.file + ":" + std::to_string(target.loc.line) + ":"
                + std::to_string(target.loc.column) + ": unsupported source extension for '" + src + "'");
        }
        const std::string prefix = macro_prefix(target.name);
        const std::string rebased_src = rebase_path(src, paths.src_from_build);
        out << object_path_for(target.name, src) << ": " << rebased_src;
        for (const std::string& hdr : target.header_deps) {
            out << " " << normalize_make_path(hdr, project, paths);
        }
        out << "\n\t@mkdir -p $(@D)\n";
        out << (is_c_source(src) ? "\t$(CC) $(CFLAGS)"
                                 : (is_asm_source(src) ? "\t$(AS) $(ASFLAGS)" : "\t$(CXX) $(CXXFLAGS)"));
        if (target.type == model::TargetType::SharedLibrary) {
            out << " -fPIC";
        }
        if (!collect_compile_options(project, target).empty()) {
            out << " $(" << prefix << "_COMPILE_OPTIONS)";
        }
        const std::unordered_map<std::string, std::vector<std::string>>::const_iterator it
            = project.source_compile_options.find(src);
        if (it != project.source_compile_options.end()) {
            for (const std::string& opt : it->second) {
                out << " " << shell_quote(opt);
            }
        }
        out << " $(" << prefix << "_INCLUDES) -c " << shell_quote(rebased_src) << " -o $@\n\n";
    }

    /// @brief Emit explicit `POSIX.1-2024` object compile rules using `$(@D)`.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-017
    static void emit_compile_rules(std::ostringstream& out, const model::Project& project,
        const std::vector<const model::Target*>& targets, const EmitPaths& paths)
    {
        for (const model::Target* target : targets) {
            for (const std::string& src : target->sources) {
                emit_source_compile_rule(out, project, *target, src, paths);
            }
        }
    }

    /// @brief Emit recipe lines for one custom command rule.
    /// @param out Output stream.
    /// @param cc Custom command model record.
    /// @satisfies REQ-VL-022
    static void emit_custom_command_body(std::ostringstream& out, const model::CustomCommand& cc)
    {
        if (!cc.comment.empty()) {
            out << "\t@printf '%s\\n' " << shell_quote(cc.comment) << "\n";
        }
        for (const std::vector<std::string>& cmd : cc.commands) {
            out << "\t" << format_command(cmd, cc.working_directory) << "\n";
        }
    }

    /// @brief Emit a single-output custom command rule.
    /// @param out Output stream.
    /// @param cc Custom command model record.
    /// @param project `Project` model.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-022
    static void emit_single_custom_command(
        std::ostringstream& out, const model::CustomCommand& cc, const model::Project& project, const EmitPaths& paths)
    {
        out << normalize_make_path(cc.outputs[0], project, paths) << ":";
        for (const std::string& dep : cc.depends) {
            out << " " << normalize_make_path(dep, project, paths);
        }
        out << "\n\t@mkdir -p $(@D)\n";
        emit_custom_command_body(out, cc);
        out << "\n";
    }

    /// @brief Return true when the project declares any multi-output custom command.
    /// @param project `Project` model to inspect.
    /// @return `true` when at least one custom command has multiple outputs.
    /// @satisfies REQ-VL-022
    static bool has_multi_output_custom_command(const model::Project& project) noexcept
    {
        for (const model::CustomCommand& cc : project.custom_commands) {
            if (cc.outputs.size() > 1) {
                return true;
            }
        }
        return false;
    }

    /// @brief Emit a `POSIX.1-2024` `!=` probe that triggers `.valiant_force` on missing outputs.
    /// @param out Output stream.
    /// @param force_var Macro name assigned `.valiant_force` when any output is absent.
    /// @param norm_outputs Normalised output paths checked with `test -e`.
    /// @satisfies REQ-VL-022
    static void emit_stamp_force_probe(
        std::ostringstream& out, const std::string& force_var, const std::vector<std::string>& norm_outputs)
    {
        out << force_var << " != (";
        for (std::size_t i = 0; i < norm_outputs.size(); ++i) {
            if (i > 0) {
                out << " && ";
            }
            out << "test -e " << shell_quote(norm_outputs[i]);
        }
        out << ") || printf '.valiant_force'\n";
    }

    /// @brief Emit a stamp-guarded rule so multi-output custom commands run once.
    /// @param out Output stream.
    /// @param cc Custom command model record.
    /// @param index Zero-based command index naming the stamp file.
    /// @param project `Project` model.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-022
    static void emit_stamped_custom_command(std::ostringstream& out, const model::CustomCommand& cc, std::size_t index,
        const model::Project& project, const EmitPaths& paths)
    {
        const std::string stamp = "build/.stamps/cc_" + std::to_string(index) + ".stamp";
        const std::string force_var = "VALIANT_CC_" + std::to_string(index) + "_FORCE";
        std::vector<std::string> norm_outputs;
        std::vector<std::string> parent_dirs;
        std::unordered_set<std::string> seen_dirs;
        for (const std::string& raw_out : cc.outputs) {
            const std::string norm = normalize_make_path(raw_out, project, paths);
            norm_outputs.push_back(norm);
            const std::string dir = std::filesystem::path(norm).parent_path().generic_string();
            if (!dir.empty() && dir != "." && seen_dirs.insert(dir).second) {
                parent_dirs.push_back(dir);
            }
        }
        emit_stamp_force_probe(out, force_var, norm_outputs);
        out << stamp << ":";
        for (const std::string& dep : cc.depends) {
            out << " " << normalize_make_path(dep, project, paths);
        }
        out << " $(" << force_var << ")\n\t@mkdir -p $(@D)";
        for (const std::string& dir : parent_dirs) {
            out << " " << shell_quote(dir);
        }
        out << "\n\t@: > $@.tmp\n";
        emit_custom_command_body(out, cc);
        out << "\t@mv -f $@.tmp $@\n\n";
        for (const std::string& norm_out : norm_outputs) {
            out << norm_out << ": " << stamp << "\n\t@test -e $@\n\n";
        }
    }

    /// @brief Emit custom command rules with quoted `POSIX` recipes.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-022
    static void emit_custom_commands(std::ostringstream& out, const model::Project& project, const EmitPaths& paths)
    {
        for (std::size_t i = 0; i < project.custom_commands.size(); ++i) {
            const model::CustomCommand& cc = project.custom_commands[i];
            if (cc.outputs.size() == 1) {
                emit_single_custom_command(out, cc, project, paths);
            } else {
                emit_stamped_custom_command(out, cc, i, project, paths);
            }
        }
    }

    /// @brief Emit custom command and custom target rules with quoted recipes.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-022
    static void emit_custom_rules(std::ostringstream& out, const model::Project& project, const EmitPaths& paths)
    {
        emit_custom_commands(out, project, paths);
        for (const model::CustomTarget& ct : project.custom_targets) {
            out << ct.name << ":";
            for (const std::string& dep : ct.depends) {
                out << " " << normalize_make_path(dep, project, paths);
            }
            out << "\n";
            if (!ct.comment.empty()) {
                out << "\t@printf '%s\\n' " << shell_quote(ct.comment) << "\n";
            }
            for (const std::vector<std::string>& cmd : ct.commands) {
                out << "\t" << format_command(cmd, ct.working_directory) << "\n";
            }
            out << "\n";
        }
    }

    /// @brief Emit the sequential `POSIX.1-2024` `test` target when testing is enabled.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @satisfies REQ-VL-023
    static void emit_test_rule(std::ostringstream& out, const model::Project& project)
    {
        if (!project.testing_enabled || project.tests.empty()) {
            return;
        }
        out << "test:\n";
        for (const model::TestSpec& t : project.tests) {
            out << "\t@printf 'Running test %s...\\n' " << shell_quote(t.name) << "\n";
            std::vector<std::string> cmd = t.command;
            if (!cmd.empty()) {
                if (const model::Target* target = project.find_target(cmd[0]);
                    target != nullptr && target->type == model::TargetType::Executable) {
                    cmd[0] = "./" + artifact_name(*target);
                }
            }
            out << "\t" << format_command(cmd, t.working_directory) << "\n";
        }
        out << "\n";
    }

    /// @brief Emit `clean` and `.PHONY` lifecycle rules at the end of the `Makefile`.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @param paths Source and build directory path bundle.
    /// @satisfies REQ-VL-013
    static void emit_lifecycle_rules(std::ostringstream& out, const model::Project& project,
        const std::vector<const model::Target*>& targets, const EmitPaths& paths)
    {
        out << "clean:\n";
        out << "\trm -rf build";
        for (const model::Target* target : targets) {
            out << " " << shell_quote(artifact_name(*target));
        }
        for (const model::CustomCommand& cc : project.custom_commands) {
            for (const std::string& raw_out : cc.outputs) {
                const std::string norm = normalize_make_path(raw_out, project, paths);
                if (is_contained_rel_path(norm)) {
                    out << " " << shell_quote(norm);
                }
            }
        }
        out << "\n\n";

        const bool need_force = has_multi_output_custom_command(project);
        if (need_force) {
            out << ".valiant_force:\n\n";
        }

        out << ".PHONY: all clean";
        for (const model::CustomTarget& ct : project.custom_targets) {
            out << " " << ct.name;
        }
        if (project.testing_enabled && !project.tests.empty()) {
            out << " test";
        }
        if (need_force) {
            out << " .valiant_force";
        }
        out << "\n";
    }
};

} // namespace valiant::codegen
