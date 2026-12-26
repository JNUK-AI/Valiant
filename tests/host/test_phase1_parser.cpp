#include "valiant/ast/ast.hpp"
#include "valiant/ast/serializer.hpp"
#include "valiant/ast/visitor.hpp"
#include "valiant/parser/parser.hpp"

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

class CountingVisitor final : public valiant::ast::AstVisitor {
public:
    std::size_t files    = 0;
    std::size_t commands = 0;
    std::size_t args     = 0;
    std::size_t quoted   = 0;
    std::size_t unquoted = 0;
    std::size_t bracket  = 0;

    void visit(const valiant::ast::File&) override
    {
        ++files;
    }
    void visit(const valiant::ast::Command&) override
    {
        ++commands;
    }
    void visit(const valiant::ast::Argument&) override
    {
        ++args;
    }
    void visit(const valiant::ast::QuotedArgument&) override
    {
        ++quoted;
    }
    void visit(const valiant::ast::UnquotedArgument&) override
    {
        ++unquoted;
    }
    void visit(const valiant::ast::BracketArgument&) override
    {
        ++bracket;
    }
};

TEST(Phase1Parser, ParsesBasicCommandsAndComments)
{
    const std::string src = "# Line comment\n"
                            "cmake_minimum_required(VERSION 3.20)\n"
                            "#[=[Bracket\n"
                            "comment]=]\n"
                            "project(Demo LANGUAGES CXX)\n";
    valiant::parser::Parser parser(src, "CMakeLists.txt");
    const valiant::ast::File file = parser.parse();

    ASSERT_EQ(file.commands.size(), 2U);
    EXPECT_EQ(file.commands[0].name, "cmake_minimum_required");
    ASSERT_EQ(file.commands[0].args.size(), 2U);
    EXPECT_EQ(file.commands[0].args[0].text(), "VERSION");
    EXPECT_EQ(file.commands[0].args[1].text(), "3.20");
    EXPECT_EQ(file.commands[1].name, "project");
    ASSERT_EQ(file.commands[1].args.size(), 3U);
}

TEST(Phase1Parser, PreservesSourceLocations)
{
    const std::string src = "project(\n  App\n  \"1.0\"\n)\n";
    valiant::parser::Parser parser(src, "sub/CMakeLists.txt");
    const valiant::ast::File file = parser.parse();

    ASSERT_EQ(file.commands.size(), 1U);
    EXPECT_EQ(file.commands[0].loc.line, 1U);
    EXPECT_EQ(file.commands[0].loc.column, 1U);
    EXPECT_EQ(file.commands[0].loc.offset, 0U);
    EXPECT_EQ(file.commands[0].loc.file, "sub/CMakeLists.txt");

    EXPECT_EQ(file.commands[0].args[0].loc.line, 2U);
    EXPECT_EQ(file.commands[0].args[0].loc.column, 3U);
    EXPECT_EQ(file.commands[0].args[1].loc.line, 3U);
    EXPECT_EQ(file.commands[0].args[1].loc.column, 3U);
}

TEST(Phase1Parser, ClassifiesArgumentsAndVisits)
{
    const std::string src = "cmd(\"quoted\" unquoted [=[bracket]=] pre\"mid\"post)\n";
    valiant::parser::Parser parser(src);
    const valiant::ast::File file = parser.parse();

    ASSERT_EQ(file.commands.size(), 1U);
    ASSERT_EQ(file.commands[0].args.size(), 4U);
    EXPECT_EQ(file.commands[0].args[0].kind(), valiant::ast::ArgumentKind::Quoted);
    EXPECT_EQ(file.commands[0].args[1].kind(), valiant::ast::ArgumentKind::Unquoted);
    EXPECT_EQ(file.commands[0].args[2].kind(), valiant::ast::ArgumentKind::Bracket);
    EXPECT_EQ(file.commands[0].args[3].kind(), valiant::ast::ArgumentKind::Unquoted);
    EXPECT_TRUE(std::get<valiant::ast::UnquotedArgument>(file.commands[0].args[3].value).is_legacy);

    CountingVisitor visitor;
    valiant::ast::accept(file, visitor);
    EXPECT_EQ(visitor.files, 1U);
    EXPECT_EQ(visitor.commands, 1U);
    EXPECT_EQ(visitor.args, 4U);
    EXPECT_EQ(visitor.quoted, 1U);
    EXPECT_EQ(visitor.unquoted, 2U);
    EXPECT_EQ(visitor.bracket, 1U);
}

TEST(Phase1Parser, DecodesValidEscapesAndRejectsInvalidAlnumEscapes)
{
    const std::string valid_src = "cmd(\"a\\tb\\rc\\nd\\;e\\$f\\\\g\\\"h\" a\\ b\\;c)\n";
    valiant::parser::Parser valid_parser(valid_src);
    const valiant::ast::File file = valid_parser.parse();

    ASSERT_EQ(file.commands.size(), 1U);
    EXPECT_EQ(file.commands[0].args[0].text(), "a\tb\rc\nd;e$f\\g\"h");
    EXPECT_EQ(file.commands[0].args[1].text(), "a b;c");

    valiant::parser::Parser invalid_parser("cmd(\"bad\\q\")\n", "bad.cmake");
    EXPECT_THROW(invalid_parser.parse(), std::runtime_error);
}

TEST(Phase1Parser, PreservesVariableReferencesVerbatim)
{
    const std::string src = "cmd(${NORMAL_VAR} \"$ENV{HOME}/bin\" $CACHE{CMAKE_BUILD_TYPE})\n";
    valiant::parser::Parser parser(src);
    const valiant::ast::File file = parser.parse();

    ASSERT_EQ(file.commands.size(), 1U);
    ASSERT_EQ(file.commands[0].args.size(), 3U);
    EXPECT_EQ(file.commands[0].args[0].text(), "${NORMAL_VAR}");
    EXPECT_EQ(file.commands[0].args[1].text(), "$ENV{HOME}/bin");
    EXPECT_EQ(file.commands[0].args[2].text(), "$CACHE{CMAKE_BUILD_TYPE}");
}

TEST(Phase1Parser, MatchesBracketEqualsCounts)
{
    const std::string src = "cmd([==[\nline1\n]=]still inside\n]==])\n";
    valiant::parser::Parser parser(src);
    const valiant::ast::File file = parser.parse();

    ASSERT_EQ(file.commands.size(), 1U);
    ASSERT_EQ(file.commands[0].args.size(), 1U);
    const auto& br = std::get<valiant::ast::BracketArgument>(file.commands[0].args[0].value);
    EXPECT_EQ(br.bracket_count, 2U);
    EXPECT_EQ(br.value, "line1\n]=]still inside\n");

    valiant::parser::Parser bad_parser("cmd([==[unclosed]=])\n");
    EXPECT_THROW(bad_parser.parse(), std::runtime_error);
}

TEST(Phase1Parser, RoundTripsAstThroughSerializer)
{
    const std::string src = "cmake_minimum_required(VERSION 3.20)\n"
                            "project(\"My App\" VERSION 1.2)\n"
                            "add_executable(app \"src/main.cpp\" [=[raw\n]=]val]=])\n";
    valiant::parser::Parser p1(src, "CMakeLists.txt");
    const valiant::ast::File f1 = p1.parse();

    const std::string serialized = valiant::ast::Serializer::serialize(f1);
    valiant::parser::Parser p2(serialized, "CMakeLists.txt");
    const valiant::ast::File f2 = p2.parse();

    ASSERT_EQ(f1.commands.size(), f2.commands.size());
    for (std::size_t i = 0; i < f1.commands.size(); ++i) {
        EXPECT_EQ(f1.commands[i].name, f2.commands[i].name);
        ASSERT_EQ(f1.commands[i].args.size(), f2.commands[i].args.size());
        for (std::size_t j = 0; j < f1.commands[i].args.size(); ++j) {
            EXPECT_EQ(f1.commands[i].args[j].kind(), f2.commands[i].args[j].kind());
            EXPECT_EQ(f1.commands[i].args[j].text(), f2.commands[i].args[j].text());
        }
    }
}

TEST(Phase1Parser, HandlesNestedParenthesesAndLineContinuation)
{
    const std::string src = "cmd((a b) \"hello\\\n world\")\n";
    valiant::parser::Parser parser(src);
    const valiant::ast::File file = parser.parse();

    ASSERT_EQ(file.commands.size(), 1U);
    ASSERT_EQ(file.commands[0].args.size(), 5U);
    EXPECT_EQ(file.commands[0].args[0].text(), "(");
    EXPECT_EQ(file.commands[0].args[1].text(), "a");
    EXPECT_EQ(file.commands[0].args[2].text(), "b");
    EXPECT_EQ(file.commands[0].args[3].text(), ")");
    EXPECT_EQ(file.commands[0].args[4].text(), "hello world");
}

TEST(Phase1Parser, HandlesQuotedCommandNameBoundedVarRefAndBracketEscapeRoundTrip)
{
    const std::string src
        = "\"my_cmd\"(${} \"${unclosed\n\" \\[=[not_bracket]=] pre\"a\\tb\"post b\"\\\"\"c \"\\${x\\ty}\")\n"
          "next_cmd(ok)\n";
    valiant::parser::Parser p1(src, "edge.cmake");
    const valiant::ast::File f1 = p1.parse();

    ASSERT_EQ(f1.commands.size(), 2U);
    EXPECT_TRUE(f1.commands[0].is_quoted_name);
    EXPECT_EQ(f1.commands[0].name, "my_cmd");
    EXPECT_EQ(f1.commands[0].args[0].text(), "${}");
    EXPECT_EQ(f1.commands[0].args[1].text(), "${unclosed\n");
    EXPECT_EQ(f1.commands[0].args[2].kind(), valiant::ast::ArgumentKind::Unquoted);
    EXPECT_EQ(f1.commands[0].args[2].text(), "[=[not_bracket]=]");
    EXPECT_EQ(f1.commands[0].args[3].text(), "prea\tbpost");
    EXPECT_EQ(f1.commands[0].args[4].text(), "b\"c");
    EXPECT_EQ(f1.commands[0].args[5].text(), "${x\ty}");
    EXPECT_EQ(f1.commands[1].name, "next_cmd");

    const std::string serialized = valiant::ast::Serializer::serialize(f1);
    valiant::parser::Parser p2(serialized, "edge.cmake");
    const valiant::ast::File f2 = p2.parse();
    ASSERT_EQ(f1.commands.size(), f2.commands.size());
    for (std::size_t i = 0; i < f1.commands.size(); ++i) {
        EXPECT_EQ(f1.commands[i].name, f2.commands[i].name);
        EXPECT_EQ(f1.commands[i].is_quoted_name, f2.commands[i].is_quoted_name);
        ASSERT_EQ(f1.commands[i].args.size(), f2.commands[i].args.size());
        for (std::size_t j = 0; j < f1.commands[i].args.size(); ++j) {
            EXPECT_EQ(f1.commands[i].args[j].kind(), f2.commands[i].args[j].kind());
            EXPECT_EQ(f1.commands[i].args[j].text(), f2.commands[i].args[j].text());
        }
    }
}

TEST(Phase1Parser, PropertyBasedRoundTripAcrossGeneratedInputs)
{
    for (std::size_t seed = 0; seed < 50; ++seed) {
        std::string src;
        const std::size_t num_cmds = (seed % 4) + 1;
        for (std::size_t c = 0; c < num_cmds; ++c) {
            src += "cmd_" + std::to_string(c) + "(";
            src += "\"val\\t" + std::to_string(seed) + "\" ";
            src += "unq_" + std::to_string(c + seed) + " ";
            src += "[==[raw_" + std::to_string(seed) + "]=]]==] ";
            src += "${VAR_" + std::to_string(seed) + "}";
            src += ")\n";
        }
        valiant::parser::Parser p1(src, "pbt.cmake");
        const valiant::ast::File f1 = p1.parse();
        ASSERT_EQ(f1.commands.size(), num_cmds);
        for (const auto& cmd : f1.commands) {
            EXPECT_GE(cmd.loc.line, 1U);
            EXPECT_GE(cmd.loc.column, 1U);
            EXPECT_LE(cmd.loc.offset, src.size());
        }
        const std::string ser = valiant::ast::Serializer::serialize(f1);
        valiant::parser::Parser p2(ser, "pbt.cmake");
        const valiant::ast::File f2 = p2.parse();
        ASSERT_EQ(f1.commands.size(), f2.commands.size());
        for (std::size_t i = 0; i < f1.commands.size(); ++i) {
            EXPECT_EQ(f1.commands[i].args.size(), f2.commands[i].args.size());
            for (std::size_t j = 0; j < f1.commands[i].args.size(); ++j) {
                EXPECT_EQ(f1.commands[i].args[j].kind(), f2.commands[i].args[j].kind());
                EXPECT_EQ(f1.commands[i].args[j].text(), f2.commands[i].args[j].text());
            }
        }
    }
}

} // namespace
