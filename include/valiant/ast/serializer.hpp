#pragma once

#include "valiant/ast/ast.hpp"

#include <cstddef>
#include <string>

namespace valiant::ast {

/// @brief Serialize `CMake` `AST` nodes back to equivalent `CMake` text.
/// @satisfies REQ-VL-007
class Serializer {
public:
    /// @brief Serialize a `QuotedArgument` node into double-quoted `CMake` text.
    /// @param arg `QuotedArgument` node to serialize.
    /// @return Serialized quoted argument string.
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

    /// @brief Serialize an `UnquotedArgument` node into `CMake` text.
    /// @param arg `UnquotedArgument` node to serialize.
    /// @return Serialized unquoted argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const UnquotedArgument& arg)
    {
        if (arg.value.empty()) {
            return "\"\"";
        }
        std::string out;
        out.reserve(arg.value.size());
        for (const char c : arg.value) {
            if (c == ' ' || c == '(' || c == ')' || c == '#' || c == '"' || c == '\\' || c == '[') {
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

    /// @brief Serialize a `BracketArgument` node with matching delimiter counts.
    /// @param arg `BracketArgument` node to serialize.
    /// @return Serialized bracket argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const BracketArgument& arg)
    {
        std::size_t eq_count = arg.bracket_count;
        while (true) {
            const std::string close_delim = "]" + std::string(eq_count, '=') + "]";
            const std::string candidate = arg.value + close_delim;
            if (candidate.find(close_delim) == arg.value.size()) {
                break;
            }
            ++eq_count;
        }
        const std::string equals(eq_count, '=');
        std::string out = "[" + equals + "[";
        if (!arg.value.empty() && (arg.value[0] == '\n' || arg.value.starts_with("\r\n"))) {
            out.push_back('\n');
        }
        out += arg.value;
        out += "]" + equals + "]";
        return out;
    }

    /// @brief Serialize an `Argument` variant node into `CMake` text.
    /// @param arg `Argument` node to serialize.
    /// @return Serialized argument string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const Argument& arg)
    {
        return std::visit([](const auto& inner) { return serialize(inner); }, arg.value);
    }

    /// @brief Serialize a `Command` node into a `CMake` command invocation.
    /// @param cmd `Command` node to serialize.
    /// @return Serialized command line string.
    /// @satisfies REQ-VL-007
    static std::string serialize(const Command& cmd)
    {
        std::string out = cmd.is_quoted_name
            ? serialize(QuotedArgument { cmd.name, cmd.loc })
            : cmd.name;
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

    /// @brief Serialize a `File` root `AST` node into `CMakeLists` text.
    /// @param file `File` node to serialize.
    /// @return Serialized `CMakeLists` text.
    /// @satisfies REQ-VL-007
    static std::string serialize(const File& file)
    {
        std::string out;
        for (const auto& cmd : file.commands) {
            out += serialize(cmd);
            out.push_back('\n');
        }
        return out;
    }
};

} // namespace valiant::ast
