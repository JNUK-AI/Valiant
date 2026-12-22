#pragma once

#include "valiant/ast/ast.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace valiant::model {

/// @brief Maximum nesting depth allowed for `include` scripts.
/// @satisfies REQ-VL-019
inline constexpr std::size_t kMaxIncludeDepth = 32;

/// @brief Maximum call depth allowed for user-defined functions.
/// @satisfies REQ-VL-019
inline constexpr std::size_t kMaxCallDepth = 64;

/// @brief Expanded command argument preserving original quoting state.
/// @satisfies REQ-VL-018
struct ExpandedArg {
    /// @brief Expanded argument text string.
    /// @satisfies REQ-VL-018
    std::string text;
    /// @brief Flag recording whether the source argument was quoted or bracketed.
    /// @satisfies REQ-VL-018
    bool was_quoted = false;
    /// @brief Source location of the originating `AST` argument.
    /// @satisfies REQ-VL-018
    ast::SourceLocation loc;
};

/// @brief Stored user-defined `CMake` function definition.
/// @satisfies REQ-VL-019
struct FunctionDef {
    /// @brief Lowercase function name.
    /// @satisfies REQ-VL-019
    std::string name;
    /// @brief Ordered formal parameter names.
    /// @satisfies REQ-VL-019
    std::vector<std::string> params;
    /// @brief Unexpanded body command sequence.
    /// @satisfies REQ-VL-019
    std::vector<ast::Command> body;
};

/// @brief Branch command range produced by splitting an `if` block.
/// @satisfies REQ-VL-019
struct IfBranchRange {
    /// @brief Index of the branch header command, or `std::nullopt` for `else`.
    /// @satisfies REQ-VL-019
    std::optional<std::size_t> condition_index;
    /// @brief Inclusive start index of body commands.
    /// @satisfies REQ-VL-019
    std::size_t body_start = 0;
    /// @brief Exclusive end index of body commands.
    /// @satisfies REQ-VL-019
    std::size_t body_end = 0;
};

/// @brief Lexical variable store, list evaluator, and control-flow helper.
/// @satisfies REQ-VL-018
class ScriptState {
public:
    /// @brief Construct a `ScriptState` initialised with one global scope.
    /// @satisfies REQ-VL-018
    ScriptState() { scopes_.emplace_back(); }

    /// @brief Push a new nested lexical scope frame.
    /// @satisfies REQ-VL-018
    void push_scope() { scopes_.emplace_back(); }

    /// @brief Pop the innermost lexical scope frame when nested.
    /// @satisfies REQ-VL-018
    void pop_scope()
    {
        if (scopes_.size() > 1) {
            scopes_.pop_back();
        }
    }

    /// @brief Bind a variable in the current scope or its parent scope.
    /// @param name Variable identifier.
    /// @param value Value string to store.
    /// @param parent_scope True to write into the enclosing scope frame.
    /// @satisfies REQ-VL-018
    void set(const std::string& name, std::string value, bool parent_scope = false)
    {
        const std::size_t idx = (parent_scope && scopes_.size() > 1) ? scopes_.size() - 2 : scopes_.size() - 1;
        scopes_[idx][name] = std::move(value);
    }

    /// @brief Bind a variable in the global root scope across active frames.
    /// @param name Variable identifier.
    /// @param value Value string to store.
    /// @satisfies REQ-VL-018
    void set_global(const std::string& name, std::string value)
    {
        scopes_[0][name] = std::move(value);
    }

    /// @brief Remove a variable binding from the current or parent scope.
    /// @param name Variable identifier to erase.
    /// @param parent_scope True to erase from the enclosing scope frame.
    /// @satisfies REQ-VL-018
    void unset(const std::string& name, bool parent_scope = false)
    {
        const std::size_t idx = (parent_scope && scopes_.size() > 1) ? scopes_.size() - 2 : scopes_.size() - 1;
        scopes_[idx].erase(name);
    }

    /// @brief Look up a variable from the innermost active lexical scope.
    /// @param name Variable identifier to resolve.
    /// @return Stored value string, or `std::nullopt` when undefined.
    /// @satisfies REQ-VL-018
    std::optional<std::string> get(const std::string& name) const
    {
        for (std::size_t i = scopes_.size(); i > 0; --i) {
            const auto it = scopes_[i - 1].find(name);
            if (it != scopes_[i - 1].end()) {
                return it->second;
            }
        }
        return std::nullopt;
    }

    /// @brief Expand normal, environment, and cache variable references in text.
    /// @param input Raw input string view.
    /// @return Expanded string with undefined references replaced by empty text.
    /// @satisfies REQ-VL-018
    std::string expand_text(std::string_view input) const
    {
        std::string current(input);
        for (std::size_t pass = 0; pass < 16; ++pass) {
            std::string next;
            next.reserve(current.size());
            bool changed = false;

            std::size_t i = 0;
            while (i < current.size()) {
                if (current[i] == '$') {
                    std::size_t prefix_len = 0;
                    bool is_env = false;
                    if (i + 1 < current.size() && current[i + 1] == '{') {
                        prefix_len = 2;
                    } else if (current.compare(i, 5, "$ENV{") == 0) {
                        prefix_len = 5;
                        is_env = true;
                    } else if (current.compare(i, 7, "$CACHE{") == 0) {
                        prefix_len = 7;
                    }

                    if (prefix_len > 0) {
                        std::size_t j = i + prefix_len;
                        bool nested = false;
                        while (j < current.size() && current[j] != '}') {
                            if (current[j] == '$' && (j + 1 < current.size() && (current[j + 1] == '{' || current.compare(j, 5, "$ENV{") == 0 || current.compare(j, 7, "$CACHE{") == 0))) {
                                nested = true;
                                break;
                            }
                            ++j;
                        }
                        if (!nested && j < current.size() && current[j] == '}') {
                            const std::string key = current.substr(i + prefix_len, j - (i + prefix_len));
                            if (is_env) {
                                const char* val = std::getenv(key.c_str());
                                if (val != nullptr) {
                                    next.append(val);
                                }
                            } else if (const auto val = get(key)) {
                                next.append(*val);
                            }
                            i = j + 1;
                            changed = true;
                            continue;
                        }
                    }
                }
                next.push_back(current[i++]);
            }

            current = std::move(next);
            if (!changed) {
                break;
            }
        }
        return current;
    }

    /// @brief Expand `AST` arguments and split unquoted semicolon lists.
    /// @param args Ordered `AST` command argument nodes.
    /// @return Expanded argument list preserving quoting flags.
    /// @satisfies REQ-VL-018
    std::vector<ExpandedArg> expand_args(const std::vector<ast::Argument>& args) const
    {
        std::vector<ExpandedArg> out;
        for (const auto& arg : args) {
            if (const auto* b = std::get_if<ast::BracketArgument>(&arg.value)) {
                out.push_back(ExpandedArg { b->value, true, arg.loc });
            } else if (const auto* q = std::get_if<ast::QuotedArgument>(&arg.value)) {
                out.push_back(ExpandedArg { expand_text(q->value), true, arg.loc });
            } else {
                const auto& u = std::get<ast::UnquotedArgument>(arg.value);
                const std::string expanded = expand_text(u.value);
                for (const std::string& item : split_list(expanded)) {
                    out.push_back(ExpandedArg { item, false, arg.loc });
                }
            }
        }
        return out;
    }

    /// @brief Append items to a semicolon-delimited list variable.
    /// @param name Target variable name.
    /// @param items New item strings to append.
    /// @satisfies REQ-VL-018
    void list_append(const std::string& name, const std::vector<std::string>& items)
    {
        std::string value = get(name).value_or("");
        for (const auto& item : items) {
            if (!value.empty()) {
                value.push_back(';');
            }
            value.append(item);
        }
        set(name, std::move(value));
    }

    /// @brief Remove matching items from a semicolon-delimited list variable.
    /// @param name Target variable name.
    /// @param items Item values to remove.
    /// @satisfies REQ-VL-018
    void list_remove_item(const std::string& name, const std::vector<std::string>& items)
    {
        const std::optional<std::string> existing = get(name);
        if (!existing.has_value()) {
            return;
        }
        std::unordered_set<std::string> remove_set(items.begin(), items.end());
        std::vector<std::string> kept;
        for (std::string& entry : split_list(*existing)) {
            if (!remove_set.contains(entry)) {
                kept.push_back(std::move(entry));
            }
        }
        set(name, join_list(kept));
    }

    /// @brief Extract a filename component using `CMake` component modes.
    /// @param raw_path Input file path string.
    /// @param mode Component mode (`NAME_WE`, `NAME`, `DIRECTORY`, `PATH`, or `EXT`).
    /// @param loc Source location for error diagnostics.
    /// @return Extracted component string.
    /// @satisfies REQ-VL-018
    static std::string get_filename_component(
        const std::string& raw_path,
        const std::string& mode,
        const ast::SourceLocation& loc)
    {
        const std::filesystem::path p(raw_path);
        if (mode == "NAME") {
            return p.filename().generic_string();
        }
        if (mode == "NAME_WE") {
            const std::string fname = p.filename().string();
            const std::size_t dot = fname.find('.');
            return (dot == std::string::npos) ? fname : fname.substr(0, dot);
        }
        if (mode == "EXT") {
            const std::string fname = p.filename().string();
            const std::size_t dot = fname.find('.');
            return (dot == std::string::npos) ? std::string() : fname.substr(dot);
        }
        if (mode == "DIRECTORY" || mode == "PATH") {
            const std::filesystem::path parent = p.parent_path();
            return parent.empty() ? std::string(".") : parent.generic_string();
        }
        throw_error(loc, "unsupported get_filename_component mode '" + mode + "'");
    }

    /// @brief Parse keyword arguments into `<prefix>_*` variables.
    /// @param prefix Output variable prefix.
    /// @param options_str Semicolon list of boolean option keywords.
    /// @param one_val_str Semicolon list of single-value keywords.
    /// @param multi_val_str Semicolon list of multi-value keywords.
    /// @param args Expanded argument tokens to parse.
    /// @satisfies REQ-VL-018
    void parse_arguments(
        const std::string& prefix,
        const std::string& options_str,
        const std::string& one_val_str,
        const std::string& multi_val_str,
        const std::vector<std::string>& args)
    {
        std::unordered_set<std::string> options;
        std::unordered_set<std::string> one_vals;
        std::unordered_set<std::string> multi_vals;

        for (const auto& opt : split_list(options_str)) {
            options.insert(opt);
            set(prefix + "_" + opt, "FALSE");
        }
        for (const auto& k : split_list(one_val_str)) {
            one_vals.insert(k);
            unset(prefix + "_" + k);
        }
        for (const auto& k : split_list(multi_val_str)) {
            multi_vals.insert(k);
            unset(prefix + "_" + k);
        }

        std::vector<std::string> unparsed;
        std::unordered_map<std::string, std::vector<std::string>> multi_acc;
        std::string active_one;
        std::string active_multi;

        for (const auto& tok : args) {
            if (options.contains(tok)) {
                set(prefix + "_" + tok, "TRUE");
                active_one.clear();
                active_multi.clear();
            } else if (one_vals.contains(tok)) {
                active_one = tok;
                active_multi.clear();
            } else if (multi_vals.contains(tok)) {
                active_multi = tok;
                active_one.clear();
            } else if (!active_one.empty()) {
                set(prefix + "_" + active_one, tok);
                active_one.clear();
            } else if (!active_multi.empty()) {
                multi_acc[active_multi].push_back(tok);
            } else {
                unparsed.push_back(tok);
            }
        }

        for (const auto& [k, vals] : multi_acc) {
            set(prefix + "_" + k, join_list(vals));
        }
        if (unparsed.empty()) {
            unset(prefix + "_UNPARSED_ARGUMENTS");
        } else {
            set(prefix + "_UNPARSED_ARGUMENTS", join_list(unparsed));
        }
    }

    /// @brief Split a semicolon-delimited `CMake` list string omitting empty items.
    /// @param text Input semicolon-delimited text.
    /// @return Vector of non-empty list items.
    /// @satisfies REQ-VL-018
    static std::vector<std::string> split_list(std::string_view text)
    {
        std::vector<std::string> out;
        std::size_t start = 0;
        while (start <= text.size()) {
            const std::size_t sep = text.find(';', start);
            const std::size_t end = (sep == std::string_view::npos) ? text.size() : sep;
            if (end > start) {
                out.emplace_back(text.substr(start, end - start));
            }
            if (sep == std::string_view::npos) {
                break;
            }
            start = sep + 1;
        }
        return out;
    }

    /// @brief Join string items with semicolon separators.
    /// @param items Ordered list items.
    /// @return Semicolon-delimited list string.
    /// @satisfies REQ-VL-018
    static std::string join_list(const std::vector<std::string>& items)
    {
        std::string out;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i > 0) {
                out.push_back(';');
            }
            out.append(items[i]);
        }
        return out;
    }

    /// @brief Convert an ASCII string to lowercase.
    /// @param s Input string view.
    /// @return Lowercase string copy.
    /// @satisfies REQ-VL-018
    static std::string to_lower(std::string_view s)
    {
        std::string out;
        out.reserve(s.size());
        for (const char c : s) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return out;
    }

    /// @brief Execute a `CMake` `string(...)` transformation command.
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for error diagnostics.
    /// @satisfies REQ-VL-025
    void eval_string_op(const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
        if (args.empty()) {
            throw_error(loc, "string requires a subcommand");
        }
        const std::string& sub = args[0].text;
        if (sub == "FIND") {
            if (args.size() < 4 || args.size() > 5) {
                throw_error(loc, "string(FIND) requires <string> <substring> <out_var> [REVERSE]");
            }
            const bool reverse = (args.size() == 5);
            if (reverse && args[4].text != "REVERSE") {
                throw_error(args[4].loc, "unexpected option '" + args[4].text + "' in string(FIND)");
            }
            const std::size_t pos = reverse
                ? args[1].text.rfind(args[2].text)
                : args[1].text.find(args[2].text);
            set(args[3].text, pos == std::string::npos ? "-1" : std::to_string(pos));
            return;
        }
        if (sub == "SUBSTRING") {
            if (args.size() != 5) {
                throw_error(loc, "string(SUBSTRING) requires <string> <begin> <length> <out_var>");
            }
            const std::string& src = args[1].text;
            const std::int64_t begin = eval_math_expr(args[2].text, args[2].loc);
            const std::int64_t length = eval_math_expr(args[3].text, args[3].loc);
            if (begin < 0 || static_cast<std::size_t>(begin) > src.size()) {
                throw_error(args[2].loc, "string(SUBSTRING) begin index out of range");
            }
            if (length < -1) {
                throw_error(args[3].loc, "string(SUBSTRING) length must be >= -1");
            }
            const std::size_t ubegin = static_cast<std::size_t>(begin);
            const std::size_t count = (length == -1) ? std::string::npos : static_cast<std::size_t>(length);
            set(args[4].text, src.substr(ubegin, count));
            return;
        }
        if (sub == "APPEND" || sub == "PREPEND") {
            if (args.size() < 2) {
                throw_error(loc, "string(" + sub + ") requires a variable name");
            }
            std::string extra;
            for (std::size_t i = 2; i < args.size(); ++i) {
                extra.append(args[i].text);
            }
            const std::string current = get(args[1].text).value_or("");
            set(args[1].text, (sub == "APPEND") ? (current + extra) : (extra + current));
            return;
        }
        if (sub == "REPLACE") {
            if (args.size() < 4) {
                throw_error(loc, "string(REPLACE) requires <match> <replace> <out_var> [inputs...]");
            }
            const std::string& needle = args[1].text;
            if (needle.empty()) {
                throw_error(args[1].loc, "string(REPLACE) match string must not be empty");
            }
            std::string input;
            for (std::size_t i = 4; i < args.size(); ++i) {
                input.append(args[i].text);
            }
            std::string out;
            std::size_t pos = 0;
            while (pos <= input.size()) {
                const std::size_t hit = input.find(needle, pos);
                if (hit == std::string::npos) {
                    out.append(input, pos, std::string::npos);
                    break;
                }
                out.append(input, pos, hit - pos);
                out.append(args[2].text);
                pos = hit + needle.size();
            }
            set(args[3].text, std::move(out));
            return;
        }
        if (sub == "REGEX") {
            if (args.size() < 4) {
                throw_error(loc, "string(REGEX) requires mode, pattern, output, and inputs");
            }
            const std::string& mode = args[1].text;
            if (mode == "REPLACE" && args.size() >= 5) {
                std::string input;
                for (std::size_t i = 5; i < args.size(); ++i) {
                    input.append(args[i].text);
                }
                const std::regex re(args[2].text);
                set(args[4].text, std::regex_replace(input, re, args[3].text));
                return;
            }
            if (mode == "MATCH") {
                std::string input;
                for (std::size_t i = 4; i < args.size(); ++i) {
                    input.append(args[i].text);
                }
                const std::regex re(args[2].text);
                std::smatch m;
                set(args[3].text, std::regex_search(input, m, re) ? m.str(0) : std::string());
                return;
            }
            throw_error(args[1].loc, "unsupported string(REGEX) mode '" + mode + "'");
        }
        if (sub == "TOUPPER" || sub == "TOLOWER" || sub == "STRIP" || sub == "LENGTH" || sub == "MAKE_C_IDENTIFIER") {
            if (args.size() != 3) {
                throw_error(loc, "string(" + sub + ") requires <string> <out_var>");
            }
            const std::string& src = args[1].text;
            if (sub == "LENGTH") {
                set(args[2].text, std::to_string(src.size()));
                return;
            }
            if (sub == "TOUPPER") {
                std::string out;
                out.reserve(src.size());
                for (const char c : src) {
                    out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
                }
                set(args[2].text, std::move(out));
                return;
            }
            if (sub == "TOLOWER") {
                set(args[2].text, to_lower(src));
                return;
            }
            if (sub == "STRIP") {
                std::size_t first = 0;
                while (first < src.size() && std::isspace(static_cast<unsigned char>(src[first])) != 0) {
                    ++first;
                }
                std::size_t last = src.size();
                while (last > first && std::isspace(static_cast<unsigned char>(src[last - 1])) != 0) {
                    --last;
                }
                set(args[2].text, src.substr(first, last - first));
                return;
            }
            std::string ident;
            ident.reserve(src.size());
            for (const char c : src) {
                ident.push_back(std::isalnum(static_cast<unsigned char>(c)) != 0 ? c : '_');
            }
            set(args[2].text, std::move(ident));
            return;
        }
        throw_error(args[0].loc, "unsupported string subcommand '" + sub + "'");
    }

    /// @brief Evaluate a signed 64-bit integer expression for `math(EXPR ...)`.
    /// @param expr Expression text containing integers and arithmetic operators.
    /// @param loc Source location for error diagnostics.
    /// @return Computed 64-bit signed integer result.
    /// @satisfies REQ-VL-025
    static std::int64_t eval_math_expr(std::string_view expr, const ast::SourceLocation& loc)
    {
        std::size_t pos = 0;
        const auto skip_ws = [&]() {
            while (pos < expr.size() && std::isspace(static_cast<unsigned char>(expr[pos])) != 0) {
                ++pos;
            }
        };

        std::function<std::int64_t()> parse_add;
        std::function<std::int64_t()> parse_mul;
        std::function<std::int64_t()> parse_unary;
        std::function<std::int64_t()> parse_primary;

        parse_primary = [&]() -> std::int64_t {
            skip_ws();
            if (pos >= expr.size()) {
                throw_error(loc, "unexpected end of math expression");
            }
            if (expr[pos] == '(') {
                ++pos;
                const std::int64_t val = parse_add();
                skip_ws();
                if (pos >= expr.size() || expr[pos] != ')') {
                    throw_error(loc, "unterminated '(' in math expression");
                }
                ++pos;
                return val;
            }
            const std::size_t start = pos;
            int base = 10;
            if (pos + 1 < expr.size() && expr[pos] == '0' && (expr[pos + 1] == 'x' || expr[pos + 1] == 'X')) {
                base = 16;
                pos += 2;
                while (pos < expr.size() && std::isxdigit(static_cast<unsigned char>(expr[pos])) != 0) {
                    ++pos;
                }
            } else {
                while (pos < expr.size() && std::isdigit(static_cast<unsigned char>(expr[pos])) != 0) {
                    ++pos;
                }
            }
            if (pos == start || (base == 16 && pos == start + 2)) {
                throw_error(loc, "invalid token in math expression '" + std::string(expr) + "'");
            }
            const std::string tok(expr.substr(start, pos - start));
            return std::stoll(tok, nullptr, base);
        };

        parse_unary = [&]() -> std::int64_t {
            skip_ws();
            if (pos < expr.size() && expr[pos] == '+') {
                ++pos;
                return parse_unary();
            }
            if (pos < expr.size() && expr[pos] == '-') {
                ++pos;
                return -parse_unary();
            }
            return parse_primary();
        };

        parse_mul = [&]() -> std::int64_t {
            std::int64_t lhs = parse_unary();
            while (true) {
                skip_ws();
                if (pos >= expr.size() || (expr[pos] != '*' && expr[pos] != '/' && expr[pos] != '%')) {
                    break;
                }
                const char op = expr[pos++];
                const std::int64_t rhs = parse_unary();
                if ((op == '/' || op == '%') && rhs == 0) {
                    throw_error(loc, "division by zero in math expression");
                }
                if (op == '*') {
                    lhs *= rhs;
                } else if (op == '/') {
                    lhs /= rhs;
                } else {
                    lhs %= rhs;
                }
            }
            return lhs;
        };

        parse_add = [&]() -> std::int64_t {
            std::int64_t lhs = parse_mul();
            while (true) {
                skip_ws();
                if (pos >= expr.size() || (expr[pos] != '+' && expr[pos] != '-')) {
                    break;
                }
                const char op = expr[pos++];
                const std::int64_t rhs = parse_mul();
                lhs = (op == '+') ? (lhs + rhs) : (lhs - rhs);
            }
            return lhs;
        };

        const std::int64_t value = parse_add();
        skip_ws();
        if (pos != expr.size()) {
            throw_error(loc, "unexpected trailing text in math expression '" + std::string(expr) + "'");
        }
        return value;
    }

    /// @brief Evaluate whether a `CMake` value string represents boolean truth.
    /// @param value Input value string.
    /// @return `true` when the value denotes truth.
    /// @satisfies REQ-VL-019
    static bool is_truthy(std::string_view value)
    {
        if (value.empty()) {
            return false;
        }
        std::string upper;
        upper.reserve(value.size());
        for (const char c : value) {
            upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
        if (upper == "0" || upper == "OFF" || upper == "NO" || upper == "FALSE" || upper == "N" || upper == "IGNORE" || upper == "NOTFOUND" || upper.ends_with("-NOTFOUND")) {
            return false;
        }
        if (upper == "1" || upper == "ON" || upper == "YES" || upper == "TRUE" || upper == "Y") {
            return true;
        }
        const std::string text(value);
        char* end_ptr = nullptr;
        const double num = std::strtod(text.c_str(), &end_ptr);
        if (end_ptr != nullptr && *end_ptr == '\0') {
            return num != 0.0;
        }
        return true;
    }

    /// @brief Evaluate a `CMake` `if` condition token list.
    /// @param args Expanded condition tokens.
    /// @param target_exists Callback checking whether a target name exists.
    /// @param loc Source location of the `if` command.
    /// @return Boolean condition outcome.
    /// @satisfies REQ-VL-019
    bool eval_if_condition(
        const std::vector<ExpandedArg>& args,
        const std::function<bool(const std::string&)>& target_exists,
        const ast::SourceLocation& loc) const
    {
        std::size_t pos = 0;
        const auto at_end = [&]() noexcept { return pos >= args.size(); };
        const auto resolve_value = [&](const ExpandedArg& arg) {
            if (arg.was_quoted) {
                return arg.text;
            }
            if (const auto val = get(arg.text)) {
                return *val;
            }
            return arg.text;
        };
        const auto eval_atom = [&](const ExpandedArg& arg) {
            std::string upper;
            upper.reserve(arg.text.size());
            for (const char c : arg.text) {
                upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
            }
            if (upper == "1" || upper == "ON" || upper == "YES" || upper == "TRUE" || upper == "Y") {
                return true;
            }
            if (!arg.was_quoted) {
                if (upper == "0" || upper == "OFF" || upper == "NO" || upper == "FALSE" || upper == "N" || upper == "IGNORE" || upper == "NOTFOUND" || upper.ends_with("-NOTFOUND")) {
                    return false;
                }
                if (const auto val = get(arg.text)) {
                    return is_truthy(*val);
                }
                return false;
            }
            if (!arg.text.empty()) {
                char* end_ptr = nullptr;
                const double num = std::strtod(arg.text.c_str(), &end_ptr);
                if (end_ptr != nullptr && *end_ptr == '\0') {
                    return num != 0.0;
                }
            }
            return false;
        };

        std::function<bool()> parse_or;
        std::function<bool()> parse_and;
        std::function<bool()> parse_not;
        std::function<bool()> parse_primary;

        parse_primary = [&]() -> bool {
            if (at_end()) {
                throw_error(loc, "unexpected end of if condition");
            }
            if (!args[pos].was_quoted && args[pos].text == "(") {
                ++pos;
                const bool inner = parse_or();
                if (at_end() || args[pos].was_quoted || args[pos].text != ")") {
                    throw_error(loc, "unterminated '(' in if condition");
                }
                ++pos;
                return inner;
            }
            if (!args[pos].was_quoted && args[pos].text == "DEFINED") {
                ++pos;
                if (at_end()) {
                    throw_error(loc, "DEFINED requires a variable name");
                }
                const std::string name = args[pos++].text;
                if (name.starts_with("ENV{") && name.ends_with("}")) {
                    const std::string env_key = name.substr(4, name.size() - 5);
                    return std::getenv(env_key.c_str()) != nullptr;
                }
                return get(name).has_value();
            }
            if (!args[pos].was_quoted && args[pos].text == "EXISTS") {
                ++pos;
                if (at_end()) {
                    throw_error(loc, "EXISTS requires a path");
                }
                return std::filesystem::exists(args[pos++].text);
            }
            if (!args[pos].was_quoted && args[pos].text == "TARGET") {
                ++pos;
                if (at_end()) {
                    throw_error(loc, "TARGET requires a target name");
                }
                return target_exists(args[pos++].text);
            }
            if (pos + 2 < args.size() && !args[pos + 1].was_quoted) {
                const std::string& op = args[pos + 1].text;
                if (op == "STREQUAL") {
                    const std::string lhs = resolve_value(args[pos]);
                    const std::string rhs = resolve_value(args[pos + 2]);
                    pos += 3;
                    return lhs == rhs;
                }
                if (op == "EQUAL") {
                    const std::string lhs = resolve_value(args[pos]);
                    const std::string rhs = resolve_value(args[pos + 2]);
                    pos += 3;
                    char* end_l = nullptr;
                    char* end_r = nullptr;
                    const double dl = std::strtod(lhs.c_str(), &end_l);
                    const double dr = std::strtod(rhs.c_str(), &end_r);
                    return end_l != nullptr && *end_l == '\0' && end_r != nullptr && *end_r == '\0' && !lhs.empty() && !rhs.empty() && dl == dr;
                }
                if (op == "MATCHES") {
                    const std::string lhs = resolve_value(args[pos]);
                    const std::string rhs = resolve_value(args[pos + 2]);
                    pos += 3;
                    const std::regex re(rhs);
                    return std::regex_search(lhs, re);
                }
            }
            return eval_atom(args[pos++]);
        };

        parse_not = [&]() -> bool {
            if (!at_end() && !args[pos].was_quoted && args[pos].text == "NOT") {
                ++pos;
                return !parse_not();
            }
            return parse_primary();
        };

        parse_and = [&]() -> bool {
            bool lhs = parse_not();
            while (!at_end() && !args[pos].was_quoted && args[pos].text == "AND") {
                ++pos;
                const bool rhs = parse_not();
                lhs = lhs && rhs;
            }
            return lhs;
        };

        parse_or = [&]() -> bool {
            bool lhs = parse_and();
            while (!at_end() && !args[pos].was_quoted && args[pos].text == "OR") {
                ++pos;
                const bool rhs = parse_and();
                lhs = lhs || rhs;
            }
            return lhs;
        };

        const bool result = parse_or();
        if (pos != args.size()) {
            throw_error(loc, "unexpected token '" + args[pos].text + "' in if condition");
        }
        return result;
    }

    /// @brief Locate the matching closing command for a nested block construct.
    /// @param cmds Command list slice.
    /// @param start Index of the opening command.
    /// @param open_kw Lowercase opening command name.
    /// @param close_kw Lowercase closing command name.
    /// @return Index of the matching closing command.
    /// @satisfies REQ-VL-019
    static std::size_t find_matching_end(
        const std::vector<ast::Command>& cmds,
        std::size_t start,
        std::string_view open_kw,
        std::string_view close_kw)
    {
        std::size_t depth = 1;
        for (std::size_t i = start + 1; i < cmds.size(); ++i) {
            const std::string name = to_lower(cmds[i].name);
            if (name == open_kw) {
                ++depth;
            } else if (name == close_kw) {
                --depth;
                if (depth == 0) {
                    return i;
                }
            }
        }
        throw_error(cmds[start].loc, "unterminated '" + std::string(open_kw) + "' block");
    }

    /// @brief Split an `if`..`elseif`..`else`..`endif` block into branch ranges.
    /// @param cmds Command list slice.
    /// @param start Index of the `if` command.
    /// @param end_idx Output index receiving the matching `endif` command index.
    /// @return Ordered branch ranges inside the block.
    /// @satisfies REQ-VL-019
    static std::vector<IfBranchRange> split_if_branches(
        const std::vector<ast::Command>& cmds,
        std::size_t start,
        std::size_t& end_idx)
    {
        std::vector<IfBranchRange> branches;
        std::size_t depth = 0;
        IfBranchRange current { start, start + 1, 0 };
        bool saw_else = false;

        for (std::size_t i = start + 1; i < cmds.size(); ++i) {
            const std::string name = to_lower(cmds[i].name);
            if (name == "if") {
                ++depth;
            } else if (name == "endif") {
                if (depth == 0) {
                    current.body_end = i;
                    branches.push_back(current);
                    end_idx = i;
                    return branches;
                }
                --depth;
            } else if (depth == 0 && (name == "elseif" || name == "else")) {
                if (saw_else) {
                    throw_error(cmds[i].loc, "unexpected '" + name + "' after 'else'");
                }
                current.body_end = i;
                branches.push_back(current);
                if (name == "else") {
                    saw_else = true;
                    current = IfBranchRange { std::nullopt, i + 1, 0 };
                } else {
                    current = IfBranchRange { i, i + 1, 0 };
                }
            }
        }
        throw_error(cmds[start].loc, "unterminated 'if' block");
    }

private:
    /// @brief Throw a formatted `std::runtime_error` with `file:line:col` context.
    /// @param loc Error source location.
    /// @param message Diagnostic text.
    /// @satisfies REQ-VL-018
    [[noreturn]] static void throw_error(const ast::SourceLocation& loc, const std::string& message)
    {
        throw std::runtime_error(
            loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) + ": " + message);
    }

    /// @brief Active stack of lexical variable scope maps.
    /// @satisfies REQ-VL-018
    std::vector<std::unordered_map<std::string, std::string>> scopes_;
};

} // namespace valiant::model
