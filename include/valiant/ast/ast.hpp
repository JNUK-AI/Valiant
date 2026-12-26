#pragma once

#include <cstddef>
#include <cstdint>
#include <stddef.h>
#include <string>
#include <variant>
#include <vector>

namespace valiant::ast {

/// @brief Initial one-based line number for `SourceLocation`.
/// @satisfies REQ-VL-002
inline constexpr size_t kInitialLine = 1;

/// @brief Initial one-based column number for `SourceLocation`.
/// @satisfies REQ-VL-002
inline constexpr size_t kInitialColumn = 1;

/// @brief Initial zero-based byte offset for `SourceLocation`.
/// @satisfies REQ-VL-002
inline constexpr size_t kInitialOffset = 0;

/// @brief Number of `CMake` commands supported in `Valiant`.
/// @satisfies REQ-VL-002
inline constexpr size_t kSupportedCommandCount = 31;

/// @brief Number of source file extensions supported by `MakefileGenerator`.
/// @satisfies REQ-VL-002
inline constexpr size_t kSupportedSourceExtCount = 4;

/// @brief Discriminator for the three `CMake` command argument forms.
/// @satisfies REQ-VL-003
enum class ArgumentKind : std::uint8_t {
    /// @brief Double-quoted `CMake` argument.
    /// @satisfies REQ-VL-003
    Quoted = 0,
    /// @brief Unquoted `CMake` argument.
    /// @satisfies REQ-VL-003
    Unquoted = 1,
    /// @brief Lua-style bracket `CMake` argument.
    /// @satisfies REQ-VL-003
    Bracket = 2,
};

/// @brief Source span identifying line, column, byte offset, and file name.
/// @satisfies REQ-VL-002
struct SourceLocation {
    /// @brief One-based source line number.
    /// @satisfies REQ-VL-002
    std::size_t line = kInitialLine;
    /// @brief One-based source column number.
    /// @satisfies REQ-VL-002
    std::size_t column = kInitialColumn;
    /// @brief Zero-based byte offset from the start of the file.
    /// @satisfies REQ-VL-002
    std::size_t offset = kInitialOffset;
    /// @brief Source file path string.
    /// @satisfies REQ-VL-002
    std::string file;

    /// @brief Compare two `SourceLocation` values for equality.
    /// @param other Right-hand `SourceLocation` instance.
    /// @return `true` when all fields match.
    /// @satisfies REQ-VL-002
    bool operator==(const SourceLocation& other) const = default;
};

/// @brief Double-quoted `CMake` argument after escape decoding.
/// @satisfies REQ-VL-003
struct QuotedArgument {
    /// @brief Decoded argument string value.
    /// @satisfies REQ-VL-003
    std::string value;
    /// @brief Source location of the opening quote.
    /// @satisfies REQ-VL-002
    SourceLocation loc;

    /// @brief Compare two `QuotedArgument` values for equality.
    /// @param other Right-hand `QuotedArgument` instance.
    /// @return `true` when value and location match.
    /// @satisfies REQ-VL-003
    bool operator==(const QuotedArgument& other) const = default;
};

/// @brief Unquoted `CMake` argument with legacy embedded-quote flag.
/// @satisfies REQ-VL-003
struct UnquotedArgument {
    /// @brief Decoded argument string value.
    /// @satisfies REQ-VL-003
    std::string value;
    /// @brief Flag marking legacy unquoted arguments with embedded quotes.
    /// @satisfies REQ-VL-003
    bool is_legacy = false;
    /// @brief Source location of the first character.
    /// @satisfies REQ-VL-002
    SourceLocation loc;

    /// @brief Compare two `UnquotedArgument` values for equality.
    /// @param other Right-hand `UnquotedArgument` instance.
    /// @return `true` when all fields match.
    /// @satisfies REQ-VL-003
    bool operator==(const UnquotedArgument& other) const = default;
};

/// @brief Raw Lua-style bracket `CMake` argument with matching equals count.
/// @satisfies REQ-VL-003
struct BracketArgument {
    /// @brief Raw argument text between bracket delimiters.
    /// @satisfies REQ-VL-003
    std::string value;
    /// @brief Number of equals signs in the opening and closing delimiters.
    /// @satisfies REQ-VL-003
    std::size_t bracket_count = 0;
    /// @brief Source location of the opening bracket.
    /// @satisfies REQ-VL-002
    SourceLocation loc;

    /// @brief Compare two `BracketArgument` values for equality.
    /// @param other Right-hand `BracketArgument` instance.
    /// @return `true` when all fields match.
    /// @satisfies REQ-VL-003
    bool operator==(const BracketArgument& other) const = default;
};

/// @brief Tagged union of quoted, unquoted, and bracket command arguments.
/// @satisfies REQ-VL-003
struct Argument {
    /// @brief Active argument variant holding one of the three forms.
    /// @satisfies REQ-VL-003
    std::variant<QuotedArgument, UnquotedArgument, BracketArgument> value;
    /// @brief Source location of the argument start.
    /// @satisfies REQ-VL-002
    SourceLocation loc;

    /// @brief Return the `ArgumentKind` discriminator for the active variant.
    /// @return Active `ArgumentKind` enumerator.
    /// @satisfies REQ-VL-003
    ArgumentKind kind() const noexcept
    {
        if (std::holds_alternative<QuotedArgument>(value)) {
            return ArgumentKind::Quoted;
        }
        if (std::holds_alternative<UnquotedArgument>(value)) {
            return ArgumentKind::Unquoted;
        }
        return ArgumentKind::Bracket;
    }

    /// @brief Return the string value of the active argument variant.
    /// @return Const reference to the underlying string.
    /// @satisfies REQ-VL-003
    const std::string& text() const noexcept
    {
        const QuotedArgument* q = std::get_if<QuotedArgument>(&value);
        if (q != nullptr) {
            return q->value;
        }
        const UnquotedArgument* u = std::get_if<UnquotedArgument>(&value);
        if (u != nullptr) {
            return u->value;
        }
        return std::get<BracketArgument>(value).value;
    }

    /// @brief Compare two `Argument` values for equality.
    /// @param other Right-hand `Argument` instance.
    /// @return `true` when variant and location match.
    /// @satisfies REQ-VL-003
    bool operator==(const Argument& other) const = default;
};

/// @brief Single `CMake` command invocation with name and ordered argument list.
/// @satisfies REQ-VL-002
struct Command {
    /// @brief Command identifier name.
    /// @satisfies REQ-VL-002
    std::string name;
    /// @brief Ordered list of parsed `Argument` nodes.
    /// @satisfies REQ-VL-002
    std::vector<Argument> args;
    /// @brief Flag indicating whether the command name uses quotes.
    /// @satisfies REQ-VL-002
    bool is_quoted_name = false;
    /// @brief Source location of the command name.
    /// @satisfies REQ-VL-002
    SourceLocation loc;

    /// @brief Compare two `Command` values for equality.
    /// @param other Right-hand `Command` instance.
    /// @return `true` when all fields match.
    /// @satisfies REQ-VL-002
    bool operator==(const Command& other) const = default;
};

/// @brief Root `AST` node holding all commands parsed from one `CMakeLists` file.
/// @satisfies REQ-VL-002
struct File {
    /// @brief Ordered list of top-level `Command` invocations.
    /// @satisfies REQ-VL-002
    std::vector<Command> commands;
    /// @brief Source location of the file start.
    /// @satisfies REQ-VL-002
    SourceLocation loc;

    /// @brief Compare two `File` values for equality.
    /// @param other Right-hand `File` instance.
    /// @return `true` when commands and location match.
    /// @satisfies REQ-VL-002
    bool operator==(const File& other) const = default;
};

} // namespace valiant::ast
