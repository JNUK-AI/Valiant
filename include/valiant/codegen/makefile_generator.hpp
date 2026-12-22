#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/project_model.hpp"

#include <algorithm>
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
    std::string generate(
        const model::Project& project,
        const std::filesystem::path& source_dir = ".",
        const std::filesystem::path& build_dir = ".") const
    {
        const std::filesystem::path abs_src = std::filesystem::weakly_canonical(source_dir);
        const std::filesystem::path abs_build = std::filesystem::weakly_canonical(build_dir);
        std::filesystem::path src_from_build = std::filesystem::relative(abs_src, abs_build);
        if (src_from_build == ".") {
            src_from_build.clear();
        }

        std::vector<const model::Target*> ordered_targets;
        ordered_targets.reserve(project.targets.size());
        for (const auto& target : project.targets) {
            ordered_targets.push_back(&target);
        }
        std::sort(ordered_targets.begin(), ordered_targets.end(), [](const model::Target* a, const model::Target* b) {
            if (a->topo_order != b->topo_order) {
                return a->topo_order < b->topo_order;
            }
            return a->name < b->name;
        });

        std::ostringstream out;
        emit_header(out, project);
        emit_target_variables(out, project, ordered_targets, src_from_build);
        emit_all_target(out, project, ordered_targets);
        emit_target_rules(out, project, ordered_targets);
        emit_compile_rules(out, project, ordered_targets, abs_src, abs_build, src_from_build);
        emit_custom_rules(out, project, abs_src, abs_build, src_from_build);
        emit_test_rule(out, project);
        emit_lifecycle_rules(out, project, ordered_targets, abs_src, abs_build, src_from_build);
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
        }
        return target.name;
    }

    /// @brief Map a target name and relative source path to a `build/` object path.
    /// @param target_name Target identifier.
    /// @param source_path Relative source file path.
    /// @return Object file path contained strictly under `build/<target>/`.
    /// @satisfies REQ-VL-016
    static std::string object_path_for(std::string_view target_name, std::string_view source_path)
    {
        const std::filesystem::path norm = std::filesystem::path(source_path).lexically_normal();
        std::filesystem::path sanitized;
        for (const auto& part : norm) {
            const std::string s = part.string();
            if (s.empty() || s == "." || part == norm.root_name() || part == norm.root_directory()) {
                continue;
            }
            if (s == "..") {
                sanitized /= "__up__";
            } else {
                sanitized /= part;
            }
        }
        sanitized.replace_extension(".o");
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
            const bool is_safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '/'
                || c == ':' || c == '=' || c == '+' || c == '-';
            if (!is_safe) {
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

    /// @brief Sanitise a target name into a valid `Make` macro prefix.
    /// @param name Target identifier.
    /// @return Macro-safe prefix string.
    /// @satisfies REQ-VL-013
    static std::string macro_prefix(std::string_view name)
    {
        std::string out;
        out.reserve(name.size());
        for (const char c : name) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
                out.push_back(c);
            } else {
                out.push_back('_');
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
        std::filesystem::path p(rel_path);
        if (p.is_absolute() || src_from_build.empty()) {
            return p.generic_string();
        }
        return (src_from_build / p).lexically_normal().generic_string();
    }

    /// @brief Normalise a custom rule output or dependency path relative to `build_dir`.
    /// @param raw_path Raw path or target name.
    /// @param project `Project` model context.
    /// @param abs_src Absolute source directory path.
    /// @param abs_build Absolute build directory path.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @return Normalised `Makefile` path or target name.
    /// @satisfies REQ-VL-022
    static std::string normalize_make_path(
        std::string_view raw_path,
        const model::Project& project,
        const std::filesystem::path& abs_src,
        const std::filesystem::path& abs_build,
        const std::filesystem::path& src_from_build)
    {
        for (const auto& ct : project.custom_targets) {
            if (ct.name == raw_path) {
                return ct.name;
            }
        }
        if (const model::Target* target = project.find_target(raw_path)) {
            return artifact_name(*target);
        }
        const std::filesystem::path p(raw_path);
        if (p.is_absolute()) {
            const std::filesystem::path rel_build = p.lexically_relative(abs_build);
            if (!rel_build.empty() && !rel_build.generic_string().starts_with("..")) {
                return rel_build.generic_string();
            }
            const std::filesystem::path rel_src = p.lexically_relative(abs_src);
            if (!rel_src.empty() && !rel_src.generic_string().starts_with("..")) {
                return rebase_path(rel_src.generic_string(), src_from_build);
            }
        }
        return p.lexically_normal().generic_string();
    }

    /// @brief Format a command token vector as a single `POSIX` shell recipe line.
    /// @param tokens Ordered command argument tokens.
    /// @param working_dir Optional working directory override.
    /// @return Formatted shell recipe line.
    /// @satisfies REQ-VL-022
    static std::string format_command(
        const std::vector<std::string>& tokens,
        const std::string& working_dir)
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

    /// @brief Collect transitive internal and external link items in link order.
    /// @param project `Project` model.
    /// @param target Root target to resolve links for.
    /// @return Ordered list of link items (consumers before dependencies).
    /// @satisfies REQ-VL-014
    static std::vector<std::string> collect_transitive_links(
        const model::Project& project,
        const model::Target& target)
    {
        std::vector<const model::Target*> internal;
        std::vector<std::string> external;
        std::unordered_set<std::string> seen_internal;
        std::unordered_set<std::string> seen_external;
        std::queue<const model::Target*> work;

        auto push_items = [&](const std::vector<std::string>& items) {
            for (const auto& item : items) {
                if (const model::Target* dep = project.find_target(item)) {
                    if (seen_internal.insert(item).second) {
                        internal.push_back(dep);
                        work.push(dep);
                    }
                } else if (const model::ImportedTarget* imp = project.find_imported_target(item)) {
                    for (const auto& lib : imp->links) {
                        if (seen_external.insert(lib).second) {
                            external.push_back(lib);
                        }
                    }
                } else if (seen_external.insert(item).second) {
                    external.push_back(item);
                }
            }
        };

        push_items(target.links);
        while (!work.empty()) {
            const model::Target* dep = work.front();
            work.pop();
            if (dep->type == model::TargetType::StaticLibrary) {
                push_items(dep->links);
            } else {
                push_items(dep->public_links);
            }
        }

        std::sort(internal.begin(), internal.end(), [](const model::Target* a, const model::Target* b) {
            if (a->topo_order != b->topo_order) {
                return a->topo_order > b->topo_order;
            }
            return a->name < b->name;
        });

        std::vector<std::string> result;
        result.reserve(internal.size() + external.size());
        for (const model::Target* dep : internal) {
            result.push_back(dep->name);
        }
        for (const auto& ext : external) {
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
        const model::Project& project,
        const model::Target& target,
        const std::filesystem::path& src_from_build)
    {
        std::vector<std::string> result;
        std::unordered_set<std::string> seen_dirs;
        auto add_dir = [&](const std::string& dir) {
            const std::string rebased = rebase_path(dir, src_from_build);
            if (seen_dirs.insert(rebased).second) {
                result.push_back(rebased);
            }
        };

        for (const auto& dir : target.include_dirs) {
            add_dir(dir);
        }
        for (const auto& link : target.links) {
            if (const model::ImportedTarget* imp = project.find_imported_target(link)) {
                for (const auto& dir : imp->include_dirs) {
                    add_dir(dir);
                }
            }
        }
        for (const auto& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                for (const auto& dir : dep->public_include_dirs) {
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
    static std::vector<std::string> collect_compile_options(
        const model::Project& project,
        const model::Target& target)
    {
        std::vector<std::string> opts = target.compile_options;
        for (const auto& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                for (const auto& opt : dep->public_compile_options) {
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
        for (const auto& src : target.sources) {
            if (is_cxx_source(src)) {
                return true;
            }
        }
        for (const auto& link : collect_transitive_links(project, target)) {
            if (const model::Target* dep = project.find_target(link)) {
                for (const auto& src : dep->sources) {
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
    static void emit_target_variables(
        std::ostringstream& out,
        const model::Project& project,
        const std::vector<const model::Target*>& targets,
        const std::filesystem::path& src_from_build)
    {
        for (const model::Target* target : targets) {
            const std::string prefix = macro_prefix(target->name);
            out << prefix << "_SOURCES :::=";
            for (const auto& src : target->sources) {
                out << " " << rebase_path(src, src_from_build);
            }
            out << "\n";

            out << prefix << "_OBJECTS :::=";
            for (const auto& src : target->sources) {
                out << " " << object_path_for(target->name, src);
            }
            out << "\n";

            out << prefix << "_INCLUDES :::=";
            for (const auto& inc : collect_target_includes(project, *target, src_from_build)) {
                out << " -I" << inc;
            }
            out << "\n";

            const std::vector<std::string> opts = collect_compile_options(project, *target);
            if (!opts.empty()) {
                out << prefix << "_COMPILE_OPTIONS :::=";
                for (const auto& opt : opts) {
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
        std::ostringstream& out,
        const model::Project& project,
        const std::vector<const model::Target*>& targets)
    {
        out << "all:";
        for (const model::Target* target : targets) {
            out << " " << artifact_name(*target);
        }
        for (const auto& ct : project.custom_targets) {
            if (ct.all) {
                out << " " << ct.name;
            }
        }
        out << "\n\n";
    }

    /// @brief Emit link and archive rules in topological dependency order.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @satisfies REQ-VL-015
    static void emit_target_rules(
        std::ostringstream& out,
        const model::Project& project,
        const std::vector<const model::Target*>& targets)
    {
        for (const model::Target* target : targets) {
            const std::string prefix = macro_prefix(target->name);
            const std::string artifact = artifact_name(*target);

            std::vector<std::string> internal_deps;
            std::vector<std::string> link_inputs;
            bool has_shared_dep = false;

            for (const auto& link : collect_transitive_links(project, *target)) {
                if (const model::Target* dep = project.find_target(link)) {
                    const std::string dep_art = artifact_name(*dep);
                    internal_deps.push_back(dep_art);
                    link_inputs.push_back(dep_art);
                    if (dep->type == model::TargetType::SharedLibrary) {
                        has_shared_dep = true;
                    }
                } else {
                    link_inputs.push_back("-l" + link);
                }
            }

            out << artifact << ": $(" << prefix << "_OBJECTS)";
            for (const auto& dep : internal_deps) {
                out << " " << dep;
            }
            out << "\n";

            if (target->type == model::TargetType::StaticLibrary) {
                out << "\t$(AR) rcs $@ $(" << prefix << "_OBJECTS)\n\n";
                continue;
            }

            const std::string linker = target_uses_cxx(project, *target) ? "$(CXX) $(CXXFLAGS)" : "$(CC) $(CFLAGS)";
            out << "\t" << linker;
            if (target->type == model::TargetType::SharedLibrary) {
                out << " -shared -fPIC";
            }
            if (has_shared_dep) {
                out << " -Wl,-rpath,'$$ORIGIN'";
            }
            out << " -o $@ $(" << prefix << "_OBJECTS)";
            for (const auto& li : link_inputs) {
                out << " " << li;
            }
            out << "\n\n";
        }
    }

    /// @brief Emit explicit `POSIX.1-2024` object compile rules using `$(@D)`.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param targets Targets sorted in topological order.
    /// @param abs_src Absolute source directory path.
    /// @param abs_build Absolute build directory path.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @satisfies REQ-VL-017
    static void emit_compile_rules(
        std::ostringstream& out,
        const model::Project& project,
        const std::vector<const model::Target*>& targets,
        const std::filesystem::path& abs_src,
        const std::filesystem::path& abs_build,
        const std::filesystem::path& src_from_build)
    {
        for (const model::Target* target : targets) {
            const std::string prefix = macro_prefix(target->name);
            const bool is_shared = target->type == model::TargetType::SharedLibrary;
            const bool has_opts = !collect_compile_options(project, *target).empty();

            for (const auto& src : target->sources) {
                if (!is_supported_source(src)) {
                    throw std::runtime_error(
                        target->loc.file + ":" + std::to_string(target->loc.line) + ":"
                        + std::to_string(target->loc.column) + ": unsupported source extension for '" + src + "'");
                }
                const std::string rebased_src = rebase_path(src, src_from_build);
                const std::string obj = object_path_for(target->name, src);

                out << obj << ": " << rebased_src;
                for (const auto& hdr : target->header_deps) {
                    out << " " << normalize_make_path(hdr, project, abs_src, abs_build, src_from_build);
                }
                out << "\n";
                out << "\t@mkdir -p $(@D)\n";
                if (is_c_source(src)) {
                    out << "\t$(CC) $(CFLAGS)";
                } else if (is_asm_source(src)) {
                    out << "\t$(AS) $(ASFLAGS)";
                } else {
                    out << "\t$(CXX) $(CXXFLAGS)";
                }
                if (is_shared) {
                    out << " -fPIC";
                }
                if (has_opts) {
                    out << " $(" << prefix << "_COMPILE_OPTIONS)";
                }
                if (const auto it = project.source_compile_options.find(src);
                    it != project.source_compile_options.end()) {
                    for (const auto& opt : it->second) {
                        out << " " << shell_quote(opt);
                    }
                }
                out << " $(" << prefix << "_INCLUDES) -c " << rebased_src << " -o $@\n\n";
            }
        }
    }

    /// @brief Emit custom command and custom target rules with quoted recipes.
    /// @param out Output stream.
    /// @param project `Project` model.
    /// @param abs_src Absolute source directory path.
    /// @param abs_build Absolute build directory path.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @satisfies REQ-VL-022
    static void emit_custom_rules(
        std::ostringstream& out,
        const model::Project& project,
        const std::filesystem::path& abs_src,
        const std::filesystem::path& abs_build,
        const std::filesystem::path& src_from_build)
    {
        for (const auto& cc : project.custom_commands) {
            for (std::size_t i = 0; i < cc.outputs.size(); ++i) {
                if (i > 0) {
                    out << " ";
                }
                out << normalize_make_path(cc.outputs[i], project, abs_src, abs_build, src_from_build);
            }
            out << ":";
            for (const auto& dep : cc.depends) {
                out << " " << normalize_make_path(dep, project, abs_src, abs_build, src_from_build);
            }
            out << "\n";
            out << "\t@mkdir -p $(@D)\n";
            if (!cc.comment.empty()) {
                out << "\t@printf '%s\\n' " << shell_quote(cc.comment) << "\n";
            }
            for (const auto& cmd : cc.commands) {
                out << "\t" << format_command(cmd, cc.working_directory) << "\n";
            }
            out << "\n";
        }

        for (const auto& ct : project.custom_targets) {
            out << ct.name << ":";
            for (const auto& dep : ct.depends) {
                out << " " << normalize_make_path(dep, project, abs_src, abs_build, src_from_build);
            }
            out << "\n";
            if (!ct.comment.empty()) {
                out << "\t@printf '%s\\n' " << shell_quote(ct.comment) << "\n";
            }
            for (const auto& cmd : ct.commands) {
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
        for (const auto& t : project.tests) {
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
    /// @param abs_src Absolute source directory path.
    /// @param abs_build Absolute build directory path.
    /// @param src_from_build Relative path from build directory to source directory.
    /// @satisfies REQ-VL-013
    static void emit_lifecycle_rules(
        std::ostringstream& out,
        const model::Project& project,
        const std::vector<const model::Target*>& targets,
        const std::filesystem::path& abs_src,
        const std::filesystem::path& abs_build,
        const std::filesystem::path& src_from_build)
    {
        out << "clean:\n";
        out << "\trm -rf build";
        for (const model::Target* target : targets) {
            out << " " << artifact_name(*target);
        }
        for (const auto& cc : project.custom_commands) {
            for (const auto& raw_out : cc.outputs) {
                const std::string norm = normalize_make_path(raw_out, project, abs_src, abs_build, src_from_build);
                const std::filesystem::path np(norm);
                if (!np.is_absolute() && !norm.starts_with("..")) {
                    out << " " << norm;
                }
            }
        }
        out << "\n\n";

        out << ".PHONY: all clean";
        for (const auto& ct : project.custom_targets) {
            out << " " << ct.name;
        }
        if (project.testing_enabled && !project.tests.empty()) {
            out << " test";
        }
        out << "\n";
    }
};

} // namespace valiant::codegen
