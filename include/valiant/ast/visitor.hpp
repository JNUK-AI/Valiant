#pragma once

#include "valiant/ast/ast.hpp"

namespace valiant::ast {

/// @brief Abstract visitor interface for `AST` nodes.
/// @satisfies REQ-VL-003
class AstVisitor {
public:
    /// @brief Destroy the `AstVisitor` instance.
    /// @satisfies REQ-VL-003
    virtual ~AstVisitor() = default;

    /// @brief Visit a `File` root node.
    /// @param node `File` node to inspect.
    /// @satisfies REQ-VL-003
    virtual void visit(const File& node) = 0;

    /// @brief Visit a `Command` node.
    /// @param node `Command` node to inspect.
    /// @satisfies REQ-VL-003
    virtual void visit(const Command& node) = 0;

    /// @brief Visit an `Argument` node.
    /// @param node `Argument` node to inspect.
    /// @satisfies REQ-VL-003
    virtual void visit(const Argument& node) = 0;

    /// @brief Visit a `QuotedArgument` node.
    /// @param node `QuotedArgument` node to inspect.
    /// @satisfies REQ-VL-003
    virtual void visit(const QuotedArgument& node) = 0;

    /// @brief Visit an `UnquotedArgument` node.
    /// @param node `UnquotedArgument` node to inspect.
    /// @satisfies REQ-VL-003
    virtual void visit(const UnquotedArgument& node) = 0;

    /// @brief Visit a `BracketArgument` node.
    /// @param node `BracketArgument` node to inspect.
    /// @satisfies REQ-VL-003
    virtual void visit(const BracketArgument& node) = 0;

protected:
    /// @brief Construct a default `AstVisitor` base instance.
    /// @satisfies REQ-VL-003
    AstVisitor() = default;

    /// @brief Copy-construct an `AstVisitor` base instance.
    /// @satisfies REQ-VL-003
    AstVisitor(const AstVisitor&) = default;

    /// @brief Copy-assign an `AstVisitor` base instance.
    /// @return Reference to this visitor.
    /// @satisfies REQ-VL-003
    AstVisitor& operator=(const AstVisitor&) = default;

    /// @brief Move-construct an `AstVisitor` base instance.
    /// @satisfies REQ-VL-003
    AstVisitor(AstVisitor&&) = default;

    /// @brief Move-assign an `AstVisitor` base instance.
    /// @return Reference to this visitor.
    /// @satisfies REQ-VL-003
    AstVisitor& operator=(AstVisitor&&) = default;
};

/// @brief Dispatch an `Argument` node to the matching `AstVisitor` method.
/// @param arg `Argument` node to dispatch.
/// @param visitor Target `AstVisitor` implementation.
/// @satisfies REQ-VL-003
inline void accept(const Argument& arg, AstVisitor& visitor)
{
    std::visit([&visitor](const auto& inner) { visitor.visit(inner); }, arg.value);
}

/// @brief Dispatch a `Command` node and its arguments to an `AstVisitor`.
/// @param cmd `Command` node to dispatch.
/// @param visitor Target `AstVisitor` implementation.
/// @satisfies REQ-VL-003
inline void accept(const Command& cmd, AstVisitor& visitor)
{
    visitor.visit(cmd);
    for (const Argument& arg : cmd.args) {
        visitor.visit(arg);
        accept(arg, visitor);
    }
}

/// @brief Dispatch a `File` node and its commands to an `AstVisitor`.
/// @param file `File` node to dispatch.
/// @param visitor Target `AstVisitor` implementation.
/// @satisfies REQ-VL-003
inline void accept(const File& file, AstVisitor& visitor)
{
    visitor.visit(file);
    for (const Command& cmd : file.commands) {
        accept(cmd, visitor);
    }
}

} // namespace valiant::ast
