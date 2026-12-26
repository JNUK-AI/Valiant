#pragma once

#include "valiant/ast/ast.hpp"

#include <cctype>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace valiant::parser {

/// @brief Recursive-descent `CMake` parser producing a Phase 1 `AST`.
/// @satisfies REQ-VL-001
class Parser {
public:
    /// @brief Construct a `Parser` over `CMake` source text.
    /// @param source Raw `CMakeLists` text input.
    /// @param file_path Source file name for `SourceLocation` diagnostics.
    /// @satisfies REQ-VL-001
    explicit Parser(std::string_view source, std::string file_path = "CMakeLists.txt")
        : source_(source)
        , file_(std::move(file_path))
    {
    }

    /// @brief Parse the entire input stream into a `File` `AST` node.
    /// @return Parsed `File` node containing all commands.
    /// @satisfies REQ-VL-001
    ast::File parse()
    {
        ast::File file;
        file.loc = current_location();

        while (true) {
            skip_whitespace_and_comments();
            if (eof()) {
                break;
            }
            file.commands.push_back(parse_command());
        }
        return file;
    }

private:
    /// @brief Return the current `SourceLocation` cursor.
    /// @return Current `SourceLocation` with one-based line and column.
    /// @satisfies REQ-VL-002
    ast::SourceLocation current_location() const
    {
        return ast::SourceLocation { line_, column_, offset_, file_ };
    }

    /// @brief Return whether the cursor reached the end of input.
    /// @return `true` at `EOF`.
    /// @satisfies REQ-VL-001
    bool eof() const noexcept
    {
        return offset_ >= source_.size();
    }

    /// @brief Peek at a character at the given lookahead offset.
    /// @param ahead Zero-based lookahead distance from current offset.
    /// @return Character at offset or null byte at `EOF`.
    /// @satisfies REQ-VL-001
    char peek(std::size_t ahead = 0) const noexcept
    {
        if (offset_ + ahead >= source_.size()) {
            return '\0';
        }
        return source_[offset_ + ahead];
    }

    /// @brief Advance the cursor by one byte and update line and column.
    /// @return Consumed character.
    /// @satisfies REQ-VL-002
    char advance() noexcept
    {
        const char c = source_[offset_++];
        if (c == '\n') {
            ++line_;
            column_ = ast::kInitialColumn;
        } else {
            ++column_;
        }
        return c;
    }

    /// @brief Throw a formatted `std::runtime_error` with `file:line:col` context.
    /// @param loc Error `SourceLocation`.
    /// @param message Diagnostic description.
    /// @satisfies REQ-VL-001
    [[noreturn]] static void throw_error(const ast::SourceLocation& loc, const std::string& message)
    {
        throw std::runtime_error(
            loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) + ": " + message);
    }

    /// @brief Return whether `c` is horizontal whitespace.
    /// @param c Character to test.
    /// @return `true` for space or horizontal tab.
    /// @satisfies REQ-VL-001
    static bool is_hspace(char c) noexcept
    {
        return (c == ' ') || (c == '\t');
    }

    /// @brief Return whether `c` is any `CMake` separation whitespace.
    /// @param c Character to test.
    /// @return `true` for space, tab, `CR`, or `LF`.
    /// @satisfies REQ-VL-001
    static bool is_space(char c) noexcept
    {
        return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n');
    }

    /// @brief Return whether `c` can start a `CMake` command identifier.
    /// @param c Character to test.
    /// @return `true` for ASCII letters or underscore.
    /// @satisfies REQ-VL-001
    static bool is_ident_start(char c) noexcept
    {
        return (std::isalpha(static_cast<unsigned char>(c)) != 0) || (c == '_');
    }

    /// @brief Return whether `c` can continue a `CMake` command identifier.
    /// @param c Character to test.
    /// @return `true` for ASCII letters, digits, or underscore.
    /// @satisfies REQ-VL-001
    static bool is_ident_cont(char c) noexcept
    {
        return (std::isalnum(static_cast<unsigned char>(c)) != 0) || (c == '_');
    }

    /// @brief Detect a Lua-style bracket opening `[=*[` at the current cursor.
    /// @return Equals sign count when matched.
    /// @satisfies REQ-VL-006
    std::optional<std::size_t> match_bracket_open() const noexcept
    {
        if (peek() != '[') {
            return std::nullopt;
        }
        std::size_t i = 1;
        while (peek(i) == '=') {
            ++i;
        }
        if (peek(i) == '[') {
            return i - 1;
        }
        return std::nullopt;
    }

    /// @brief Detect a Lua-style bracket closing `]=*]` matching `eq_count`.
    /// @param eq_count Expected number of equals signs.
    /// @return `true` when the closing delimiter matches at the cursor.
    /// @satisfies REQ-VL-006
    bool match_bracket_close(std::size_t eq_count) const noexcept
    {
        if (peek() != ']') {
            return false;
        }
        for (std::size_t i = 1; i <= eq_count; ++i) {
            if (peek(i) != '=') {
                return false;
            }
        }
        return peek(eq_count + 1) == ']';
    }

    /// @brief Skip whitespace, line comments, and bracket comments.
    /// @satisfies REQ-VL-001
    void skip_whitespace_and_comments()
    {
        while (!eof()) {
            if (is_space(peek())) {
                advance();
                continue;
            }
            if (peek() == '#') {
                const ast::SourceLocation comment_loc = current_location();
                advance();
                if (match_bracket_open().has_value()) {
                    (void)parse_bracket_argument_body(comment_loc);
                } else {
                    while (!eof() && (peek() != '\n')) {
                        advance();
                    }
                }
                continue;
            }
            break;
        }
    }

    /// @brief Parse the identifier or quoted name of one `CMake` command.
    /// @param cmd Command node receiving the parsed name.
    /// @satisfies REQ-VL-001
    void parse_command_name(ast::Command& cmd)
    {
        if (peek() == '"') {
            const ast::QuotedArgument qname = parse_quoted_argument();
            cmd.name                        = qname.value;
            cmd.is_quoted_name              = true;
            return;
        }
        if (!is_ident_start(peek())) {
            throw_error(cmd.loc, "expected command name");
        }
        while (!eof() && is_ident_cont(peek())) {
            cmd.name.push_back(advance());
        }
    }

    /// @brief Construct an unquoted parenthesis `Argument` token at `loc`.
    /// @param text Parenthesis token text.
    /// @param loc Source location of the token.
    /// @return Constructed `Argument` node.
    /// @satisfies REQ-VL-001
    static ast::Argument make_paren_argument(std::string text, const ast::SourceLocation& loc)
    {
        ast::Argument arg;
        arg.loc   = loc;
        arg.value = ast::UnquotedArgument { std::move(text), false, loc };
        return arg;
    }

    /// @brief Parse one `CMake` command invocation with its argument list.
    /// @return Parsed `Command` `AST` node.
    /// @satisfies REQ-VL-001
    ast::Command parse_command()
    {
        ast::Command cmd;
        cmd.loc = current_location();
        parse_command_name(cmd);

        while (!eof() && is_hspace(peek())) {
            advance();
        }
        if (peek() != '(') {
            throw_error(current_location(), "expected '(' after command name '" + cmd.name + "'");
        }
        advance();

        std::size_t paren_depth = 0;
        while (true) {
            skip_whitespace_and_comments();
            if (eof()) {
                throw_error(cmd.loc, "unterminated argument list for command '" + cmd.name + "'");
            }
            if (peek() == ')') {
                const ast::SourceLocation loc = current_location();
                advance();
                if (paren_depth == 0) {
                    break;
                }
                --paren_depth;
                cmd.args.push_back(make_paren_argument(")", loc));
                continue;
            }
            if (peek() == '(') {
                const ast::SourceLocation loc = current_location();
                advance();
                ++paren_depth;
                cmd.args.push_back(make_paren_argument("(", loc));
                continue;
            }
            cmd.args.push_back(parse_argument());
        }

        return cmd;
    }

    /// @brief Parse one quoted, bracket, or unquoted `Argument` node.
    /// @return Parsed `Argument` variant node.
    /// @satisfies REQ-VL-001
    ast::Argument parse_argument()
    {
        const ast::SourceLocation loc = current_location();
        ast::Argument arg;
        arg.loc = loc;

        if (match_bracket_open().has_value()) {
            arg.value = parse_bracket_argument();
            return arg;
        }
        if (peek() == '"') {
            arg.value = parse_quoted_argument();
            return arg;
        }
        arg.value = parse_unquoted_argument();
        return arg;
    }

    /// @brief Parse a bracket argument body after its opening `#` or at `[`.
    /// @param start_loc Source location of the opening bracket or comment.
    /// @return Parsed `BracketArgument` node.
    /// @satisfies REQ-VL-006
    ast::BracketArgument parse_bracket_argument_body(const ast::SourceLocation& start_loc)
    {
        const std::optional<std::size_t> eq_opt = match_bracket_open();
        const std::size_t eq_count              = *eq_opt;

        advance();
        for (std::size_t i = 0; i < eq_count; ++i) {
            advance();
        }
        advance();

        if ((peek() == '\r') && (peek(1) == '\n')) {
            advance();
            advance();
        } else if (peek() == '\n') {
            advance();
        } else {
            // Preserve content starting immediately after the opening bracket.
        }

        std::string content;
        while (!eof()) {
            if (match_bracket_close(eq_count)) {
                advance();
                for (std::size_t i = 0; i < eq_count; ++i) {
                    advance();
                }
                advance();
                return ast::BracketArgument { std::move(content), eq_count, start_loc };
            }
            content.push_back(advance());
        }
        throw_error(start_loc, "unterminated bracket argument");
    }

    /// @brief Parse a Lua-style `BracketArgument` node.
    /// @return Parsed `BracketArgument` node.
    /// @satisfies REQ-VL-006
    ast::BracketArgument parse_bracket_argument()
    {
        return parse_bracket_argument_body(current_location());
    }

    /// @brief Decode one backslash escape sequence.
    /// @param in_quoted True when scanning inside double quotes.
    /// @return Decoded character, or `std::nullopt` for quoted line continuation.
    /// @satisfies REQ-VL-004
    std::optional<char> parse_escape_sequence(bool in_quoted)
    {
        const ast::SourceLocation esc_loc = current_location();
        advance();
        if (eof()) {
            throw_error(esc_loc, "unterminated escape sequence");
        }
        const char c = peek();
        if (in_quoted && ((c == '\n') || ((c == '\r') && (peek(1) == '\n')))) {
            if (c == '\r') {
                advance();
            }
            advance();
            return std::nullopt;
        }
        if (c == 't') {
            advance();
            return '\t';
        }
        if (c == 'r') {
            advance();
            return '\r';
        }
        if (c == 'n') {
            advance();
            return '\n';
        }
        if (c == ';') {
            advance();
            return ';';
        }
        if (std::isalnum(static_cast<unsigned char>(c)) != 0) {
            throw_error(esc_loc, std::string("invalid escape sequence '\\") + c + "'");
        }
        advance();
        return c;
    }

    /// @brief Return the prefix length of a variable reference at the cursor.
    /// @return Prefix length in bytes, or zero when no reference starts here.
    /// @satisfies REQ-VL-005
    std::size_t match_var_ref_prefix() const noexcept
    {
        if (peek() != '$') {
            return 0;
        }
        if (peek(1) == '{') {
            return 2;
        }
        if (source_.substr(offset_).starts_with("$ENV{")) {
            return 5;
        }
        if (source_.substr(offset_).starts_with("$CACHE{")) {
            return 7;
        }
        return 0;
    }

    /// @brief Return whether `c` stops a variable reference scan.
    /// @param c Character to test.
    /// @return `true` when `c` cannot appear inside a variable reference.
    /// @satisfies REQ-VL-005
    static bool is_var_ref_invalid_char(char c) noexcept
    {
        return std::string_view("\\\r\n\"#() \t").find(c) != std::string_view::npos;
    }

    /// @brief Scan `${}`, `$ENV{}`, or `$CACHE{}` variable references verbatim.
    /// @param out Output string receiving preserved variable reference text.
    /// @return `true` when a variable reference was scanned.
    /// @satisfies REQ-VL-005
    bool try_scan_variable_ref(std::string& out)
    {
        const std::size_t prefix_len = match_var_ref_prefix();
        if ((prefix_len == 0) || (peek(prefix_len) == '}')) {
            return false;
        }

        std::size_t depth     = 1;
        std::size_t lookahead = prefix_len;
        while ((offset_ + lookahead < source_.size()) && (depth > 0)) {
            const char c = peek(lookahead);
            if (is_var_ref_invalid_char(c)) {
                return false;
            }
            if (c == '{') {
                ++depth;
            } else if (c == '}') {
                --depth;
            } else {
                // Non-brace characters do not change variable reference depth.
            }
            ++lookahead;
        }
        if (depth != 0) {
            return false;
        }
        for (std::size_t i = 0; i < lookahead; ++i) {
            out.push_back(advance());
        }
        return true;
    }

    /// @brief Parse a double-quoted `QuotedArgument` node.
    /// @return Parsed `QuotedArgument` node.
    /// @satisfies REQ-VL-001
    ast::QuotedArgument parse_quoted_argument()
    {
        const ast::SourceLocation loc = current_location();
        advance();
        std::string value;

        while (!eof()) {
            const char c = peek();
            if (c == '"') {
                advance();
                return ast::QuotedArgument { std::move(value), loc };
            }
            if (c == '\\') {
                const std::optional<char> decoded = parse_escape_sequence(true);
                if (decoded.has_value()) {
                    value.push_back(*decoded);
                }
                continue;
            }
            if ((c == '$') && try_scan_variable_ref(value)) {
                continue;
            }
            value.push_back(advance());
        }
        throw_error(loc, "unterminated quoted argument");
    }

    /// @brief Parse a legacy embedded double-quoted segment into `value`.
    /// @param loc Start location of the enclosing unquoted argument.
    /// @param value Output buffer receiving decoded characters.
    /// @satisfies REQ-VL-001
    void parse_legacy_quoted_segment(const ast::SourceLocation& loc, std::string& value)
    {
        advance();
        while (!eof()) {
            const char qc = peek();
            if (qc == '"') {
                advance();
                return;
            }
            if (qc == '\\') {
                const std::optional<char> decoded = parse_escape_sequence(true);
                if (decoded.has_value()) {
                    value.push_back(*decoded);
                }
                continue;
            }
            if ((qc == '$') && try_scan_variable_ref(value)) {
                continue;
            }
            value.push_back(advance());
        }
        throw_error(loc, "unterminated legacy quoted segment in unquoted argument");
    }

    /// @brief Parse an `UnquotedArgument` node including legacy embedded quotes.
    /// @return Parsed `UnquotedArgument` node.
    /// @satisfies REQ-VL-001
    ast::UnquotedArgument parse_unquoted_argument()
    {
        const ast::SourceLocation loc = current_location();
        std::string value;
        bool is_legacy = false;

        while (!eof()) {
            const char c = peek();
            if (is_space(c) || (c == '(') || (c == ')') || (c == '#')) {
                break;
            }
            if (c == '"') {
                is_legacy = true;
                parse_legacy_quoted_segment(loc, value);
                continue;
            }
            if (c == '\\') {
                const std::optional<char> decoded = parse_escape_sequence(false);
                if (decoded.has_value()) {
                    value.push_back(*decoded);
                }
                continue;
            }
            if ((c == '$') && try_scan_variable_ref(value)) {
                continue;
            }
            value.push_back(advance());
        }

        return ast::UnquotedArgument { std::move(value), is_legacy, loc };
    }

    /// @brief Raw `CMakeLists` input view.
    /// @satisfies REQ-VL-001
    std::string_view source_;
    /// @brief Source file path for diagnostics.
    /// @satisfies REQ-VL-002
    std::string file_;
    /// @brief Zero-based byte offset cursor.
    /// @satisfies REQ-VL-002
    std::size_t offset_ = ast::kInitialOffset;
    /// @brief One-based line number cursor.
    /// @satisfies REQ-VL-002
    std::size_t line_ = ast::kInitialLine;
    /// @brief One-based column number cursor.
    /// @satisfies REQ-VL-002
    std::size_t column_ = ast::kInitialColumn;
};

} // namespace valiant::parser
