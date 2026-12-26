#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/codegen/makefile_paths.hpp"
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
    std::string generate(const model::Project& project, const std::filesystem::path& source_dir = ".",
        const std::filesystem::path& build_dir = ".") const
    {
        const std::filesystem::path abs_src   = std::filesystem::weakly_canonical(source_dir).lexically_normal();
        const std::filesystem::path abs_build = std::filesystem::weakly_canonical(build_dir).lexically_normal();
        std::filesystem::path src_from_build  = std::filesystem::relative(abs_src, abs_build);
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
        MakefilePaths::validate_project_paths(project, ordered_targets, paths);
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

    /// @brief Derive the output file name for a build target.
    /// @param target Target descriptor.
    /// @return File name string (`name`, `libname.a`, or `libname.so`).
    /// @satisfies REQ-VL-016
    static std::string artifact_name(const model::Target& target)
    {
        return MakefilePaths::artifact_name(target);
    }

    /// @brief Bijectively encode a path segment for deterministic object naming.
    /// @param seg Raw path segment.
    /// @return Sanitised segment safe for `POSIX` `Makefile` target names.
    /// @satisfies REQ-VL-016
    static std::string encode_object_segment(const std::string& seg)
    {
        return MakefilePaths::encode_object_segment(seg);
    }

    /// @brief Compute the sanitised per-target object file path for a source file.
    /// @param target_name Owning target name.
    /// @param source_path Relative source path.
    /// @return Collision-free object path under `build/<target>/`.
    /// @satisfies REQ-VL-016
    static std::string object_path_for(std::string_view target_name, std::string_view source_path)
    {
        return MakefilePaths::object_path_for(target_name, source_path);
    }

    /// @brief Return whether a source file extension is supported by `Valiant`.
    /// @param source_path Source file path to inspect.
    /// @return `true` when the extension maps to `C`, `C++`, or `ASM`.
    /// @satisfies REQ-VL-017
    static bool is_supported_source(std::string_view source_path)
    {
        return MakefilePaths::is_supported_source(source_path);
    }

    /// @brief Quote one argument token safely for a `POSIX.1-2024` shell recipe.
    /// @param raw Raw token string.
    /// @return Unquoted safe token or single-quoted escaped string.
    /// @satisfies REQ-VL-022
    static std::string shell_quote(std::string_view raw)
    {
        return MakefilePaths::shell_quote(raw);
    }

private:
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
            line.append(MakefilePaths::shell_quote(working_dir));
            line.append(" && ");
        }
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (i > 0) {
                line.push_back(' ');
            }
            line.append(MakefilePaths::shell_quote(tokens[i]));
        }
        return line;
    }

    /// @brief Collect compile option flags including transitive public options.
    /// @param project `Project` model.
    /// @param target Target to resolve options for.
    /// @return Ordered list of compiler option strings.
    /// @satisfies REQ-VL-022
    static std::vector<std::string> collect_compile_options(const model::Project& project, const model::Target& target)
    {
        std::vector<std::string> opts = target.compile_options;
        for (const std::string& link : MakefilePaths::collect_transitive_links(project, target)) {
            const model::Target* dep = project.find_target(link);
            if (dep != nullptr) {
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
            if (MakefilePaths::is_cxx_source(src)) {
                return true;
            }
        }
        for (const std::string& link : MakefilePaths::collect_transitive_links(project, target)) {
            const model::Target* dep = project.find_target(link);
            if (dep != nullptr) {
                for (const std::string& src : dep->sources) {
                    if (MakefilePaths::is_cxx_source(src)) {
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
        const std::string c_std      = project.c_standard.empty() ? "c17" : ("c" + project.c_standard);
        const std::string cxx_prefix = project.cxx_extensions ? "gnu++" : "c++";
        const std::string cxx_std    = project.cxx_standard.empty() ? "c++23" : (cxx_prefix + project.cxx_standard);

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
            const std::string prefix = MakefilePaths::macro_prefix(target->name);
            out << prefix << "_SOURCES :::=";
            for (const std::string& src : target->sources) {
                out << " " << MakefilePaths::rebase_path(src, src_from_build);
            }
            out << "\n";

            out << prefix << "_OBJECTS :::=";
            for (const std::string& src : target->sources) {
                out << " " << MakefilePaths::object_path_for(target->name, src);
            }
            out << "\n";

            out << prefix << "_INCLUDES :::=";
            for (const std::string& inc : MakefilePaths::collect_target_includes(project, *target, src_from_build)) {
                out << " " << MakefilePaths::shell_quote("-I" + inc);
            }
            out << "\n";

            const std::vector<std::string> opts = collect_compile_options(project, *target);
            if (!opts.empty()) {
                out << prefix << "_COMPILE_OPTIONS :::=";
                for (const std::string& opt : opts) {
                    out << " " << MakefilePaths::shell_quote(opt);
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
            out << " " << MakefilePaths::artifact_name(*target);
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
        const std::string prefix = MakefilePaths::macro_prefix(target.name);
        std::vector<std::string> internal_deps;
        std::vector<std::string> link_inputs;
        bool has_shared_dep = false;
        for (const std::string& link : MakefilePaths::collect_transitive_links(project, target)) {
            const model::Target* dep = project.find_target(link);
            if (dep != nullptr) {
                const std::string dep_art = MakefilePaths::artifact_name(*dep);
                internal_deps.push_back(dep_art);
                link_inputs.push_back(dep_art);
                has_shared_dep = has_shared_dep || (dep->type == model::TargetType::SharedLibrary);
            } else {
                link_inputs.push_back("-l" + link);
            }
        }
        out << MakefilePaths::artifact_name(target) << ": $(" << prefix << "_OBJECTS)";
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
            out << " " << MakefilePaths::shell_quote(li);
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
        if (!MakefilePaths::is_supported_source(src)) {
            throw std::runtime_error(target.loc.file + ":" + std::to_string(target.loc.line) + ":"
                + std::to_string(target.loc.column) + ": unsupported source extension for '" + src + "'");
        }
        const std::string prefix      = MakefilePaths::macro_prefix(target.name);
        const std::string rebased_src = MakefilePaths::rebase_path(src, paths.src_from_build);
        out << MakefilePaths::object_path_for(target.name, src) << ": " << rebased_src;
        for (const std::string& hdr : target.header_deps) {
            out << " " << MakefilePaths::normalize_make_path(hdr, project, paths);
        }
        out << "\n\t@mkdir -p $(@D)\n";
        out << (MakefilePaths::is_c_source(src)
                ? "\t$(CC) $(CFLAGS)"
                : (MakefilePaths::is_asm_source(src) ? "\t$(AS) $(ASFLAGS)" : "\t$(CXX) $(CXXFLAGS)"));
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
                out << " " << MakefilePaths::shell_quote(opt);
            }
        }
        out << " $(" << prefix << "_INCLUDES) -c " << MakefilePaths::shell_quote(rebased_src) << " -o $@\n\n";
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
            out << "\t@printf '%s\\n' " << MakefilePaths::shell_quote(cc.comment) << "\n";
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
        out << MakefilePaths::normalize_make_path(cc.outputs[0], project, paths) << ":";
        for (const std::string& dep : cc.depends) {
            out << " " << MakefilePaths::normalize_make_path(dep, project, paths);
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
            out << "test -e " << MakefilePaths::shell_quote(norm_outputs[i]);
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
        const std::string stamp     = "build/.stamps/cc_" + std::to_string(index) + ".stamp";
        const std::string force_var = "VALIANT_CC_" + std::to_string(index) + "_FORCE";
        std::vector<std::string> norm_outputs;
        std::vector<std::string> parent_dirs;
        std::unordered_set<std::string> seen_dirs;
        for (const std::string& raw_out : cc.outputs) {
            const std::string norm = MakefilePaths::normalize_make_path(raw_out, project, paths);
            norm_outputs.push_back(norm);
            const std::string dir = std::filesystem::path(norm).parent_path().generic_string();
            if (!dir.empty() && dir != "." && seen_dirs.insert(dir).second) {
                parent_dirs.push_back(dir);
            }
        }
        emit_stamp_force_probe(out, force_var, norm_outputs);
        out << stamp << ":";
        for (const std::string& dep : cc.depends) {
            out << " " << MakefilePaths::normalize_make_path(dep, project, paths);
        }
        out << " $(" << force_var << ")\n\t@mkdir -p $(@D)";
        for (const std::string& dir : parent_dirs) {
            out << " " << MakefilePaths::shell_quote(dir);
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
                out << " " << MakefilePaths::normalize_make_path(dep, project, paths);
            }
            out << "\n";
            if (!ct.comment.empty()) {
                out << "\t@printf '%s\\n' " << MakefilePaths::shell_quote(ct.comment) << "\n";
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
            out << "\t@printf 'Running test %s...\\n' " << MakefilePaths::shell_quote(t.name) << "\n";
            std::vector<std::string> cmd = t.command;
            if (!cmd.empty()) {
                const model::Target* target = project.find_target(cmd[0]);
                if ((target != nullptr) && (target->type == model::TargetType::Executable)) {
                    cmd[0] = "./" + MakefilePaths::artifact_name(*target);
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
            out << " " << MakefilePaths::shell_quote(MakefilePaths::artifact_name(*target));
        }
        for (const model::CustomCommand& cc : project.custom_commands) {
            for (const std::string& raw_out : cc.outputs) {
                const std::string norm = MakefilePaths::normalize_make_path(raw_out, project, paths);
                if (MakefilePaths::is_contained_rel_path(norm)) {
                    out << " " << MakefilePaths::shell_quote(norm);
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
