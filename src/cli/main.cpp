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

namespace {

/// @brief Print `CLI` usage instructions to an output stream.
/// @param os Target output stream.
void print_usage(std::ostream& os)
{
    os << "Usage: valiant -S <source_dir> -B <build_dir>\n";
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

} // namespace

/// @brief Execute the `Valiant` `CLI` pipeline from `CMakeLists.txt` to `Makefile`.
/// @param argc Argument count.
/// @param argv Argument vector.
/// @return Process exit code (`0` on success, `1` on failure).
int main(int argc, char* argv[])
{
    try {
        std::filesystem::path source_dir = ".";
        std::filesystem::path build_dir = ".";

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
            } else {
                std::cerr << "error: unknown or incomplete option '" << arg << "'\n";
                print_usage(std::cerr);
                return 1;
            }
        }

        const std::filesystem::path cmake_lists = source_dir / "CMakeLists.txt";
        const std::string source_text = read_text_file(cmake_lists);

        valiant::parser::Parser parser(source_text, cmake_lists.string());
        const valiant::ast::File ast_file = parser.parse();

        valiant::model::ProjectModelBuilder builder(source_dir);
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
