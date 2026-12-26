#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/script_evaluator.hpp"

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <poll.h>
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
    /// @brief Collect deduplicated search directories from hints and `PATH`.
    /// @param hints Additional search directories checked before `PATH`.
    /// @return Ordered candidate search directories.
    /// @satisfies REQ-VL-020
    static std::vector<std::filesystem::path> collect_search_dirs(const std::vector<std::string>& hints)
    {
        std::vector<std::filesystem::path> dirs;
        for (const std::string& h : hints) {
            if (!h.empty()) {
                dirs.emplace_back(h);
            }
        }
        const char* path_env = std::getenv("PATH");
        if (path_env != nullptr) {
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
        return dirs;
    }

    /// @brief Locate an executable across hint directories and `PATH`.
    /// @param names Candidate executable names.
    /// @param hints Additional search directories checked before `PATH`.
    /// @return First matching executable path, or `std::nullopt`.
    /// @satisfies REQ-VL-020
    static std::optional<std::string> find_program(
        const std::vector<std::string>& names, const std::vector<std::string>& hints)
    {
        const std::vector<std::filesystem::path> dirs = collect_search_dirs(hints);
        for (const std::string& name : names) {
            const std::filesystem::path np(name);
            if (np.is_absolute()) {
                if (is_executable_file(np)) {
                    return np.generic_string();
                }
                continue;
            }
            for (const std::filesystem::path& dir : dirs) {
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
        for (const std::string& dir : inc_candidates) {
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
        for (const std::string& dir : lib_candidates) {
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
    static void configure_file(const std::filesystem::path& input, const std::filesystem::path& output,
        const ScriptState& state, bool at_only, const ast::SourceLocation& loc)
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
    static ProcessResult execute_process(const std::vector<std::string>& command,
        const std::optional<std::filesystem::path>& working_dir, const ast::SourceLocation& loc)
    {
        if (command.empty() || command[0].empty()) {
            throw_error(loc, "execute_process requires a non-empty COMMAND");
        }

        int out_pipe[2] { -1, -1 };
        int err_pipe[2] { -1, -1 };
        if ((::pipe(out_pipe) != 0) || (::pipe(err_pipe) != 0)) {
            close_pipe_pair(out_pipe);
            close_pipe_pair(err_pipe);
            throw_error(loc, "execute_process failed to create pipes");
        }

        const pid_t pid = ::fork();
        if (pid < 0) {
            close_pipe_pair(out_pipe);
            close_pipe_pair(err_pipe);
            throw_error(loc, "execute_process failed to fork");
        }

        if (pid == 0) {
            exec_child_process(command, working_dir, out_pipe, err_pipe);
        }

        ::close(out_pipe[1]);
        ::close(err_pipe[1]);

        ProcessResult result;
        drain_process_pipes(out_pipe[0], err_pipe[0], result, loc);
        result.exit_code = wait_for_child(pid, loc);
        return result;
    }

    /// @brief Create every listed directory path recursively.
    /// @param dirs Directory paths to create.
    /// @param loc Source location for error diagnostics.
    /// @satisfies REQ-VL-020
    static void make_directories(const std::vector<std::filesystem::path>& dirs, const ast::SourceLocation& loc)
    {
        for (const std::filesystem::path& dir : dirs) {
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
        const std::filesystem::path& path, const std::string& content, const ast::SourceLocation& loc)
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
        if ((::uname(&info) == 0) && (info.machine[0] != '\0')) {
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
        if ((!std::filesystem::is_regular_file(path, ec)) || static_cast<bool>(ec)) {
            return false;
        }
        return ::access(path.c_str(), X_OK) == 0;
    }

    /// @brief Set `O_NONBLOCK` on a readable pipe file descriptor.
    /// @param fd Pipe file descriptor to update.
    /// @satisfies REQ-VL-020
    static void set_nonblocking(int fd) noexcept
    {
        const int flags = ::fcntl(fd, F_GETFL, 0);
        if (flags >= 0) {
            const int updated
                = static_cast<int>(static_cast<unsigned int>(flags) | static_cast<unsigned int>(O_NONBLOCK));
            (void)::fcntl(fd, F_SETFL, updated);
        }
    }

    /// @brief Close a file descriptor when open and mark it invalid.
    /// @param fd File descriptor reference reset to `-1`.
    /// @satisfies REQ-VL-020
    static void close_if_open(int& fd) noexcept
    {
        if (fd >= 0) {
            ::close(fd);
            fd = -1;
        }
    }

    /// @brief Read all currently available bytes from one non-blocking pipe descriptor.
    /// @param fd Readable pipe file descriptor, closed and set to `-1` at `EOF` or error.
    /// @param dst Destination buffer receiving read bytes.
    /// @satisfies REQ-VL-020
    static void read_nonblocking_pipe(int& fd, std::string& dst)
    {
        constexpr std::size_t kPipeChunkBytes = 4096;
        char buf[kPipeChunkBytes];
        while (true) {
            const ssize_t n = ::read(fd, buf, sizeof(buf));
            if (n > 0) {
                dst.append(buf, static_cast<std::size_t>(n));
                continue;
            }
            if ((n < 0) && (errno == EINTR)) {
                continue;
            }
            if ((n < 0) && ((errno == EAGAIN) || (errno == EWOULDBLOCK))) {
                return;
            }
            close_if_open(fd);
            return;
        }
    }

    /// @brief Drain stdout and stderr pipes concurrently using `POSIX` `poll`.
    /// @param out_fd Readable stdout pipe descriptor, closed on return.
    /// @param err_fd Readable stderr pipe descriptor, closed on return.
    /// @param result Output record collecting both byte streams.
    /// @param loc Source location for error diagnostics.
    /// @satisfies REQ-VL-020
    static void drain_process_pipes(int& out_fd, int& err_fd, ProcessResult& result, const ast::SourceLocation& loc)
    {
        set_nonblocking(out_fd);
        set_nonblocking(err_fd);
        while ((out_fd >= 0) || (err_fd >= 0)) {
            struct pollfd fds[2] {
                { out_fd, POLLIN, 0 },
                { err_fd, POLLIN, 0 },
            };
            const int ready = ::poll(fds, 2, -1);
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                close_if_open(out_fd);
                close_if_open(err_fd);
                throw_error(loc, "execute_process failed polling pipes");
            }
            if ((out_fd >= 0) && (fds[0].revents != 0)) {
                read_nonblocking_pipe(out_fd, result.stdout_text);
            }
            if ((err_fd >= 0) && (fds[1].revents != 0)) {
                read_nonblocking_pipe(err_fd, result.stderr_text);
            }
        }
    }

    /// @brief Close both ends of a pipe descriptor pair when open.
    /// @param pipe_fds Two-element pipe descriptor array.
    /// @satisfies REQ-VL-020
    static void close_pipe_pair(int (&pipe_fds)[2]) noexcept
    {
        if (pipe_fds[0] >= 0) {
            ::close(pipe_fds[0]);
            ::close(pipe_fds[1]);
        }
    }

    /// @brief Configure child stdio pipes and invoke `POSIX` `execvp`.
    /// @param command Command vector where index zero is the executable.
    /// @param working_dir Optional working directory override.
    /// @param out_pipe Standard output pipe descriptors.
    /// @param err_pipe Standard error pipe descriptors.
    /// @satisfies REQ-VL-020
    [[noreturn]] static void exec_child_process(const std::vector<std::string>& command,
        const std::optional<std::filesystem::path>& working_dir, int (&out_pipe)[2], int (&err_pipe)[2]) noexcept
    {
        ::dup2(out_pipe[1], STDOUT_FILENO);
        ::dup2(err_pipe[1], STDERR_FILENO);
        close_pipe_pair(out_pipe);
        close_pipe_pair(err_pipe);

        if (working_dir.has_value() && !working_dir->empty()) {
            if (::chdir(working_dir->c_str()) != 0) {
                _exit(127);
            }
        }

        std::vector<std::string> mutable_args = command;
        std::vector<char*> argv;
        argv.reserve(mutable_args.size() + 1);
        for (std::string& token : mutable_args) {
            argv.push_back(token.data());
        }
        argv.push_back(nullptr);
        ::execvp(argv[0], argv.data());
        _exit(127);
    }

    /// @brief Wait for a forked child process and decode its exit code.
    /// @param pid Child process identifier.
    /// @param loc Source location for error diagnostics.
    /// @return Child exit status code.
    /// @satisfies REQ-VL-020
    static int wait_for_child(pid_t pid, const ast::SourceLocation& loc)
    {
        int status = 0;
        while (::waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                throw_error(loc, "execute_process failed waiting for child");
            }
        }
        return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
    }

    /// @brief Return whether `c` is valid inside an `@VAR@` identifier.
    /// @param c Character to inspect.
    /// @return `true` for ASCII alphanumeric characters or underscore.
    /// @satisfies REQ-VL-020
    static bool is_at_var_char(char c) noexcept
    {
        return (std::isalnum(static_cast<unsigned char>(c)) != 0) || (c == '_');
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
                while ((j < input.size()) && is_at_var_char(input[j])) {
                    ++j;
                }
                if ((j > i + 1) && (j < input.size()) && (input[j] == '@')) {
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
