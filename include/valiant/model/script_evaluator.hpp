#pragma once

#include "valiant/ast/ast.hpp"
#include "valiant/model/script_expressions.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <limits>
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
    ScriptState()
    {
        scopes_.emplace_back();
    }

    /// @brief Push a new nested lexical scope frame.
    /// @satisfies REQ-VL-018
    void push_scope()
    {
        scopes_.emplace_back();
    }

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
        const std::size_t idx = (parent_scope && (scopes_.size() > 1)) ? scopes_.size() - 2 : scopes_.size() - 1;
        scopes_[idx][name]    = std::move(value);
    }

    /// @brief Bind a variable in the global root scope across active frames.
    /// @param name Variable identifier.
    /// @param value Value string to store.
    /// @satisfies REQ-VL-018
    void set_global(const std::string& name, std::string value)
    {
        scopes_.front().insert_or_assign(name, std::move(value));
    }

    /// @brief Remove a variable binding from the current or parent scope.
    /// @param name Variable identifier to erase.
    /// @param parent_scope True to erase from the enclosing scope frame.
    /// @satisfies REQ-VL-018
    void unset(const std::string& name, bool parent_scope = false)
    {
        const std::size_t idx = (parent_scope && (scopes_.size() > 1)) ? scopes_.size() - 2 : scopes_.size() - 1;
        scopes_[idx].erase(name);
    }

    /// @brief Look up a variable from the innermost active lexical scope.
    /// @param name Variable identifier to resolve.
    /// @return Stored value string, or `std::nullopt` when undefined.
    /// @satisfies REQ-VL-018
    std::optional<std::string> get(const std::string& name) const
    {
        for (std::size_t i = scopes_.size(); i > 0; --i) {
            const std::unordered_map<std::string, std::string>::const_iterator it = scopes_[i - 1].find(name);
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
            bool changed     = false;
            std::string next = expand_text_once(current, changed);
            current          = std::move(next);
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
        for (const ast::Argument& arg : args) {
            const ast::BracketArgument* b = std::get_if<ast::BracketArgument>(&arg.value);
            const ast::QuotedArgument* q  = std::get_if<ast::QuotedArgument>(&arg.value);
            if (b != nullptr) {
                out.push_back(ExpandedArg { b->value, true, arg.loc });
            } else if (q != nullptr) {
                out.push_back(ExpandedArg { expand_text(q->value), true, arg.loc });
            } else {
                const ast::UnquotedArgument& u = std::get<ast::UnquotedArgument>(arg.value);
                const std::string expanded     = expand_text(u.value);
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
        for (const std::string& item : items) {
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
        const std::string& raw_path, const std::string& mode, const ast::SourceLocation& loc)
    {
        const std::filesystem::path p(raw_path);
        if (mode == "NAME") {
            return p.filename().generic_string();
        }
        if (mode == "NAME_WE") {
            const std::string fname = p.filename().string();
            const std::size_t dot   = fname.find('.');
            return (dot == std::string::npos) ? fname : fname.substr(0, dot);
        }
        if (mode == "EXT") {
            const std::string fname = p.filename().string();
            const std::size_t dot   = fname.find('.');
            return (dot == std::string::npos) ? std::string() : fname.substr(dot);
        }
        if ((mode == "DIRECTORY") || (mode == "PATH")) {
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
    void parse_arguments(const std::string& prefix, const std::string& options_str, const std::string& one_val_str,
        const std::string& multi_val_str, const std::vector<std::string>& args)
    {
        const std::unordered_set<std::string> options    = init_keyword_set(prefix, options_str, true);
        const std::unordered_set<std::string> one_vals   = init_keyword_set(prefix, one_val_str, false);
        const std::unordered_set<std::string> multi_vals = init_keyword_set(prefix, multi_val_str, false);
        std::vector<std::string> unparsed;
        std::unordered_map<std::string, std::vector<std::string>> multi_acc;
        std::string active_one;
        std::string active_multi;

        for (const std::string& tok : args) {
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
        for (const std::pair<const std::string, std::vector<std::string>>& entry : multi_acc) {
            set(prefix + "_" + entry.first, join_list(entry.second));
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
            eval_string_find(args, loc);
            return;
        }
        if (sub == "SUBSTRING") {
            eval_string_substring(args, loc);
            return;
        }
        if ((sub == "APPEND") || (sub == "PREPEND")) {
            eval_string_affix(sub, args, loc);
            return;
        }
        if (sub == "REPLACE") {
            eval_string_replace(args, loc);
            return;
        }
        if (sub == "REGEX") {
            eval_string_regex(args, loc);
            return;
        }
        if (eval_string_unary(sub, args, loc)) {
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
        ScriptExpressions::MathExprParser parser(expr, loc);
        return parser.evaluate();
    }

    /// @brief Evaluate whether a `CMake` value string represents boolean truth.
    /// @param value Input value string.
    /// @return `true` when the value denotes truth.
    /// @satisfies REQ-VL-019
    static bool is_truthy(std::string_view value)
    {
        return ScriptExpressions::is_truthy(value);
    }

    /// @brief Evaluate a `CMake` `if` condition token list.
    /// @param args Expanded condition tokens.
    /// @param target_exists Callback checking whether a target name exists.
    /// @param loc Source location of the `if` command.
    /// @return Boolean condition outcome.
    /// @satisfies REQ-VL-019
    bool eval_if_condition(const std::vector<ExpandedArg>& args,
        const std::function<bool(const std::string&)>& target_exists, const ast::SourceLocation& loc) const
    {
        const VarLookupFn lookup = [this](const std::string& name) { return get(name); };
        ScriptExpressions::IfConditionEvaluator evaluator { lookup, args, target_exists, loc, 0 };
        return evaluator.evaluate();
    }

    /// @brief Locate the matching closing command for a nested block construct.
    /// @param cmds Command list slice.
    /// @param start Index of the opening command.
    /// @param open_kw Lowercase opening command name.
    /// @param close_kw Lowercase closing command name.
    /// @return Index of the matching closing command.
    /// @satisfies REQ-VL-019
    static std::size_t find_matching_end(
        const std::vector<ast::Command>& cmds, std::size_t start, std::string_view open_kw, std::string_view close_kw)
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
            } else {
                // Other commands do not affect block nesting depth.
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
        const std::vector<ast::Command>& cmds, std::size_t start, std::size_t& end_idx)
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
            } else if ((depth == 0) && ((name == "elseif") || (name == "else"))) {
                if (saw_else) {
                    throw_error(cmds[i].loc, "unexpected '" + name + "' after 'else'");
                }
                current.body_end = i;
                branches.push_back(current);
                if (name == "else") {
                    saw_else = true;
                    current  = IfBranchRange { std::nullopt, i + 1, 0 };
                } else {
                    current = IfBranchRange { i, i + 1, 0 };
                }
            } else {
                // Other commands belong to the active branch body.
            }
        }
        throw_error(cmds[start].loc, "unterminated 'if' block");
    }

private:
    /// @brief Match a variable reference opening at `pos` inside `text`.
    /// @param text Source text string.
    /// @param pos Starting byte index.
    /// @param is_env Output flag set when matching `$ENV{`.
    /// @return Prefix length in bytes, or zero when unmatched.
    /// @satisfies REQ-VL-018
    static std::size_t match_var_prefix(std::string_view text, std::size_t pos, bool& is_env) noexcept
    {
        is_env = false;
        if ((pos >= text.size()) || (text[pos] != '$')) {
            return 0;
        }
        if ((pos + 1 < text.size()) && (text[pos + 1] == '{')) {
            return 2;
        }
        if (text.substr(pos).starts_with("$ENV{")) {
            is_env = true;
            return 5;
        }
        if (text.substr(pos).starts_with("$CACHE{")) {
            return 7;
        }
        return 0;
    }

    /// @brief Run one pass of innermost variable reference substitution.
    /// @param current Current text value.
    /// @param changed Output flag set when any substitution occurs.
    /// @return Text after one expansion pass.
    /// @satisfies REQ-VL-018
    std::string expand_text_once(std::string_view current, bool& changed) const
    {
        std::string next;
        next.reserve(current.size());
        std::size_t i = 0;
        while (i < current.size()) {
            bool is_env                  = false;
            const std::size_t prefix_len = match_var_prefix(current, i, is_env);
            if (prefix_len > 0) {
                std::size_t j  = i + prefix_len;
                bool dummy_env = false;
                while ((j < current.size()) && (current[j] != '}') && (match_var_prefix(current, j, dummy_env) == 0)) {
                    ++j;
                }
                if ((j < current.size()) && (current[j] == '}')) {
                    const std::string key(current.substr(i + prefix_len, j - (i + prefix_len)));
                    append_var_value(key, is_env, next);
                    i       = j + 1;
                    changed = true;
                    continue;
                }
            }
            next.push_back(current[i++]);
        }
        return next;
    }

    /// @brief Append an environment or lexical variable value to `out`.
    /// @param key Variable identifier.
    /// @param is_env True when querying process environment.
    /// @param out Destination string buffer.
    /// @satisfies REQ-VL-018
    void append_var_value(const std::string& key, bool is_env, std::string& out) const
    {
        if (is_env) {
            const char* val = std::getenv(key.c_str());
            if (val != nullptr) {
                out.append(val);
            }
            return;
        }
        const std::optional<std::string> val = get(key);
        if (val.has_value()) {
            out.append(*val);
        }
    }

    /// @brief Initialise a parsed keyword set and clear or default its output variables.
    /// @param prefix Output variable prefix.
    /// @param list_str Semicolon-delimited keyword list.
    /// @param is_option True to initialise each keyword variable to `FALSE`.
    /// @return Populated keyword lookup set.
    /// @satisfies REQ-VL-018
    std::unordered_set<std::string> init_keyword_set(
        const std::string& prefix, const std::string& list_str, bool is_option)
    {
        std::unordered_set<std::string> keys;
        for (const std::string& key : split_list(list_str)) {
            keys.insert(key);
            if (is_option) {
                set(prefix + "_" + key, "FALSE");
            } else {
                unset(prefix + "_" + key);
            }
        }
        return keys;
    }

    /// @brief Execute `string(FIND ...)` subcommand.
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for diagnostics.
    /// @satisfies REQ-VL-025
    void eval_string_find(const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
        if ((args.size() < 4) || (args.size() > 5)) {
            throw_error(loc, "string(FIND) requires <string> <substring> <out_var> [REVERSE]");
        }
        const bool reverse = (args.size() == 5);
        if (reverse && (args[4].text != "REVERSE")) {
            throw_error(args[4].loc, "unexpected option '" + args[4].text + "' in string(FIND)");
        }
        const std::size_t pos = reverse ? args[1].text.rfind(args[2].text) : args[1].text.find(args[2].text);
        set(args[3].text, pos == std::string::npos ? "-1" : std::to_string(pos));
    }

    /// @brief Execute `string(SUBSTRING ...)` subcommand.
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for diagnostics.
    /// @satisfies REQ-VL-025
    void eval_string_substring(const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
        if (args.size() != 5) {
            throw_error(loc, "string(SUBSTRING) requires <string> <begin> <length> <out_var>");
        }
        const std::string& src    = args[1].text;
        const std::int64_t begin  = eval_math_expr(args[2].text, args[2].loc);
        const std::int64_t length = eval_math_expr(args[3].text, args[3].loc);
        if ((begin < 0) || (static_cast<std::size_t>(begin) > src.size())) {
            throw_error(args[2].loc, "string(SUBSTRING) begin index out of range");
        }
        if (length < -1) {
            throw_error(args[3].loc, "string(SUBSTRING) length must be >= -1");
        }
        const std::size_t ubegin = static_cast<std::size_t>(begin);
        const std::size_t count  = (length == -1) ? std::string::npos : static_cast<std::size_t>(length);
        set(args[4].text, src.substr(ubegin, count));
    }

    /// @brief Execute `string(APPEND ...)` or `string(PREPEND ...)` subcommand.
    /// @param sub Subcommand name (`APPEND` or `PREPEND`).
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for diagnostics.
    /// @satisfies REQ-VL-025
    void eval_string_affix(const std::string& sub, const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
        if (args.size() < 2) {
            throw_error(loc, "string(" + sub + ") requires a variable name");
        }
        std::string extra;
        for (std::size_t i = 2; i < args.size(); ++i) {
            extra.append(args[i].text);
        }
        const std::string current = get(args[1].text).value_or("");
        set(args[1].text, (sub == "APPEND") ? (current + extra) : (extra + current));
    }

    /// @brief Execute `string(REPLACE ...)` subcommand.
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for diagnostics.
    /// @satisfies REQ-VL-025
    void eval_string_replace(const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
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
    }

    /// @brief Execute `string(REGEX ...)` subcommand.
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for diagnostics.
    /// @satisfies REQ-VL-025
    void eval_string_regex(const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
        if (args.size() < 4) {
            throw_error(loc, "string(REGEX) requires mode, pattern, output, and inputs");
        }
        const std::string& mode = args[1].text;
        if ((mode == "REPLACE") && (args.size() >= 5)) {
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

    /// @brief Strip leading and trailing ASCII whitespace from `src`.
    /// @param src Input string.
    /// @return Trimmed substring.
    /// @satisfies REQ-VL-025
    static std::string strip_ascii_whitespace(const std::string& src)
    {
        std::size_t first = 0;
        while ((first < src.size()) && (std::isspace(static_cast<unsigned char>(src[first])) != 0)) {
            ++first;
        }
        std::size_t last = src.size();
        while ((last > first) && (std::isspace(static_cast<unsigned char>(src[last - 1])) != 0)) {
            --last;
        }
        return src.substr(first, last - first);
    }

    /// @brief Replace non-alphanumeric characters in `src` with underscores.
    /// @param src Input string.
    /// @return Valid `C` identifier string.
    /// @satisfies REQ-VL-025
    static std::string make_c_identifier(const std::string& src)
    {
        std::string ident;
        ident.reserve(src.size());
        for (const char c : src) {
            ident.push_back(std::isalnum(static_cast<unsigned char>(c)) != 0 ? c : '_');
        }
        return ident;
    }

    /// @brief Execute single-input `string(...)` transformations.
    /// @param sub Subcommand name.
    /// @param args Expanded `string` command arguments.
    /// @param loc Source location for diagnostics.
    /// @return `true` when `sub` matched a unary transformation.
    /// @satisfies REQ-VL-025
    bool eval_string_unary(const std::string& sub, const std::vector<ExpandedArg>& args, const ast::SourceLocation& loc)
    {
        if (sub != "TOUPPER" && sub != "TOLOWER" && sub != "STRIP" && sub != "LENGTH" && sub != "MAKE_C_IDENTIFIER") {
            return false;
        }
        if (args.size() != 3) {
            throw_error(loc, "string(" + sub + ") requires <string> <out_var>");
        }
        const std::string& src = args[1].text;
        if (sub == "LENGTH") {
            set(args[2].text, std::to_string(src.size()));
        } else if (sub == "TOUPPER") {
            set(args[2].text, ScriptExpressions::to_upper_ascii(src));
        } else if (sub == "TOLOWER") {
            set(args[2].text, to_lower(src));
        } else if (sub == "STRIP") {
            set(args[2].text, strip_ascii_whitespace(src));
        } else {
            set(args[2].text, make_c_identifier(src));
        }
        return true;
    }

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
