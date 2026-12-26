#pragma once

#include "valiant/ast/ast.hpp"

#include <cctype>
#include <cmath>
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
#include <vector>

namespace valiant::model {

/// @brief Callback resolving whether a target name exists in the project.
/// @satisfies REQ-VL-019
using TargetExistsFn = std::function<bool(const std::string&)>;

/// @brief Callback looking up a lexical variable by exact name.
/// @satisfies REQ-VL-019
using VarLookupFn = std::function<std::optional<std::string>(const std::string&)>;

/// @brief Throw a location-annotated runtime error during script evaluation.
/// @param loc Source location where the error occurred.
/// @param detail Diagnostic explanation text.
/// @satisfies REQ-VL-018
[[noreturn]] inline void throw_script_error(const ast::SourceLocation& loc, const std::string& detail)
{
    throw std::runtime_error(
        loc.file + ":" + std::to_string(loc.line) + ":" + std::to_string(loc.column) + ": " + detail);
}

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

/// @brief Expression, boolean, and arithmetic helpers for `ScriptState`.
/// @satisfies REQ-VL-019
struct ScriptExpressions {
    /// @brief Convert an ASCII string to uppercase.
    /// @param value Input string view.
    /// @return Uppercase string copy.
    /// @satisfies REQ-VL-019
    static std::string to_upper_ascii(std::string_view value)
    {
        std::string upper;
        upper.reserve(value.size());
        for (const char c : value) {
            upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
        return upper;
    }

    /// @brief Return whether an uppercase token is a `CMake` boolean false constant.
    /// @param upper Uppercase token text.
    /// @return `true` for false keywords and `*-NOTFOUND`.
    /// @satisfies REQ-VL-019
    static bool is_false_keyword(std::string_view upper) noexcept
    {
        static constexpr std::string_view kFalseNames[] { "0", "OFF", "NO", "FALSE", "N", "IGNORE", "NOTFOUND" };
        for (const std::string_view kw : kFalseNames) {
            if (upper == kw) {
                return true;
            }
        }
        return upper.ends_with("-NOTFOUND");
    }

    /// @brief Return whether an uppercase token is a `CMake` boolean true constant.
    /// @param upper Uppercase token text.
    /// @return `true` for true keywords.
    /// @satisfies REQ-VL-019
    static bool is_true_keyword(std::string_view upper) noexcept
    {
        static constexpr std::string_view kTrueNames[] { "1", "ON", "YES", "TRUE", "Y" };
        for (const std::string_view kw : kTrueNames) {
            if (upper == kw) {
                return true;
            }
        }
        return false;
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
        const std::string upper = to_upper_ascii(value);
        if (is_false_keyword(upper)) {
            return false;
        }
        if (is_true_keyword(upper)) {
            return true;
        }
        const std::string text(value);
        char* end_ptr    = nullptr;
        const double num = std::strtod(text.c_str(), &end_ptr);
        if ((end_ptr != nullptr) && (*end_ptr == '\0')) {
            return std::fabs(num) > 0.0;
        }
        return true;
    }

    /// @brief Recursive-descent parser for `math(EXPR ...)` integer expressions.
    /// @satisfies REQ-VL-025
    class MathExprParser final {
    public:
        /// @brief Construct a parser over an expression slice.
        /// @param expr Raw expression text.
        /// @param loc Source location for diagnostics.
        /// @satisfies REQ-VL-025
        MathExprParser(std::string_view expr, const ast::SourceLocation& loc)
            : expr_(expr)
            , loc_(loc)
        {
        }

        /// @brief Parse and evaluate the complete integer expression.
        /// @return Evaluated 64-bit signed integer value.
        /// @satisfies REQ-VL-025
        std::int64_t evaluate()
        {
            const std::int64_t value = parse_add();
            skip_ws();
            if (pos_ != expr_.size()) {
                throw_script_error(loc_, "unexpected trailing text in math expression '" + std::string(expr_) + "'");
            }
            return value;
        }

    private:
        /// @brief Advance past ASCII whitespace characters.
        /// @satisfies REQ-VL-025
        void skip_ws() noexcept
        {
            while ((pos_ < expr_.size()) && (std::isspace(static_cast<unsigned char>(expr_[pos_])) != 0)) {
                ++pos_;
            }
        }

        /// @brief Parse a parenthesised subexpression.
        /// @return Evaluated grouped value.
        /// @satisfies REQ-VL-025
        std::int64_t parse_primary()
        {
            ++pos_;
            const std::int64_t val = parse_add();
            skip_ws();
            if ((pos_ >= expr_.size()) || (expr_[pos_] != ')')) {
                throw_script_error(loc_, "unterminated '(' in math expression");
            }
            ++pos_;
            return val;
        }

        /// @brief Parse an unsigned decimal or hexadecimal literal magnitude.
        /// @return Parsed 64-bit unsigned magnitude value.
        /// @satisfies REQ-VL-025
        std::uint64_t parse_magnitude()
        {
            std::size_t digits_start = pos_;
            int base                 = 10;
            if ((pos_ + 1 < expr_.size()) && (expr_[pos_] == '0')
                && ((expr_[pos_ + 1] == 'x') || (expr_[pos_ + 1] == 'X'))) {
                base = 16;
                pos_ += 2;
                digits_start = pos_;
                while ((pos_ < expr_.size()) && (std::isxdigit(static_cast<unsigned char>(expr_[pos_])) != 0)) {
                    ++pos_;
                }
            } else {
                while ((pos_ < expr_.size()) && (std::isdigit(static_cast<unsigned char>(expr_[pos_])) != 0)) {
                    ++pos_;
                }
            }
            if (pos_ == digits_start) {
                throw_script_error(loc_, "invalid token in math expression '" + std::string(expr_) + "'");
            }
            std::uint64_t mag                   = 0;
            const char* begin                   = expr_.data() + digits_start;
            const char* end                     = expr_.data() + pos_;
            const std::from_chars_result parsed = std::from_chars(begin, end, mag, base);
            if ((parsed.ec == std::errc::result_out_of_range) || (parsed.ptr != end)) {
                throw_script_error(loc_, "integer literal overflow in math expression");
            }
            return mag;
        }

        /// @brief Apply an optional unary minus to a literal magnitude with range checks.
        /// @param mag Unsigned literal magnitude.
        /// @param negated True when an odd count of unary minus signs precedes the literal.
        /// @param loc Source location for diagnostics.
        /// @return Checked signed 64-bit integer value.
        /// @satisfies REQ-VL-025
        static std::int64_t apply_sign(std::uint64_t mag, bool negated, const ast::SourceLocation& loc)
        {
            constexpr std::uint64_t kMaxPos = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
            constexpr std::uint64_t kAbsMin = kMaxPos + 1ULL;
            if (negated) {
                if (mag > kAbsMin) {
                    throw_script_error(loc, "integer literal overflow in math expression");
                }
                if (mag == kAbsMin) {
                    return std::numeric_limits<std::int64_t>::min();
                }
                return -static_cast<std::int64_t>(mag);
            }
            if (mag > kMaxPos) {
                throw_script_error(loc, "integer literal overflow in math expression");
            }
            return static_cast<std::int64_t>(mag);
        }

        /// @brief Parse unary plus or minus operators with checked 64-bit bounds.
        /// @return Evaluated unary expression value.
        /// @satisfies REQ-VL-025
        std::int64_t parse_unary()
        {
            bool negated = false;
            while (true) {
                skip_ws();
                if ((pos_ >= expr_.size()) || ((expr_[pos_] != '+') && (expr_[pos_] != '-'))) {
                    break;
                }
                if (expr_[pos_] == '-') {
                    negated = !negated;
                }
                ++pos_;
            }
            if (pos_ >= expr_.size()) {
                throw_script_error(loc_, "unexpected end of math expression");
            }
            if (expr_[pos_] == '(') {
                const std::int64_t val = parse_primary();
                if (!negated) {
                    return val;
                }
                if (val == std::numeric_limits<std::int64_t>::min()) {
                    throw_script_error(loc_, "integer overflow in math negation");
                }
                return -val;
            }
            return apply_sign(parse_magnitude(), negated, loc_);
        }

        /// @brief Multiply two signed 64-bit integers with overflow checks.
        /// @param lhs Left operand.
        /// @param rhs Right operand.
        /// @param loc Source location for diagnostics.
        /// @return Checked product value.
        /// @satisfies REQ-VL-025
        static std::int64_t checked_mul(std::int64_t lhs, std::int64_t rhs, const ast::SourceLocation& loc)
        {
            constexpr std::uint64_t kMaxPos = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
            constexpr std::uint64_t kAbsMin = kMaxPos + 1ULL;
            if ((lhs == 0) || (rhs == 0)) {
                return 0;
            }
            const bool neg = (lhs < 0) != (rhs < 0);
            const std::uint64_t ulhs
                = lhs < 0 ? (0ULL - static_cast<std::uint64_t>(lhs)) : static_cast<std::uint64_t>(lhs);
            const std::uint64_t urhs
                = rhs < 0 ? (0ULL - static_cast<std::uint64_t>(rhs)) : static_cast<std::uint64_t>(rhs);
            const std::uint64_t limit = neg ? kAbsMin : kMaxPos;
            if (ulhs > limit / urhs) {
                throw_script_error(loc, "integer overflow in math multiplication");
            }
            return apply_sign(ulhs * urhs, neg, loc);
        }

        /// @brief Evaluate `*`, `/`, or `%` with zero-divisor and overflow checks.
        /// @param lhs Left operand.
        /// @param op Multiplicative operator character.
        /// @param rhs Right operand.
        /// @param loc Source location for diagnostics.
        /// @return Checked operation result.
        /// @satisfies REQ-VL-025
        static std::int64_t checked_mul_div_mod(
            std::int64_t lhs, char op, std::int64_t rhs, const ast::SourceLocation& loc)
        {
            if (op == '*') {
                return checked_mul(lhs, rhs, loc);
            }
            if (rhs == 0) {
                throw_script_error(loc, "division by zero in math expression");
            }
            if ((lhs == std::numeric_limits<std::int64_t>::min()) && (rhs == -1)) {
                throw_script_error(loc, "integer overflow in math division");
            }
            return (op == '/') ? (lhs / rhs) : (lhs % rhs);
        }

        /// @brief Evaluate `+` or `-` with signed 64-bit overflow checks.
        /// @param lhs Left operand.
        /// @param op Additive operator character.
        /// @param rhs Right operand.
        /// @param loc Source location for diagnostics.
        /// @return Checked sum or difference.
        /// @satisfies REQ-VL-025
        static std::int64_t checked_add_sub(std::int64_t lhs, char op, std::int64_t rhs, const ast::SourceLocation& loc)
        {
            constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
            constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
            if (op == '+') {
                if (((rhs > 0) && (lhs > kMax - rhs)) || ((rhs < 0) && (lhs < kMin - rhs))) {
                    throw_script_error(loc, "integer overflow in math addition");
                }
                return lhs + rhs;
            }
            if (((rhs < 0) && (lhs > kMax + rhs)) || ((rhs > 0) && (lhs < kMin + rhs))) {
                throw_script_error(loc, "integer overflow in math subtraction");
            }
            return lhs - rhs;
        }

        /// @brief Parse multiplicative `*`, `/`, and `%` operations.
        /// @return Evaluated multiplicative term.
        /// @satisfies REQ-VL-025
        std::int64_t parse_mul()
        {
            std::int64_t lhs = parse_unary();
            while (true) {
                skip_ws();
                if ((pos_ >= expr_.size()) || ((expr_[pos_] != '*') && (expr_[pos_] != '/') && (expr_[pos_] != '%'))) {
                    break;
                }
                const char op          = expr_[pos_++];
                const std::int64_t rhs = parse_unary();
                lhs                    = checked_mul_div_mod(lhs, op, rhs, loc_);
            }
            return lhs;
        }

        /// @brief Parse additive `+` and `-` operations.
        /// @return Evaluated additive sum.
        /// @satisfies REQ-VL-025
        std::int64_t parse_add()
        {
            std::int64_t lhs = parse_mul();
            while (true) {
                skip_ws();
                if ((pos_ >= expr_.size()) || ((expr_[pos_] != '+') && (expr_[pos_] != '-'))) {
                    break;
                }
                const char op          = expr_[pos_++];
                const std::int64_t rhs = parse_mul();
                lhs                    = checked_add_sub(lhs, op, rhs, loc_);
            }
            return lhs;
        }

        /// @brief Expression slice under evaluation.
        /// @satisfies REQ-VL-025
        std::string_view expr_;
        /// @brief Source location for diagnostics.
        /// @satisfies REQ-VL-025
        const ast::SourceLocation& loc_;
        /// @brief Zero-based cursor index.
        /// @satisfies REQ-VL-025
        std::size_t pos_ = 0;
    };

    /// @brief Callback type checking whether a named target exists.
    /// @satisfies REQ-VL-019
    using TargetExistsFn = std::function<bool(const std::string&)>;

    /// @brief Recursive-descent evaluator for `CMake` `if` condition lists.
    /// @satisfies REQ-VL-019
    struct IfConditionEvaluator final {
        /// @brief Callback looking up variable values.
        /// @satisfies REQ-VL-019
        const VarLookupFn& var_lookup_;
        /// @brief Reference to expanded condition token list.
        /// @satisfies REQ-VL-019
        const std::vector<ExpandedArg>& args_;
        /// @brief Callback checking whether a target name exists.
        /// @satisfies REQ-VL-019
        const TargetExistsFn& target_exists_;
        /// @brief Source location for diagnostics.
        /// @satisfies REQ-VL-019
        const ast::SourceLocation& loc_;
        /// @brief Current token index.
        /// @satisfies REQ-VL-019
        std::size_t pos_ = 0;

        /// @brief Evaluate the full condition token stream.
        /// @return Boolean condition result.
        /// @satisfies REQ-VL-019
        bool evaluate()
        {
            const bool result = parse_or();
            if (pos_ != args_.size()) {
                throw_script_error(loc_, "unexpected token '" + args_[pos_].text + "' in if condition");
            }
            return result;
        }

    private:
        /// @brief Return whether the cursor reached the end of condition tokens.
        /// @return `true` at end of token list.
        /// @satisfies REQ-VL-019
        bool at_end() const noexcept
        {
            return pos_ >= args_.size();
        }

        /// @brief Resolve an operand token to its quoted text or variable value.
        /// @param arg Expanded condition token.
        /// @return Resolved operand text.
        /// @satisfies REQ-VL-019
        std::string resolve_value(const ExpandedArg& arg) const
        {
            if (arg.was_quoted) {
                return arg.text;
            }
            const std::optional<std::string> val = var_lookup_(arg.text);
            return val.has_value() ? *val : arg.text;
        }

        /// @brief Evaluate a single atomic token as a boolean truth value.
        /// @param arg Expanded condition token.
        /// @return Boolean evaluation of the token.
        /// @satisfies REQ-VL-019
        bool eval_atom(const ExpandedArg& arg) const
        {
            const std::string upper = ScriptExpressions::to_upper_ascii(arg.text);
            if (is_true_keyword(upper)) {
                return true;
            }
            if (!arg.was_quoted) {
                if (is_false_keyword(upper)) {
                    return false;
                }
                const std::optional<std::string> val = var_lookup_(arg.text);
                return val.has_value() && ScriptExpressions::is_truthy(*val);
            }
            if (!arg.text.empty()) {
                char* end_ptr    = nullptr;
                const double num = std::strtod(arg.text.c_str(), &end_ptr);
                if ((end_ptr != nullptr) && (*end_ptr == '\0')) {
                    return std::fabs(num) > 0.0;
                }
            }
            return false;
        }

        /// @brief Try evaluating unary `DEFINED`, `EXISTS`, or `TARGET` predicates.
        /// @return Predicate outcome when matched, or `std::nullopt`.
        /// @satisfies REQ-VL-019
        std::optional<bool> try_eval_unary_predicate()
        {
            if (args_[pos_].was_quoted) {
                return std::nullopt;
            }
            const std::string& kw = args_[pos_].text;
            if (kw == "DEFINED") {
                ++pos_;
                if (at_end()) {
                    throw_script_error(loc_, "DEFINED requires a variable name");
                }
                const std::string name = args_[pos_++].text;
                if (name.starts_with("ENV{") && name.ends_with("}")) {
                    return std::getenv(name.substr(4, name.size() - 5).c_str()) != nullptr;
                }
                return var_lookup_(name).has_value();
            }
            if (kw == "EXISTS") {
                ++pos_;
                if (at_end()) {
                    throw_script_error(loc_, "EXISTS requires a path");
                }
                return std::filesystem::exists(args_[pos_++].text);
            }
            if (kw == "TARGET") {
                ++pos_;
                if (at_end()) {
                    throw_script_error(loc_, "TARGET requires a target name");
                }
                return target_exists_(args_[pos_++].text);
            }
            return std::nullopt;
        }

        /// @brief Parse an entire string strictly as a floating-point number.
        /// @param text Input string to parse.
        /// @param out Output double value on success.
        /// @return `true` when the whole string is a valid number.
        /// @satisfies REQ-VL-019
        static bool parse_strict_double(const std::string& text, double& out) noexcept
        {
            if (text.empty()) {
                return false;
            }
            char* end_ptr = nullptr;
            out           = std::strtod(text.c_str(), &end_ptr);
            return (end_ptr != nullptr) && (*end_ptr == '\0');
        }

        /// @brief Return whether two floating-point values compare exactly equal.
        /// @param dl Left-hand operand.
        /// @param dr Right-hand operand.
        /// @return `true` when neither operand is `NaN` and neither is less than the other.
        /// @satisfies REQ-VL-019
        static bool numbers_equal(double dl, double dr) noexcept
        {
            return ((!std::isnan(dl)) && (!std::isnan(dr)) && (!(dl < dr)) && (!(dr < dl)));
        }

        /// @brief Try evaluating binary `STREQUAL`, `EQUAL`, or `MATCHES` operators.
        /// @return Comparison outcome when matched, or `std::nullopt`.
        /// @satisfies REQ-VL-019
        std::optional<bool> try_eval_binary_predicate()
        {
            if ((pos_ + 2 >= args_.size()) || args_[pos_ + 1].was_quoted) {
                return std::nullopt;
            }
            const std::string& op = args_[pos_ + 1].text;
            if (op != "STREQUAL" && op != "EQUAL" && op != "MATCHES") {
                return std::nullopt;
            }
            const std::string lhs = resolve_value(args_[pos_]);
            const std::string rhs = resolve_value(args_[pos_ + 2]);
            pos_ += 3;
            if (op == "STREQUAL") {
                return lhs == rhs;
            }
            if (op == "MATCHES") {
                const std::regex re(rhs);
                return std::regex_search(lhs, re);
            }
            double dl = 0.0;
            double dr = 0.0;
            return (parse_strict_double(lhs, dl) && parse_strict_double(rhs, dr) && numbers_equal(dl, dr));
        }

        /// @brief Parse a parenthesised expression, predicate, or atom.
        /// @return Boolean result of the primary expression.
        /// @satisfies REQ-VL-019
        bool parse_primary()
        {
            if (at_end()) {
                throw_script_error(loc_, "unexpected end of if condition");
            }
            if ((!args_[pos_].was_quoted) && (args_[pos_].text == "(")) {
                ++pos_;
                const bool inner = parse_or();
                if (at_end() || args_[pos_].was_quoted || args_[pos_].text != ")") {
                    throw_script_error(loc_, "unterminated '(' in if condition");
                }
                ++pos_;
                return inner;
            }
            const std::optional<bool> unary = try_eval_unary_predicate();
            if (unary.has_value()) {
                return *unary;
            }
            const std::optional<bool> binary = try_eval_binary_predicate();
            if (binary.has_value()) {
                return *binary;
            }
            return eval_atom(args_[pos_++]);
        }

        /// @brief Parse unary `NOT` negation.
        /// @return Boolean result.
        /// @satisfies REQ-VL-019
        bool parse_not()
        {
            if ((!at_end()) && (!args_[pos_].was_quoted) && (args_[pos_].text == "NOT")) {
                ++pos_;
                return !parse_not();
            }
            return parse_primary();
        }

        /// @brief Parse left-associative `AND` conjunctions.
        /// @return Boolean result.
        /// @satisfies REQ-VL-019
        bool parse_and()
        {
            bool lhs = parse_not();
            while ((!at_end()) && (!args_[pos_].was_quoted) && (args_[pos_].text == "AND")) {
                ++pos_;
                const bool rhs = parse_not();
                lhs            = lhs && rhs;
            }
            return lhs;
        }

        /// @brief Parse left-associative `OR` disjunctions.
        /// @return Boolean result.
        /// @satisfies REQ-VL-019
        bool parse_or()
        {
            bool lhs = parse_and();
            while ((!at_end()) && (!args_[pos_].was_quoted) && (args_[pos_].text == "OR")) {
                ++pos_;
                const bool rhs = parse_and();
                lhs            = lhs || rhs;
            }
            return lhs;
        }
    };
};

} // namespace valiant::model
