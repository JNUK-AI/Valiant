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
    os << "Usage: valiant -S <source_dir> -B <build_dir>\n"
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
        bool force = false;
        int idx = start + 1;
        if (idx < argc && std::string_view(argv[idx]) == "-f") {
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
    if (sub == "make_directory") {
        if (start + 1 >= argc) {
            std::cerr << "valiant error: -E make_directory requires at least one directory\n";
            return 1;
        }
        for (int idx = start + 1; idx < argc; ++idx) {
            std::error_code ec;
            std::filesystem::create_directories(argv[idx], ec);
            if (ec) {
                std::cerr << "valiant error: failed to create directory '" << argv[idx] << "': " << ec.message() << "\n";
                return 1;
            }
        }
        return 0;
    }
    std::cerr << "valiant error: unsupported -E command '" << sub << "'\n";
    return 1;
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

} // namespace

/// @brief Execute the `Valiant` `CLI` pipeline from `CMakeLists.txt` to `Makefile`.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @return Process exit code (`0` on success, `1` on failure).
int main(int argc, char* argv[])
{
    try {
        if (argc >= 2 && std::string_view(argv[1]) == "-E") {
            return run_command_mode(argc, argv, 2);
        }

        std::filesystem::path source_dir = ".";
        std::filesystem::path build_dir = ".";
        std::filesystem::path script_path;
        std::vector<std::pair<std::string, std::string>> defines;

        for (int i = 1; i < argc; ++i) {
            const std::string_view arg(argv[i]);
            if (arg == "-h" || arg == "--help") {
                print_usage(std::cout);
                return 0;
            }
            if (arg == "-S" && i + 1 < argc) {
                source_dir = argv[++i];
            } else if (arg == "-B" && i + 1 < argc) {
                build_dir = argv[++i];
            } else if (arg == "-P" && i + 1 < argc) {
                script_path = argv[++i];
            } else if (arg.starts_with("-D") && arg.size() > 2) {
                const std::string_view spec = arg.substr(2);
                const std::size_t eq = spec.find('=');
                if (eq == std::string_view::npos || eq == 0) {
                    std::cerr << "error: malformed -D definition '" << arg << "'\n";
                    print_usage(std::cerr);
                    return 1;
                }
                std::string_view key = spec.substr(0, eq);
                const std::size_t colon = key.find(':');
                if (colon != std::string_view::npos) {
                    key = key.substr(0, colon);
                }
                defines.emplace_back(std::string(key), std::string(spec.substr(eq + 1)));
            } else {
                std::cerr << "error: unknown or incomplete option '" << arg << "'\n";
                print_usage(std::cerr);
                return 1;
            }
        }

        const std::string self_cmd = resolve_self_command(argc > 0 ? argv[0] : nullptr);
        if (!script_path.empty()) {
            const std::string script_text = read_text_file(script_path);
            valiant::parser::Parser parser(script_text, script_path.string());
            const valiant::ast::File ast_file = parser.parse();
            valiant::model::ProjectModelBuilder builder(script_path.parent_path(), { }, ".", self_cmd);
            builder.run_script(ast_file, defines);
            return 0;
        }

        const std::filesystem::path cmake_lists = source_dir / "CMakeLists.txt";
        const std::string source_text = read_text_file(cmake_lists);

        valiant::parser::Parser parser(source_text, cmake_lists.string());
        const valiant::ast::File ast_file = parser.parse();

        valiant::model::ProjectModelBuilder builder(source_dir, { }, build_dir, self_cmd);
        const valiant::model::Project project = builder.build(ast_file);

        valiant::codegen::MakefileGenerator generator;
        std::filesystem::create_directories(build_dir);
        const std::string makefile_text = generator.generate(project, source_dir, build_dir);

        write_text_file(build_dir / "Makefile", makefile_text);
        return 0;
    } catch (const std::exception& exc) {
        std::cerr << "valiant error: " << exc.what() << "\n";
        return 1;
    }
}
