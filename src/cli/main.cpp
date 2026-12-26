#include "valiant/ast/ast.hpp"
#include "valiant/codegen/makefile_generator.hpp"
#include "valiant/model/project_model.hpp"
#include "valiant/parser/parser.hpp"

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

/// @brief Print `CLI` usage instructions to an output stream.
/// @param os Target output stream.
void print_usage(std::ostream& os)
{
    os << "Usage: valiant [-D<VAR>=<VAL>...] -S <source_dir> -B <build_dir>\n"
       << "       valiant [-D<VAR>=<VAL>...] -P <script>\n"
       << "       valiant -E <command> [args...]\n";
}

/// @brief Read an entire text file into a string.
/// @param path Input file path.
/// @return File contents as a string.
std::string read_text_file(const std::filesystem::path& path)
{
    std::ifstream ifs(path, std::ios::in | std::ios::binary);
    if (!ifs) {
        throw std::runtime_error("failed to open file: " + path.string());
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

/// @brief Write a string to a file, truncating any existing content.
/// @param path Output file path.
/// @param content Text content to write.
void write_text_file(const std::filesystem::path& path, const std::string& content)
{
    std::ofstream ofs(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!ofs) {
        throw std::runtime_error("failed to write file: " + path.string());
    }
    ofs << content;
    if (!ofs) {
        throw std::runtime_error("failed while writing file: " + path.string());
    }
}

/// @brief Execute built-in `valiant -E remove` utility command.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @param start Index of the first argument after `remove`.
/// @return Process exit code (`0` on success, `1` on failure).
int run_remove_command(int argc, char* argv[], int start)
{
    bool force = false;
    int idx    = start;
    if ((idx < argc) && (std::string_view(argv[idx]) == "-f")) {
        force = true;
        ++idx;
    }
    if (idx >= argc) {
        std::cerr << "valiant error: -E remove requires at least one file\n";
        return 1;
    }
    for (; idx < argc; ++idx) {
        std::error_code ec;
        const bool removed = std::filesystem::remove(argv[idx], ec);
        if (ec) {
            std::cerr << "valiant error: failed to remove '" << argv[idx] << "': " << ec.message() << "\n";
            return 1;
        }
        if (!removed && !force) {
            std::cerr << "valiant error: file not found: '" << argv[idx] << "'\n";
            return 1;
        }
    }
    return 0;
}

/// @brief Execute built-in `valiant -E make_directory` utility command.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @param start Index of the first directory argument.
/// @return Process exit code (`0` on success, `1` on failure).
int run_make_directory_command(int argc, char* argv[], int start)
{
    if (start >= argc) {
        std::cerr << "valiant error: -E make_directory requires at least one directory\n";
        return 1;
    }
    for (int idx = start; idx < argc; ++idx) {
        std::error_code ec;
        std::filesystem::create_directories(argv[idx], ec);
        if (ec) {
            std::cerr << "valiant error: failed to create directory '" << argv[idx] << "': " << ec.message() << "\n";
            return 1;
        }
    }
    return 0;
}

/// @brief Execute built-in `valiant -E` utility commands.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @param start Index of the `-E` subcommand token.
/// @return Process exit code (`0` on success, `1` on failure).
int run_command_mode(int argc, char* argv[], int start)
{
    if (start >= argc) {
        std::cerr << "valiant error: -E requires a command name\n";
        return 1;
    }
    const std::string_view sub(argv[start]);
    if (sub == "remove") {
        return run_remove_command(argc, argv, start + 1);
    }
    if (sub == "make_directory") {
        return run_make_directory_command(argc, argv, start + 1);
    }
    std::cerr << "valiant error: unsupported -E command '" << sub << "'\n";
    return 1;
}

/// @brief Parsed command-line options for configure and script modes.
struct CliOptions {
    /// @brief Source directory containing `CMakeLists.txt`.
    std::filesystem::path source_dir = ".";
    /// @brief Build directory receiving generated `Makefile`.
    std::filesystem::path build_dir = ".";
    /// @brief Script path when running in `-P` mode.
    std::filesystem::path script_path;
    /// @brief Key-value variable definitions passed with `-D`.
    std::vector<std::pair<std::string, std::string>> defines;
    /// @brief True when help text was requested.
    bool show_help = false;
};

/// @brief Parse one `-D<VAR>[:<TYPE>]=<VAL>` command-line definition.
/// @param arg Raw command-line flag token.
/// @param defines Destination vector receiving the parsed pair.
/// @return `true` on valid syntax, `false` on malformed input.
bool parse_define_option(std::string_view arg, std::vector<std::pair<std::string, std::string>>& defines)
{
    const std::string_view spec = arg.substr(2);
    const std::size_t eq        = spec.find('=');
    if ((eq == std::string_view::npos) || (eq == 0)) {
        std::cerr << "error: malformed -D definition '" << arg << "'\n";
        print_usage(std::cerr);
        return false;
    }
    std::string_view key    = spec.substr(0, eq);
    const std::size_t colon = key.find(':');
    if (colon != std::string_view::npos) {
        key = key.substr(0, colon);
    }
    defines.emplace_back(std::string(key), std::string(spec.substr(eq + 1)));
    return true;
}

/// @brief Try matching a two-token path option (`-S`, `-B`, or `-P`).
/// @param arg Current flag token.
/// @param value Next argument token.
/// @param opts Target options record.
/// @return `true` when `arg` matched a path option.
bool apply_path_option(std::string_view arg, const char* value, CliOptions& opts)
{
    if (arg == "-S") {
        opts.source_dir = value;
        return true;
    }
    if (arg == "-B") {
        opts.build_dir = value;
        return true;
    }
    if (arg == "-P") {
        opts.script_path = value;
        return true;
    }
    return false;
}

/// @brief Parse command-line options into a `CliOptions` structure.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @param opts Output options record.
/// @return `true` when parsing succeeded.
bool parse_cli_options(int argc, char* argv[], CliOptions& opts)
{
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if ((arg == "-h") || (arg == "--help")) {
            opts.show_help = true;
            return true;
        }
        if ((i + 1 < argc) && apply_path_option(arg, argv[i + 1], opts)) {
            ++i;
            continue;
        }
        if (arg.starts_with("-D") && (arg.size() > 2)) {
            if (!parse_define_option(arg, opts.defines)) {
                return false;
            }
            continue;
        }
        std::cerr << "error: unknown or incomplete option '" << arg << "'\n";
        print_usage(std::cerr);
        return false;
    }
    return true;
}

/// @brief Resolve the absolute path to the running `valiant` executable.
/// @param argv0 Invocation path string.
/// @return Resolved executable path string.
std::string resolve_self_command(const char* argv0)
{
    std::error_code ec;
    const std::filesystem::path proc_exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec && !proc_exe.empty()) {
        return proc_exe.generic_string();
    }
    if (argv0 != nullptr) {
        const std::filesystem::path p(argv0);
        if (p.has_parent_path()) {
            const std::filesystem::path resolved = std::filesystem::weakly_canonical(p, ec);
            if (!ec) {
                return resolved.generic_string();
            }
        }
    }
    return "valiant";
}

/// @brief Execute either script mode (`-P`) or full `Makefile` generation.
/// @param opts Parsed `CliOptions` record.
/// @param self_cmd Resolved path to the running `valiant` executable.
void execute_cli_pipeline(const CliOptions& opts, const std::string& self_cmd)
{
    if (!opts.script_path.empty()) {
        const std::string script_text = read_text_file(opts.script_path);
        valiant::parser::Parser parser(script_text, opts.script_path.string());
        const valiant::ast::File ast_file = parser.parse();
        valiant::model::ProjectModelBuilder builder(opts.script_path.parent_path(), { }, ".", self_cmd);
        builder.run_script(ast_file, opts.defines);
        return;
    }

    const std::filesystem::path cmake_lists = opts.source_dir / "CMakeLists.txt";
    const std::string source_text           = read_text_file(cmake_lists);
    valiant::parser::Parser parser(source_text, cmake_lists.string());
    const valiant::ast::File ast_file = parser.parse();

    valiant::model::ProjectModelBuilder builder(opts.source_dir, { }, opts.build_dir, self_cmd);
    const valiant::model::Project project = builder.build(ast_file, opts.defines);

    valiant::codegen::MakefileGenerator generator;
    std::filesystem::create_directories(opts.build_dir);
    write_text_file(opts.build_dir / "Makefile", generator.generate(project, opts.source_dir, opts.build_dir));
}

} // namespace

/// @brief Execute the `Valiant` `CLI` pipeline from `CMakeLists.txt` to `Makefile`.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @return Process exit code (`0` on success, `1` on failure).
int main(int argc, char* argv[])
{
    try {
        if ((argc >= 2) && (std::string_view(argv[1]) == "-E")) {
            return run_command_mode(argc, argv, 2);
        }

        CliOptions opts;
        if (!parse_cli_options(argc, argv, opts)) {
            return 1;
        }
        if (opts.show_help) {
            print_usage(std::cout);
            return 0;
        }

        const std::string self_cmd = resolve_self_command(argc > 0 ? argv[0] : nullptr);
        execute_cli_pipeline(opts, self_cmd);
        return 0;
    } catch (const std::exception& exc) {
        std::cerr << "valiant error: " << exc.what() << "\n";
        return 1;
    }
}
