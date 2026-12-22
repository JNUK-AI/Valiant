#include "valiant/model/project_model.hpp"
#include "valiant/parser/parser.hpp"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace {

class TempProjectDir {
public:
    explicit TempProjectDir(const std::string& suffix)
        : path_(std::filesystem::temp_directory_path() / ("valiant_test_p2_" + suffix))
    {
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }

    ~TempProjectDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    void touch(const std::string& rel) const
    {
        const std::filesystem::path full = path_ / rel;
        std::filesystem::create_directories(full.parent_path());
        std::ofstream ofs(full);
        ofs << "int x = 0;\n";
    }

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

TEST(Phase2Model, BuildsValidMultiTargetDag)
{
    TempProjectDir dir("valid_dag");
    dir.touch("src/core.c");
    dir.touch("src/util.cpp");
    dir.touch("src/main.cpp");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(Demo VERSION 1.0 LANGUAGES C CXX)\n"
                              "add_library(core STATIC src/core.c)\n"
                              "add_library(util SHARED src/util.cpp)\n"
                              "target_link_libraries(util PUBLIC core)\n"
                              "target_include_directories(core PUBLIC include)\n"
                              "add_executable(app src/main.cpp)\n"
                              "target_link_libraries(app PRIVATE util)\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    const valiant::ast::File ast = parser.parse();
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project project = builder.build(ast);

    EXPECT_EQ(project.name, "Demo");
    EXPECT_EQ(project.minimum_required_version, "3.20");
    EXPECT_EQ(project.version, "1.0");
    ASSERT_EQ(project.targets.size(), 3U);

    const auto* core = project.find_target("core");
    const auto* util = project.find_target("util");
    const auto* app = project.find_target("app");
    ASSERT_NE(core, nullptr);
    ASSERT_NE(util, nullptr);
    ASSERT_NE(app, nullptr);

    EXPECT_EQ(core->type, valiant::model::TargetType::StaticLibrary);
    EXPECT_EQ(util->type, valiant::model::TargetType::SharedLibrary);
    EXPECT_EQ(app->type, valiant::model::TargetType::Executable);
    EXPECT_LT(core->topo_order, util->topo_order);
    EXPECT_LT(util->topo_order, app->topo_order);
}

TEST(Phase2Model, RejectsDuplicateTargetNames)
{
    TempProjectDir dir("dup_target");
    dir.touch("a.cpp");
    dir.touch("b.cpp");

    const std::string cmake = "add_executable(app a.cpp)\n"
                              "add_library(app b.cpp)\n";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    EXPECT_THROW(builder.build(parser.parse()), std::runtime_error);
}

TEST(Phase2Model, RejectsUnknownTargetReference)
{
    TempProjectDir dir("unknown_target");
    const std::string cmake = "target_link_libraries(missing PRIVATE foo)\n";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    EXPECT_THROW(builder.build(parser.parse()), std::runtime_error);

    const std::string cmake2 = "target_include_directories(missing PUBLIC inc)\n";
    valiant::parser::Parser parser2(cmake2, "CMakeLists.txt");
    EXPECT_THROW(builder.build(parser2.parse()), std::runtime_error);
}

TEST(Phase2Model, RejectsMissingSourceFileUnlessGenerated)
{
    TempProjectDir dir("missing_src");
    const std::string cmake = "add_executable(app src/missing.cpp)\n";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");

    valiant::model::ProjectModelBuilder strict_builder(dir.path());
    EXPECT_THROW(strict_builder.build(parser.parse()), std::runtime_error);

    valiant::model::ProjectModelBuilder gen_builder(dir.path(), { "src/missing.cpp" });
    EXPECT_NO_THROW(gen_builder.build(parser.parse()));
}

TEST(Phase2Model, RejectsCyclicDependencies)
{
    TempProjectDir dir("cycle");
    dir.touch("a.cpp");
    dir.touch("b.cpp");

    const std::string cmake = "add_library(a a.cpp)\n"
                              "add_library(b b.cpp)\n"
                              "target_link_libraries(a PRIVATE b)\n"
                              "target_link_libraries(b PRIVATE a)\n";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    EXPECT_THROW(builder.build(parser.parse()), std::runtime_error);
}

TEST(Phase2Model, RejectsUnsupportedCommandAndInvalidProjectSyntax)
{
    TempProjectDir dir("unsupported");
    const std::string cmake = "set(FOO bar)\n";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    EXPECT_THROW(builder.build(parser.parse()), std::runtime_error);

    const std::string bad_min = "cmake_minimum_required(VERSION 3.20 EXTRA)\n";
    valiant::parser::Parser p_min(bad_min, "CMakeLists.txt");
    EXPECT_THROW(builder.build(p_min.parse()), std::runtime_error);

    const std::string bad_proj = "project(Demo BOGUS)\n";
    valiant::parser::Parser p_proj(bad_proj, "CMakeLists.txt");
    EXPECT_THROW(builder.build(p_proj.parse()), std::runtime_error);

    const std::string none_proj = "project(Demo LANGUAGES NONE)\n";
    valiant::parser::Parser p_none(none_proj, "CMakeLists.txt");
    const valiant::model::Project proj = builder.build(p_none.parse());
    EXPECT_TRUE(proj.languages.empty());
}

TEST(Phase2Model, AcceptsAsmLanguageAndRejectsUnknownLanguages)
{
    TempProjectDir dir("asm_lang");
    dir.touch("src/start.S");
    dir.touch("src/helper.s");
    dir.touch("src/main.c");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(AsmDemo VERSION 1.0 LANGUAGES C CXX ASM)\n"
                              "add_executable(app src/main.c src/start.S src/helper.s)\n";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project proj = builder.build(parser.parse());

    ASSERT_EQ(proj.languages.size(), 3U);
    EXPECT_EQ(proj.languages[0], valiant::model::EnabledLanguage::C);
    EXPECT_EQ(proj.languages[1], valiant::model::EnabledLanguage::CXX);
    EXPECT_EQ(proj.languages[2], valiant::model::EnabledLanguage::ASM);

    const std::string bad_lang = "project(Bad LANGUAGES FORTRAN)\n";
    valiant::parser::Parser p_bad(bad_lang, "CMakeLists.txt");
    EXPECT_THROW(builder.build(p_bad.parse()), std::runtime_error);
}

TEST(Phase2Model, PropertyBasedTopologicalRankInvariants)
{
    for (std::size_t chain_len = 2; chain_len <= 8; ++chain_len) {
        TempProjectDir dir("pbt_" + std::to_string(chain_len));
        std::string cmake = "cmake_minimum_required(VERSION 3.20)\nproject(Chain LANGUAGES CXX)\n";
        for (std::size_t i = 0; i < chain_len; ++i) {
            const std::string src = "src/t" + std::to_string(i) + ".cpp";
            dir.touch(src);
            if (i + 1 == chain_len) {
                cmake += "add_executable(t" + std::to_string(i) + " " + src + ")\n";
            } else {
                cmake += "add_library(t" + std::to_string(i) + " STATIC " + src + ")\n";
            }
            if (i > 0) {
                cmake += "target_link_libraries(t" + std::to_string(i) + " PRIVATE t" + std::to_string(i - 1) + ")\n";
            }
        }
        valiant::parser::Parser parser(cmake, "CMakeLists.txt");
        valiant::model::ProjectModelBuilder builder(dir.path());
        const valiant::model::Project proj = builder.build(parser.parse());
        ASSERT_EQ(proj.targets.size(), chain_len);
        for (std::size_t i = 1; i < chain_len; ++i) {
            EXPECT_GT(proj.find_target("t" + std::to_string(i))->topo_order,
                proj.find_target("t" + std::to_string(i - 1))->topo_order);
        }
    }
}

} // namespace
