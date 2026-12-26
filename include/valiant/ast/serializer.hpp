#pragma once

#include "valiant/ast/ast.hpp"

#include <cstddef>
#include <string>

namespace valiant::ast {

/// @brief Serialise `CMake` `AST` nodes back to equivalent `CMake` text.
/// @satisfies REQ-VL-007
class Serializer {
public:
    /// @brief Serialise a `QuotedArgument` node into double-quoted `CMake` text.
    /// @param arg `QuotedArgument` node to serialise.
    /// @return Serialised quoted argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const QuotedArgument& arg)
    {
        std::string out;
        out.reserve(arg.value.size() + 2);
        out.push_back('"');
        for (const char c : arg.value) {
            if (c == '\\') {
                out += "\\\\";
            } else if (c == '"') {
                out += "\\\"";
            } else if (c == '\t') {
                out += "\\t";
            } else if (c == '\r') {
                out += "\\r";
            } else if (c == '\n') {
                out += "\\n";
            } else {
                out.push_back(c);
            }
        }
        out.push_back('"');
        return out;
    }

    /// @brief Return whether `c` requires a backslash escape in unquoted text.
    /// @param c Character to inspect.
    /// @return `true` when `c` needs escaping.
    /// @satisfies REQ-VL-007
    static bool is_unquoted_escape_char(char c) noexcept
    {
        return std::string_view(" ()#\"\\[").find(c) != std::string_view::npos;
    }

    /// @brief Serialise an `UnquotedArgument` node into `CMake` text.
    /// @param arg `UnquotedArgument` node to serialise.
    /// @return Serialised unquoted argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const UnquotedArgument& arg)
    {
        if (arg.value.empty()) {
            return "\"\"";
        }
        std::string out;
        out.reserve(arg.value.size());
        for (const char c : arg.value) {
            if (is_unquoted_escape_char(c)) {
                out.push_back('\\');
                out.push_back(c);
            } else if (c == '\t') {
                out += "\\t";
            } else if (c == '\r') {
                out += "\\r";
            } else if (c == '\n') {
                out += "\\n";
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    /// @brief Serialise a `BracketArgument` node with matching delimiter counts.
    /// @param arg `BracketArgument` node to serialise.
    /// @return Serialised bracket argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const BracketArgument& arg)
    {
        std::size_t eq_count = arg.bracket_count;
        while (true) {
            const std::string close_delim = "]" + std::string(eq_count, '=') + "]";
            const std::string candidate   = arg.value + close_delim;
            if (candidate.find(close_delim) == arg.value.size()) {
                break;
            }
            ++eq_count;
        }
        const std::string equals(eq_count, '=');
        std::string out = "[" + equals + "[";
        if ((!arg.value.empty()) && ((arg.value[0] == '\n') || arg.value.starts_with("\r\n"))) {
            out.push_back('\n');
        }
        out += arg.value;
        out += "]" + equals + "]";
        return out;
    }

    /// @brief Serialise an `Argument` variant node into `CMake` text.
    /// @param arg `Argument` node to serialise.
    /// @return Serialised argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const Argument& arg)
    {
        return std::visit([](const auto& inner) { return serialize(inner); }, arg.value);
    }

    /// @brief Serialise a `Command` node into a `CMake` command invocation.
    /// @param cmd `Command` node to serialise.
    /// @return Serialised command line string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const Command& cmd)
    {
        std::string out = cmd.is_quoted_name ? serialize(QuotedArgument { cmd.name, cmd.loc }) : cmd.name;
        out.push_back('(');
        for (std::size_t i = 0; i < cmd.args.size(); ++i) {
            if (i > 0) {
                out.push_back(' ');
            }
            out += serialize(cmd.args[i]);
        }
        out.push_back(')');
        return out;
    }

    /// @brief Serialise a `File` root `AST` node into `CMakeLists` text.
    /// @param file `File` node to serialise.
    /// @return Serialised `CMakeLists` text.
    /// @satisfies REQ-VL-007
    static std::string serialize(const File& file)
    {
        std::string out;
        for (const Command& cmd : file.commands) {
            out += serialize(cmd);
            out.push_back('\n');
        }
        return out;
    }
};

} // namespace valiant::ast
