#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/script_evaluator.hpp"

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace valiant::model {

/// @brief Captured exit status and streams from a host subprocess.
/// @satisfies REQ-VL-020
struct ProcessResult {
    /// @brief Subprocess exit code.
    /// @satisfies REQ-VL-020
    int exit_code = 0;
    /// @brief Captured standard output text.
    /// @satisfies REQ-VL-020
    std::string stdout_text;
    /// @brief Captured standard error text.
    /// @satisfies REQ-VL-020
    std::string stderr_text;
};

/// @brief Host package discovery, template configuration, and `POSIX` subprocess helper.
/// @satisfies REQ-VL-020
class HostDiscovery {
public:
    /// @brief Locate an executable across hint directories and `PATH`.
    /// @param names Candidate executable names.
    /// @param hints Additional search directories checked before `PATH`.
    /// @return First matching executable path, or `std::nullopt`.
    /// @satisfies REQ-VL-020
    static std::optional<std::string> find_program(
        const std::vector<std::string>& names,
        const std::vector<std::string>& hints)
    {
        std::vector<std::filesystem::path> dirs;
        for (const auto& h : hints) {
            if (!h.empty()) {
                dirs.emplace_back(h);
            }
        }
        if (const char* path_env = std::getenv("PATH")) {
            std::string_view sv(path_env);
            std::size_t start = 0;
            while (start <= sv.size()) {
                const std::size_t sep = sv.find(':', start);
                const std::size_t end = (sep == std::string_view::npos) ? sv.size() : sep;
                if (end > start) {
                    dirs.emplace_back(sv.substr(start, end - start));
                }
                if (sep == std::string_view::npos) {
                    break;
                }
                start = sep + 1;
            }
        }

        for (const auto& name : names) {
            const std::filesystem::path np(name);
            if (np.is_absolute()) {
                if (is_executable_file(np)) {
                    return np.generic_string();
                }
                continue;
            }
            for (const auto& dir : dirs) {
                const std::filesystem::path candidate = dir / np;
                if (is_executable_file(candidate)) {
                    return candidate.generic_string();
                }
            }
        }
        return std::nullopt;
    }

    /// @brief Detect system `GoogleTest` headers and library archives.
    /// @param include_dirs Output vector receiving discovered include paths.
    /// @return `true` when both header and library exist on the host.
    /// @satisfies REQ-VL-020
    static bool find_gtest(std::vector<std::string>& include_dirs)
    {
        include_dirs.clear();
        const std::vector<std::string> inc_candidates { "/usr/include", "/usr/local/include" };
        std::optional<std::string> found_inc;
        for (const auto& dir : inc_candidates) {
            if (std::filesystem::exists(std::filesystem::path(dir) / "gtest" / "gtest.h")) {
                found_inc = dir;
                break;
            }
        }
        if (!found_inc.has_value()) {
            return false;
        }

        const std::vector<std::string> lib_candidates {
            "/usr/lib64",
            "/usr/lib",
            "/usr/lib/x86_64-linux-gnu",
            "/usr/lib/aarch64-linux-gnu",
            "/usr/local/lib64",
            "/usr/local/lib",
        };
        for (const auto& dir : lib_candidates) {
            const std::filesystem::path base(dir);
            if (std::filesystem::exists(base / "libgtest.a") || std::filesystem::exists(base / "libgtest.so")) {
                include_dirs.push_back(*found_inc);
                return true;
            }
        }
        return false;
    }

    /// @brief Configure a template file by substituting `@VAR@` and optional `${VAR}` tokens.
    /// @param input Input template path.
    /// @param output Output destination file path.
    /// @param state Active variable scope store.
    /// @param at_only True to substitute only `@VAR@` placeholders.
    /// @param loc Source location for error diagnostics.
    /// @satisfies REQ-VL-020
    static void configure_file(
        const std::filesystem::path& input,
        const std::filesystem::path& output,
        const ScriptState& state,
        bool at_only,
        const ast::SourceLocation& loc)
    {
        std::ifstream ifs(input, std::ios::in | std::ios::binary);
        if (!ifs) {
            throw_error(loc, "failed to open configure_file input '" + input.string() + "'");
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        std::string rendered = substitute_at_vars(ss.str(), state);
        if (!at_only) {
            rendered = state.expand_text(rendered);
        }

        if (output.has_parent_path()) {
            std::filesystem::create_directories(output.parent_path());
        }
        if (std::filesystem::exists(output)) {
            std::ifstream existing(output, std::ios::in | std::ios::binary);
            if (existing) {
                std::ostringstream es;
                es << existing.rdbuf();
                if (es.str() == rendered) {
                    return;
                }
            }
        }
        std::ofstream ofs(output, std::ios::out | std::ios::binary | std::ios::trunc);
        if (!ofs) {
            throw_error(loc, "failed to write configure_file output '" + output.string() + "'");
        }
        ofs << rendered;
        if (!ofs) {
            throw_error(loc, "failed while writing configure_file output '" + output.string() + "'");
        }
    }

    /// @brief Execute a host command directly via `POSIX` `fork` and `execvp`.
    /// @param command Command vector where index zero is the executable.
    /// @param working_dir Optional working directory override.
    /// @param loc Source location for error diagnostics.
    /// @return Captured exit code, stdout, and stderr.
    /// @satisfies REQ-VL-020
    static ProcessResult execute_process(
        const std::vector<std::string>& command,
        const std::optional<std::filesystem::path>& working_dir,
        const ast::SourceLocation& loc)
    {
        if (command.empty() || command[0].empty()) {
            throw_error(loc, "execute_process requires a non-empty COMMAND");
        }

        int out_pipe[2] { -1, -1 };
        int err_pipe[2] { -1, -1 };
        if (::pipe(out_pipe) != 0 || ::pipe(err_pipe) != 0) {
            if (out_pipe[0] >= 0) {
                ::close(out_pipe[0]);
                ::close(out_pipe[1]);
            }
            if (err_pipe[0] >= 0) {
                ::close(err_pipe[0]);
                ::close(err_pipe[1]);
            }
            throw_error(loc, "execute_process failed to create pipes");
        }

        const pid_t pid = ::fork();
        if (pid < 0) {
            ::close(out_pipe[0]);
            ::close(out_pipe[1]);
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);
            throw_error(loc, "execute_process failed to fork");
        }

        if (pid == 0) {
            ::dup2(out_pipe[1], STDOUT_FILENO);
            ::dup2(err_pipe[1], STDERR_FILENO);
            ::close(out_pipe[0]);
            ::close(out_pipe[1]);
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);

            if (working_dir.has_value() && !working_dir->empty()) {
                if (::chdir(working_dir->c_str()) != 0) {
                    _exit(127);
                }
            }

            std::vector<char*> argv;
            argv.reserve(command.size() + 1);
            for (const auto& token : command) {
                argv.push_back(const_cast<char*>(token.c_str()));
            }
            argv.push_back(nullptr);
            ::execvp(argv[0], argv.data());
            _exit(127);
        }

        ::close(out_pipe[1]);
        ::close(err_pipe[1]);

        ProcessResult result;
        result.stdout_text = drain_fd(out_pipe[0]);
        result.stderr_text = drain_fd(err_pipe[0]);
        ::close(out_pipe[0]);
        ::close(err_pipe[0]);

        int status = 0;
        while (::waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                throw_error(loc, "execute_process failed waiting for child");
            }
        }
        result.exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
        return result;
    }

    /// @brief Create every listed directory path recursively.
    /// @param dirs Directory paths to create.
    /// @param loc Source location for error diagnostics.
    /// @satisfies REQ-VL-020
    static void make_directories(
        const std::vector<std::filesystem::path>& dirs,
        const ast::SourceLocation& loc)
    {
        for (const auto& dir : dirs) {
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            if (ec) {
                throw_error(loc, "failed to create directory '" + dir.string() + "': " + ec.message());
            }
        }
    }

    /// @brief Read an entire file into a string with fail-closed diagnostics.
    /// @param path Input file path.
    /// @param loc Source location for error diagnostics.
    /// @return File contents as a string.
    /// @satisfies REQ-VL-020
    static std::string read_file(const std::filesystem::path& path, const ast::SourceLocation& loc)
    {
        std::ifstream ifs(path, std::ios::in | std::ios::binary);
        if (!ifs) {
            throw_error(loc, "failed to read file '" + path.string() + "'");
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        return ss.str();
    }

    /// @brief Write text content to a file, creating parent directories first.
    /// @param path Output file path.
    /// @param content Text content to write.
    /// @param loc Source location for error diagnostics.
    /// @satisfies REQ-VL-020
    static void write_file(
        const std::filesystem::path& path,
        const std::string& content,
        const ast::SourceLocation& loc)
    {
        if (path.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(path.parent_path(), ec);
            if (ec) {
                throw_error(loc, "failed to create parent directory for '" + path.string() + "': " + ec.message());
            }
        }
        std::ofstream ofs(path, std::ios::out | std::ios::binary | std::ios::trunc);
        if (!ofs) {
            throw_error(loc, "failed to write file '" + path.string() + "'");
        }
        ofs << content;
        if (!ofs) {
            throw_error(loc, "failed while writing file '" + path.string() + "'");
        }
    }

    /// @brief Query the host machine processor identifier via `POSIX` `uname`.
    /// @return Host architecture string, or `unknown` on failure.
    /// @satisfies REQ-VL-020
    static std::string system_processor()
    {
        struct utsname info { };
        if (::uname(&info) == 0 && info.machine[0] != '\0') {
            return std::string(info.machine);
        }
        return "unknown";
    }

private:
    /// @brief Return whether a path refers to an executable regular file.
    /// @param path Candidate filesystem path.
    /// @return `true` when executable and regular.
    /// @satisfies REQ-VL-020
    static bool is_executable_file(const std::filesystem::path& path)
    {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec) || ec) {
            return false;
        }
        return ::access(path.c_str(), X_OK) == 0;
    }

    /// @brief Drain all available bytes from a `POSIX` pipe file descriptor.
    /// @param fd Readable file descriptor.
    /// @return Collected byte string.
    /// @satisfies REQ-VL-020
    static std::string drain_fd(int fd)
    {
        std::string out;
        char buf[4096];
        while (true) {
            const ssize_t n = ::read(fd, buf, sizeof(buf));
            if (n > 0) {
                out.append(buf, static_cast<std::size_t>(n));
            } else if (n == 0) {
                break;
            } else if (errno != EINTR) {
                break;
            }
        }
        return out;
    }

    /// @brief Substitute `@VAR@` tokens using active variable bindings.
    /// @param input Raw template text.
    /// @param state Active variable scope store.
    /// @return Text with `@VAR@` placeholders expanded.
    /// @satisfies REQ-VL-020
    static std::string substitute_at_vars(const std::string& input, const ScriptState& state)
    {
        std::string out;
        out.reserve(input.size());
        std::size_t i = 0;
        while (i < input.size()) {
            if (input[i] == '@') {
                std::size_t j = i + 1;
                while (j < input.size() && ((input[j] >= 'a' && input[j] <= 'z') || (input[j] >= 'A' && input[j] <= 'Z') || (input[j] >= '0' && input[j] <= '9') || input[j] == '_')) {
                    ++j;
                }
                if (j > i + 1 && j < input.size() && input[j] == '@') {
                    const std::string key = input.substr(i + 1, j - (i + 1));
                    out.append(state.get(key).value_or(""));
                    i = j + 1;
                    continue;
                }
            }
            out.push_back(input[i++]);
        }
        return out;
    }

    /// @brief Throw a formatted `std::runtime_error` with `file:line:col` context.
    /// @param loc Source location of the error.
    /// @param message Diagnostic message.
    /// @satisfies REQ-VL-020
    [[noreturn]] static void throw_error(const ast::SourceLocation& loc, const std::string& message)
    {
        throw std::runtime_error(
            loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) + ": " + message);
    }
};

} // namespace valiant::model
