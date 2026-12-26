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

    const std::filesystem::path& path() const
    {
        return path_;
    }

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
    const auto* app  = project.find_target("app");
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
    const std::string cmake = "install(TARGETS app)\n";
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

TEST(Phase2Model, EvaluatesVariablesListsAndPathComponents)
{
    TempProjectDir dir("vars_lists");
    dir.touch("src/alpha.cpp");
    dir.touch("src/beta.cpp");
    dir.touch("src/gamma.cpp");

    const std::string cmake = "cmake_minimum_required(VERSION 3.25)\n"
                              "project(Vars LANGUAGES CXX)\n"
                              "set(CMAKE_CXX_STANDARD 20)\n"
                              "set(CMAKE_CXX_EXTENSIONS OFF)\n"
                              "set(CMAKE_C_STANDARD 11)\n"
                              "set(SRC_LIST src/alpha.cpp src/beta.cpp)\n"
                              "list(APPEND SRC_LIST src/gamma.cpp)\n"
                              "list(REMOVE_ITEM SRC_LIST src/beta.cpp)\n"
                              "set(EMPTY_VAR \"\")\n"
                              "list(APPEND EMPTY_VAR first second)\n"
                              "set(BASE \"alpha\")\n"
                              "set(DYNAMIC_SRC \"src/${BASE}.cpp\")\n"
                              "set(OUTER \"outer_val\")\n"
                              "set(INDIRECT \"${${OUTER_NAME}}\")\n"
                              "set(ENV_PATH \"$ENV{PATH}\")\n"
                              "set(CACHE_REF \"$CACHE{BASE}\")\n"
                              "set(BRACKET_REF [[literal/${BASE}]])\n"
                              "get_filename_component(F_NAME \"dir/sub/foo.tar.gz\" NAME)\n"
                              "get_filename_component(F_WE \"dir/sub/foo.tar.gz\" NAME_WE)\n"
                              "get_filename_component(F_EXT \"dir/sub/foo.tar.gz\" EXT)\n"
                              "get_filename_component(F_DIR \"dir/sub/foo.tar.gz\" DIRECTORY)\n"
                              "get_filename_component(F_BARE \"plain\" NAME_WE)\n"
                              "get_filename_component(F_BARE_EXT \"plain\" EXT)\n"
                              "get_filename_component(F_ROOT_DIR \"plain\" PATH)\n"
                              "set(TMP_UNSET val)\n"
                              "set(TMP_UNSET)\n"
                              "add_executable(app ${SRC_LIST} \"${DYNAMIC_SRC}\")\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project proj = builder.build(parser.parse());

    EXPECT_EQ(proj.cxx_standard, "20");
    EXPECT_FALSE(proj.cxx_extensions);
    EXPECT_EQ(proj.c_standard, "11");
    const auto* app = proj.find_target("app");
    ASSERT_NE(app, nullptr);
    ASSERT_EQ(app->sources.size(), 3U);
    EXPECT_EQ(app->sources[0], "src/alpha.cpp");
    EXPECT_EQ(app->sources[1], "src/gamma.cpp");
    EXPECT_EQ(app->sources[2], "src/alpha.cpp");

    valiant::model::ScriptState st;
    st.push_scope();
    st.set("X", "inner");
    EXPECT_EQ(st.get("X").value(), "inner");
    st.set("P", "from_child", true);
    st.unset("X");
    EXPECT_FALSE(st.get("X").has_value());
    st.pop_scope();
    EXPECT_EQ(st.get("P").value(), "from_child");
    st.list_remove_item("NONEXISTENT", { "a" });
    st.set("NESTED_KEY", "HELLO");
    st.set("HELLO", "WORLD");
    EXPECT_EQ(st.expand_text("${${NESTED_KEY}}"), "WORLD");
    EXPECT_TRUE(valiant::model::ScriptState::is_truthy("YES"));
    EXPECT_FALSE(valiant::model::ScriptState::is_truthy(""));
    EXPECT_FALSE(valiant::model::ScriptState::is_truthy("FOO-NOTFOUND"));
    EXPECT_TRUE(valiant::model::ScriptState::is_truthy("42"));
    EXPECT_FALSE(valiant::model::ScriptState::is_truthy("0"));
}

TEST(Phase2Model, EvaluatesFunctionsParseArgsForeachAndIncludes)
{
    TempProjectDir dir("flow_inc");
    dir.touch("src/a.cpp");
    dir.touch("src/b.cpp");
    dir.touch("src/c.cpp");

    std::filesystem::create_directories(dir.path() / "cmake");
    {
        std::ofstream ofs(dir.path() / "cmake/helper.cmake");
        ofs << "function(reg_target NAME)\n"
            << "    cmake_parse_arguments(ARG \"SHARED_FLAG\" \"OUT_DIR\" \"SOURCES\" ${ARGN})\n"
            << "    if(ARG_SHARED_FLAG)\n"
            << "        add_library(${NAME} SHARED ${ARG_SOURCES})\n"
            << "    else()\n"
            << "        add_executable(${NAME} ${ARG_SOURCES})\n"
            << "    endif()\n"
            << "    set(LAST_OUT \"${ARG_OUT_DIR}\" PARENT_SCOPE)\n"
            << "endfunction()\n"
            << "set(INCLUDED_LIST src/a.cpp src/b.cpp)\n";
    }

    const std::string cmake = "cmake_minimum_required(VERSION 3.25)\n"
                              "project(Flow LANGUAGES CXX)\n"
                              "include(\"${CMAKE_CURRENT_LIST_DIR}/cmake/helper.cmake\")\n"
                              "include(\"${CMAKE_CURRENT_LIST_DIR}/cmake/missing.cmake\" OPTIONAL)\n"
                              "set(COLLECTED \"\")\n"
                              "foreach(SRC IN LISTS INCLUDED_LIST)\n"
                              "    list(APPEND COLLECTED \"${SRC}\")\n"
                              "endforeach()\n"
                              "set(EXTRA src/c.cpp)\n"
                              "foreach(S ${EXTRA})\n"
                              "    list(APPEND COLLECTED \"${S}\")\n"
                              "endforeach()\n"
                              "reg_target(my_exe OUT_DIR bin SOURCES ${COLLECTED})\n"
                              "reg_target(my_lib extra_unused SHARED_FLAG SOURCES src/a.cpp)\n";

    valiant::parser::Parser parser(cmake, (dir.path() / "CMakeLists.txt").string());
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project proj = builder.build(parser.parse());

    ASSERT_EQ(proj.targets.size(), 2U);
    EXPECT_EQ(proj.find_target("my_exe")->sources.size(), 3U);
    EXPECT_EQ(proj.find_target("my_lib")->type, valiant::model::TargetType::SharedLibrary);
}

TEST(Phase2Model, EvaluatesIfConditionsAcrossOperatorsAndConstants)
{
    TempProjectDir dir("if_ops");
    dir.touch("src/t1.cpp");
    dir.touch("src/t2.cpp");
    dir.touch("src/t3.cpp");

    const std::string exists_file = (dir.path() / "src/t1.cpp").generic_string();
    const std::string cmake       = "cmake_minimum_required(VERSION 3.25)\n"
                                    "project(IfOps LANGUAGES CXX)\n"
                                    "set(FLAG_ON ON)\n"
                                    "set(FLAG_OFF OFF)\n"
                                    "set(STR_A \"hello\")\n"
                                    "set(NUM_A 10)\n"
                                    "add_executable(base src/t1.cpp)\n"
                                    "if((DEFINED FLAG_ON AND NOT FLAG_OFF) AND (TARGET base))\n"
                                    "    add_executable(cond_true src/t2.cpp)\n"
                                    "elseif(FALSE)\n"
                                    "    add_executable(never_one src/t3.cpp)\n"
                                    "else()\n"
                                    "    add_executable(never_two src/t3.cpp)\n"
                                    "endif()\n"
                                    "if(FALSE OR \"0\")\n"
                                    "    add_executable(never_three src/t3.cpp)\n"
                                    "elseif(STR_A STREQUAL \"hello\" AND NUM_A EQUAL 10 AND EXISTS \""
        + exists_file
        + "\")\n"
          "    add_executable(cond_elseif src/t3.cpp)\n"
          "endif()\n"
          "if(DEFINED ENV{PATH} AND \"1\")\n"
          "    set(ENV_OK TRUE)\n"
          "endif()\n"
          "if(FALSE)\n"
          "    set(SKIP 1)\n"
          "else()\n"
          "    set(ELSE_TAKEN 1)\n"
          "endif()\n"
          "if(NOT DEFINED UNDEF_VAR AND NOT \"false_str\" AND NOT UNDEF_VAR)\n"
          "    set(UNDEF_OK TRUE)\n"
          "endif()\n"
          "if(TRUE)\n"
          "    if(FALSE)\n"
          "        set(NESTED_SKIP 1)\n"
          "    endif()\n"
          "endif()\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project proj = builder.build(parser.parse());

    EXPECT_NE(proj.find_target("base"), nullptr);
    EXPECT_NE(proj.find_target("cond_true"), nullptr);
    EXPECT_NE(proj.find_target("cond_elseif"), nullptr);
    EXPECT_EQ(proj.find_target("never_one"), nullptr);
    EXPECT_EQ(proj.find_target("never_two"), nullptr);
    EXPECT_EQ(proj.find_target("never_three"), nullptr);
}

TEST(Phase2Model, DiscoversHostPackagesProgramsConfiguresAndExecutes)
{
    TempProjectDir dir("host_disc");
    dir.touch("src/main.cpp");

    {
        std::ofstream ofs(dir.path() / "tpl.in");
        ofs << "NAME=@PROJ_TAG@ DOLLAR=${PROJ_TAG}\n";
    }

    const std::string cmake
        = "cmake_minimum_required(VERSION 3.25)\n"
          "project(HostDisc LANGUAGES CXX)\n"
          "find_package(GTest REQUIRED)\n"
          "find_package(Python3 REQUIRED COMPONENTS Interpreter)\n"
          "find_program(SH_BIN NAMES sh HINTS /bin REQUIRED)\n"
          "find_program(NO_BIN nonexistent_valiant_tool_xyz)\n"
          "set(PROJ_TAG \"Valiant\")\n"
          "configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/tpl.in\" \"${CMAKE_CURRENT_BINARY_DIR}/out_at.txt\" @ONLY)\n"
          "configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/tpl.in\" \"${CMAKE_CURRENT_BINARY_DIR}/out_full.txt\")\n"
          "configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/tpl.in\" \"${CMAKE_CURRENT_BINARY_DIR}/out_full.txt\")\n"
          "file(MAKE_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}/sub/dir\")\n"
          "execute_process(\n"
          "    COMMAND \"${SH_BIN}\" -c \"echo hello_proc\"\n"
          "    WORKING_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}/sub/dir\"\n"
          "    OUTPUT_VARIABLE PROC_OUT\n"
          "    ERROR_VARIABLE PROC_ERR\n"
          "    RESULT_VARIABLE PROC_RC\n"
          "    OUTPUT_STRIP_TRAILING_WHITESPACE\n"
          "    ERROR_STRIP_TRAILING_WHITESPACE\n"
          ")\n"
          "add_executable(app src/main.cpp)\n"
          "target_link_libraries(app PRIVATE GTest::gtest_main)\n";

    const std::filesystem::path bld = dir.path() / "bld";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path(), { }, bld, "valiant");
    const valiant::model::Project proj = builder.build(parser.parse());

    ASSERT_NE(proj.find_imported_target("GTest::gtest_main"), nullptr);
    EXPECT_TRUE(std::filesystem::exists(bld / "sub/dir"));

    std::ifstream f_at(bld / "out_at.txt");
    std::string line_at;
    std::getline(f_at, line_at);
    EXPECT_EQ(line_at, "NAME=Valiant DOLLAR=${PROJ_TAG}");

    std::ifstream f_full(bld / "out_full.txt");
    std::string line_full;
    std::getline(f_full, line_full);
    EXPECT_EQ(line_full, "NAME=Valiant DOLLAR=Valiant");
}

TEST(Phase2Model, RegistersCustomRulesCompileOptionsAndTests)
{
    TempProjectDir dir("custom_opts_tests");
    dir.touch("src/lib.cpp");
    dir.touch("src/app.cpp");

    const std::string cmake
        = "cmake_minimum_required(VERSION 3.25)\n"
          "project(CustomModel LANGUAGES CXX)\n"
          "add_library(mylib STATIC src/lib.cpp)\n"
          "target_compile_options(mylib PUBLIC -Wall -Wextra BEFORE)\n"
          "add_executable(myapp src/app.cpp)\n"
          "target_compile_options(myapp PRIVATE -Werror)\n"
          "target_link_libraries(myapp PRIVATE mylib)\n"
          "add_custom_command(\n"
          "    OUTPUT \"${CMAKE_CURRENT_BINARY_DIR}/gen.txt\"\n"
          "    COMMAND touch \"${CMAKE_CURRENT_BINARY_DIR}/gen.txt\"\n"
          "    DEPENDS src/app.cpp\n"
          "    WORKING_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}\"\n"
          "    COMMENT \"Generating gen.txt\"\n"
          "    VERBATIM\n"
          ")\n"
          "add_custom_target(gen_target ALL\n"
          "    COMMAND echo done\n"
          "    DEPENDS \"${CMAKE_CURRENT_BINARY_DIR}/gen.txt\"\n"
          "    WORKING_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}\"\n"
          "    COMMENT \"Running gen_target\"\n"
          "    VERBATIM\n"
          ")\n"
          "enable_testing()\n"
          "add_test(NAME run_app COMMAND myapp --flag WORKING_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}\")\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project proj = builder.build(parser.parse());

    EXPECT_TRUE(proj.testing_enabled);
    ASSERT_EQ(proj.custom_commands.size(), 1U);
    ASSERT_EQ(proj.custom_targets.size(), 1U);
    EXPECT_TRUE(proj.custom_targets[0].all);
    ASSERT_EQ(proj.tests.size(), 1U);
    EXPECT_EQ(proj.find_target("mylib")->public_compile_options.size(), 2U);
    EXPECT_EQ(proj.find_target("myapp")->compile_options.size(), 1U);
}

TEST(Phase2Model, RejectsUnmatchedAndUnterminatedControlBlocks)
{
    TempProjectDir dir("bad_blocks");
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad : {
             "endif()\n",
             "else()\n",
             "elseif(TRUE)\n",
             "endforeach()\n",
             "endfunction()\n",
             "if(TRUE)\n",
             "if(TRUE)\nelse()\nelse()\nendif()\n",
             "foreach(X a)\n",
             "foreach()\nendforeach()\n",
             "function(f)\n",
             "function()\nendfunction()\n",
             "if()\nendif()\n",
             "if((TRUE)\nendif()\n",
             "if(TRUE FALSE)\nendif()\n",
             "if(DEFINED)\nendif()\n",
             "if(EXISTS)\nendif()\n",
             "if(TARGET)\nendif()\n",
         }) {
        valiant::parser::Parser parser(bad, "CMakeLists.txt");
        EXPECT_THROW(builder.build(parser.parse()), std::runtime_error) << bad;
    }
}

TEST(Phase2Model, RejectsControlFlowDepthAndIncludeFaults)
{
    TempProjectDir dir("depth_faults");
    {
        std::ofstream ofs(dir.path() / "self.cmake");
        ofs << "include(self.cmake)\n";
    }
    valiant::model::ProjectModelBuilder builder(dir.path());

    const std::string inc_loop = "include(self.cmake)\n";
    EXPECT_THROW(builder.build(valiant::parser::Parser(inc_loop, "CMakeLists.txt").parse()), std::runtime_error);

    const std::string inc_missing = "include(does_not_exist.cmake)\n";
    EXPECT_THROW(builder.build(valiant::parser::Parser(inc_missing, "CMakeLists.txt").parse()), std::runtime_error);

    const std::string inc_bad_opt = "include(self.cmake BOGUS)\n";
    EXPECT_THROW(builder.build(valiant::parser::Parser(inc_bad_opt, "CMakeLists.txt").parse()), std::runtime_error);

    const std::string inc_empty = "include()\n";
    EXPECT_THROW(builder.build(valiant::parser::Parser(inc_empty, "CMakeLists.txt").parse()), std::runtime_error);

    const std::string fn_loop = "function(recurse)\nrecurse()\nendfunction()\nrecurse()\n";
    EXPECT_THROW(builder.build(valiant::parser::Parser(fn_loop, "CMakeLists.txt").parse()), std::runtime_error);
}

TEST(Phase2Model, RejectsHostDiscoveryAndExecutionFaults)
{
    TempProjectDir dir("host_faults");
    dir.touch("tpl.in");
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad : {
             "find_package()\n",
             "find_package(UnknownPkg REQUIRED)\n",
             "find_program(X)\n",
             "find_program(X nonexistent_valiant_tool_xyz REQUIRED)\n",
             "configure_file(a)\n",
             "configure_file(tpl.in out.txt BADOPT)\n",
             "configure_file(no_such_tpl.in out.txt)\n",
             "execute_process()\n",
             "execute_process(BOGUS)\n",
             "execute_process(COMMAND /bin/sh -c \"exit 3\")\n",
         }) {
        valiant::parser::Parser parser(bad, "CMakeLists.txt");
        EXPECT_THROW(builder.build(parser.parse()), std::runtime_error) << bad;
    }
}

TEST(Phase2Model, RejectsInvalidCustomRulesAndTestSpecs)
{
    TempProjectDir dir("custom_faults");
    dir.touch("a.cpp");
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad : {
             "add_custom_command(OUTPUT a.out)\n",
             "add_custom_command(COMMAND echo hi)\n",
             "add_custom_command(BOGUS)\n",
             "add_custom_command(OUTPUT x COMMAND echo 1)\nadd_custom_command(OUTPUT x COMMAND echo 2)\n",
             "add_custom_target()\n",
             "add_custom_target(t BOGUS)\n",
             "add_executable(dup a.cpp)\nadd_custom_target(dup COMMAND echo hi)\n",
             "add_test(NAME t1)\n",
             "add_test(BOGUS)\n",
             "add_test(NAME t1 COMMAND echo 1)\nadd_test(NAME t1 COMMAND echo 2)\n",
         }) {
        valiant::parser::Parser parser(bad, "CMakeLists.txt");
        EXPECT_THROW(builder.build(parser.parse()), std::runtime_error) << bad;
    }
}

TEST(Phase2Model, RejectsInvalidListFileAndCompileOptionInputs)
{
    TempProjectDir dir("misc_faults");
    dir.touch("a.cpp");
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad : {
             "set()\n",
             "list(APPEND)\n",
             "list(SORT X)\n",
             "get_filename_component(X a.cpp)\n",
             "get_filename_component(X a.cpp BADMODE)\n",
             "cmake_parse_arguments(P a b)\n",
             "file()\n",
             "file(REMOVE x)\n",
             "target_compile_options()\n",
             "target_compile_options(missing PRIVATE -O2)\n",
             "add_executable(app a.cpp)\ntarget_link_libraries(app PRIVATE Unknown::Target)\n",
         }) {
        valiant::parser::Parser parser(bad, "CMakeLists.txt");
        EXPECT_THROW(builder.build(parser.parse()), std::runtime_error) << bad;
    }
}

TEST(Phase2Model, EvaluatesStringMathMessageFileAndScriptMode)
{
    TempProjectDir dir("string_math");
    dir.touch("input.txt");
    const std::string in_file  = (dir.path() / "input.txt").generic_string();
    const std::string out_file = (dir.path() / "out.txt").generic_string();

    const std::string script = "string(FIND \"sym=path/to/file\" \"=\" EQ_POS)\n"
                               "string(FIND \"a=b=c\" \"=\" LAST_EQ REVERSE)\n"
                               "string(FIND \"abc\" \"z\" MISS_POS)\n"
                               "string(SUBSTRING \"sym=path/to/file\" 0 ${EQ_POS} SYM)\n"
                               "math(EXPR PSTART \"${EQ_POS} + 1\")\n"
                               "math(EXPR COMBO \"(0x10 - 2) * 3 / 2 % 10\")\n"
                               "string(SUBSTRING \"sym=path/to/file\" ${PSTART} -1 VAL)\n"
                               "string(APPEND SYM \"_ext\")\n"
                               "string(PREPEND SYM \"pre_\")\n"
                               "string(REPLACE \"to\" \"from\" REPLACED \"${VAL}\")\n"
                               "string(REGEX REPLACE \"[0-9]+\" \"N\" RX_REP \"a1b2\")\n"
                               "string(REGEX MATCH \"[0-9]+\" RX_MAT \"a42b\")\n"
                               "string(TOUPPER \"ab\" UP)\n"
                               "string(TOLOWER \"CD\" LO)\n"
                               "string(STRIP \"  hi  \" ST)\n"
                               "string(LENGTH \"hello\" LEN)\n"
                               "string(MAKE_C_IDENTIFIER \"foo-bar.baz\" CID)\n"
                               "if(\"${CMAKE_SYSTEM_PROCESSOR}\" MATCHES \"^.+\")\n"
                               "    file(READ \""
        + in_file
        + "\" DATA)\n"
          "    file(WRITE \""
        + out_file
        + "\" "
          "\"${SYM}|${REPLACED}|${RX_REP}|${RX_MAT}|${UP}|${LO}|${ST}|${LEN}|${CID}|${COMBO}|${LAST_EQ}|${MISS_POS}|${"
          "DEF_VAR}\")\n"
          "endif()\n"
          "message(STATUS \"script ok\")\n"
          "message()\n";

    valiant::parser::Parser parser(script, (dir.path() / "s.cmake").string());
    valiant::model::ProjectModelBuilder builder(dir.path());
    builder.run_script(parser.parse(), { { "DEF_VAR", "cli_val" } });

    std::ifstream ifs(out_file);
    std::string rendered;
    std::getline(ifs, rendered);
    EXPECT_EQ(rendered, "pre_sym_ext|path/from/file|aNbN|42|AB|cd|hi|5|foo_bar_baz|1|3|-1|cli_val");
}

TEST(Phase2Model, EvaluatesSubdirectoriesOptionsFeaturesAndSourceProps)
{
    TempProjectDir dir("subdir_props");
    dir.touch("sub/include/sub.hpp");
    dir.touch("sub/src/sub.cpp");
    dir.touch("sub/src/extra.cpp");
    dir.touch("main.cpp");

    {
        std::ofstream ofs(dir.path() / "sub/CMakeLists.txt");
        ofs << "project(SubProj VERSION 2.0 LANGUAGES CXX)\n"
            << "add_library(sublib STATIC src/sub.cpp src/extra.cpp include/sub.hpp)\n"
            << "set_source_files_properties(src/extra.cpp PROPERTIES COMPILE_OPTIONS \"-O1;-Wall\")\n"
            << "target_include_directories(sublib\n"
            << "    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>\n"
            << "           $<INSTALL_INTERFACE:include>)\n"
            << "target_compile_features(sublib PUBLIC cxx_std_20 c_std_17)\n"
            << "option(SUB_OPT \"Enable sub option\" ON)\n"
            << "include(CTest)\n";
    }

    const std::string cmake = "cmake_minimum_required(VERSION 3.25)\n"
                              "project(RootProj LANGUAGES CXX)\n"
                              "add_subdirectory(sub)\n"
                              "add_executable(app main.cpp)\n"
                              "target_link_libraries(app PRIVATE sublib ${CMAKE_DL_LIBS})\n";

    valiant::parser::Parser parser(cmake, (dir.path() / "CMakeLists.txt").string());
    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project proj = builder.build(parser.parse());

    EXPECT_EQ(proj.name, "RootProj");
    EXPECT_TRUE(proj.testing_enabled);
    EXPECT_EQ(proj.cxx_standard, "20");
    EXPECT_EQ(proj.c_standard, "17");
    const auto* sublib = proj.find_target("sublib");
    ASSERT_NE(sublib, nullptr);
    ASSERT_EQ(sublib->sources.size(), 2U);
    ASSERT_EQ(sublib->header_deps.size(), 1U);
    EXPECT_EQ(sublib->header_deps[0], "sub/include/sub.hpp");
    ASSERT_EQ(sublib->public_include_dirs.size(), 1U);
    EXPECT_EQ(sublib->public_include_dirs[0], "sub/include");
    ASSERT_TRUE(proj.source_compile_options.contains("sub/src/extra.cpp"));
    EXPECT_EQ(proj.source_compile_options.at("sub/src/extra.cpp").size(), 2U);
}

TEST(Phase2Model, RejectsInvalidStringMathAndMessageInputs)
{
    TempProjectDir dir("bad_str_math");
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad : {
             "string()\n",
             "string(UNKNOWN a b)\n",
             "string(FIND a b)\n",
             "string(FIND a b out BAD)\n",
             "string(SUBSTRING abc 0)\n",
             "string(SUBSTRING abc 9 1 out)\n",
             "string(SUBSTRING abc 0 -2 out)\n",
             "string(APPEND)\n",
             "string(REPLACE a b)\n",
             "string(REPLACE \"\" b out c)\n",
             "string(REGEX)\n",
             "string(REGEX BAD pat out in)\n",
             "string(TOUPPER only_one)\n",
             "math(BAD x \"1+1\")\n",
             "math(EXPR x \"1 / 0\")\n",
             "math(EXPR x \"1 % 0\")\n",
             "math(EXPR x \"1 +\")\n",
             "math(EXPR x \"(1 + 2\")\n",
             "math(EXPR x \"0x\")\n",
             "math(EXPR x \"1 2\")\n",
             "message(FATAL_ERROR \"boom\")\n",
             "file(READ only_one)\n",
             "file(READ missing.txt out)\n",
             "file(WRITE)\n",
         }) {
        valiant::parser::Parser parser(bad, "CMakeLists.txt");
        EXPECT_THROW(builder.build(parser.parse()), std::runtime_error) << bad;
    }
}

TEST(Phase2Model, RejectsInvalidSubdirectoryOptionAndSourcePropInputs)
{
    TempProjectDir dir("bad_sub_props");
    dir.touch("only_hdr.hpp");
    std::filesystem::create_directories(dir.path() / "loop");
    {
        std::ofstream ofs(dir.path() / "loop/CMakeLists.txt");
        ofs << "add_subdirectory(../loop)\n";
    }
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad : {
             "add_subdirectory()\n",
             "add_subdirectory(missing_dir)\n",
             "add_subdirectory(loop)\n",
             "option(ONLY_NAME)\n",
             "target_compile_features()\n",
             "target_compile_features(missing PUBLIC cxx_std_23)\n",
             "set_source_files_properties(a.cpp)\n",
             "add_executable(hdr_only only_hdr.hpp)\n",
             "add_library(hdr_only STATIC only_hdr.hpp)\n",
         }) {
        valiant::parser::Parser parser(bad, "CMakeLists.txt");
        EXPECT_THROW(builder.build(parser.parse()), std::runtime_error) << bad;
    }
}

TEST(Phase2Model, RejectsUnsafeAndReservedTargetNames)
{
    TempProjectDir dir("unsafe_names");
    dir.touch("src/main.cpp");
    valiant::model::ProjectModelBuilder builder(dir.path());

    for (const std::string bad_name : {
             "../outside",
             "/tmp/abs",
             "sub/app",
             "-bad",
             ".hidden",
             "..",
             "all",
             "clean",
             "test",
             "build",
             "install",
             "uninstall",
             "help",
             "a b",
             "a$b",
             "a:b",
             "a#b",
         }) {
        const std::string exe_cmake = "add_executable(\"" + bad_name + "\" src/main.cpp)\n";
        EXPECT_THROW(builder.build(valiant::parser::Parser(exe_cmake, "CMakeLists.txt").parse()), std::runtime_error)
            << bad_name;

        const std::string lib_cmake = "add_library(\"" + bad_name + "\" STATIC src/main.cpp)\n";
        EXPECT_THROW(builder.build(valiant::parser::Parser(lib_cmake, "CMakeLists.txt").parse()), std::runtime_error)
            << bad_name;

        const std::string ct_cmake = "add_custom_target(\"" + bad_name + "\" COMMAND echo hi)\n";
        EXPECT_THROW(builder.build(valiant::parser::Parser(ct_cmake, "CMakeLists.txt").parse()), std::runtime_error)
            << bad_name;
    }
}

TEST(Phase2Model, DrainsLargeStdoutAndStderrConcurrentlyWithoutDeadlock)
{
    TempProjectDir dir("pipe_deadlock");
    dir.touch("src/main.cpp");

    const std::string cmake
        = "cmake_minimum_required(VERSION 3.25)\n"
          "project(PipeTest LANGUAGES CXX)\n"
          "execute_process(\n"
          "    COMMAND /usr/bin/python3 -c \"import sys; "
          "sys.stderr.write('E' * 262144); sys.stderr.flush(); "
          "sys.stdout.write('O' * 262144); sys.stdout.flush()\"\n"
          "    OUTPUT_VARIABLE PROC_OUT\n"
          "    ERROR_VARIABLE PROC_ERR\n"
          "    RESULT_VARIABLE PROC_RC\n"
          ")\n"
          "string(LENGTH \"${PROC_OUT}\" OUT_LEN)\n"
          "string(LENGTH \"${PROC_ERR}\" ERR_LEN)\n"
          "if(NOT PROC_RC EQUAL 0 OR NOT OUT_LEN EQUAL 262144 OR NOT ERR_LEN EQUAL 262144)\n"
          "    message(FATAL_ERROR \"unexpected pipe result: rc=${PROC_RC} out=${OUT_LEN} err=${ERR_LEN}\")\n"
          "endif()\n"
          "execute_process(\n"
          "    COMMAND /usr/bin/python3 -c \"import sys; "
          "[((sys.stdout.write('O' * 4096), sys.stdout.flush()), "
          "(sys.stderr.write('E' * 4096), sys.stderr.flush())) for _ in range(64)]\"\n"
          "    OUTPUT_VARIABLE INT_OUT\n"
          "    ERROR_VARIABLE INT_ERR\n"
          "    RESULT_VARIABLE INT_RC\n"
          ")\n"
          "string(LENGTH \"${INT_OUT}\" INT_OUT_LEN)\n"
          "string(LENGTH \"${INT_ERR}\" INT_ERR_LEN)\n"
          "if(NOT INT_RC EQUAL 0 OR NOT INT_OUT_LEN EQUAL 262144 OR NOT INT_ERR_LEN EQUAL 262144)\n"
          "    message(FATAL_ERROR \"unexpected interleaved pipe result\")\n"
          "endif()\n"
          "add_executable(app src/main.cpp)\n";

    valiant::model::ProjectModelBuilder builder(dir.path());
    EXPECT_NO_THROW(builder.build(valiant::parser::Parser(cmake, "CMakeLists.txt").parse()));
}

TEST(Phase2Model, AppliesConfigureModeDefinitionsToOptionsAndStandards)
{
    TempProjectDir dir("cfg_defines");
    dir.touch("src/base.cpp");
    dir.touch("src/extra.cpp");

    const std::string cmake = "cmake_minimum_required(VERSION 3.25)\n"
                              "project(CfgDefines LANGUAGES CXX)\n"
                              "option(ENABLE_EXTRA \"Enable extra target\" OFF)\n"
                              "add_executable(base src/base.cpp)\n"
                              "if(ENABLE_EXTRA AND CUSTOM_MSG STREQUAL \"hello\")\n"
                              "    add_executable(extra src/extra.cpp)\n"
                              "endif()\n";

    valiant::model::ProjectModelBuilder builder(dir.path());
    const valiant::model::Project project = builder.build(valiant::parser::Parser(cmake, "CMakeLists.txt").parse(),
        { { "ENABLE_EXTRA", "ON" }, { "CMAKE_CXX_STANDARD", "20" }, { "CUSTOM_MSG", "hello" } });

    EXPECT_EQ(project.cxx_standard, "20");
    EXPECT_NE(project.find_target("base"), nullptr);
    EXPECT_NE(project.find_target("extra"), nullptr);
}

TEST(Phase2Model, RejectsSignedArithmeticOverflowAndEvaluatesInt64Boundaries)
{
    TempProjectDir dir("math_bounds");
    valiant::model::ProjectModelBuilder builder(dir.path());

    const std::string valid_cmake = "math(EXPR MIN_VAL \"-9223372036854775808\")\n"
                                    "math(EXPR MAX_VAL \"9223372036854775807\")\n"
                                    "math(EXPR HEX_MIN \"-0x8000000000000000\")\n"
                                    "math(EXPR SUB_MIN \"-9223372036854775807 - 1\")\n"
                                    "math(EXPR DIV_ONE \"(-9223372036854775808) / 1\")\n"
                                    "math(EXPR MUL_ONE \"(-9223372036854775808) * 1\")\n"
                                    "if(NOT MIN_VAL STREQUAL \"-9223372036854775808\" "
                                    "OR NOT MAX_VAL STREQUAL \"9223372036854775807\" "
                                    "OR NOT HEX_MIN STREQUAL \"-9223372036854775808\" "
                                    "OR NOT SUB_MIN STREQUAL \"-9223372036854775808\" "
                                    "OR NOT DIV_ONE STREQUAL \"-9223372036854775808\" "
                                    "OR NOT MUL_ONE STREQUAL \"-9223372036854775808\")\n"
                                    "    message(FATAL_ERROR \"boundary mismatch\")\n"
                                    "endif()\n";
    EXPECT_NO_THROW(builder.build(valiant::parser::Parser(valid_cmake, "CMakeLists.txt").parse()));

    for (const std::string expr : {
             "9223372036854775807 + 1",
             "-9223372036854775808 - 1",
             "4611686018427387904 * 2",
             "-4611686018427387905 * -2",
             "-9223372036854775808 * -1",
             "-1 * -9223372036854775808",
             "-9223372036854775808 / -1",
             "-9223372036854775808 % -1",
             "-(-9223372036854775808)",
             "--9223372036854775808",
             "9223372036854775808",
             "99999999999999999999999999",
             "-",
             "1 +",
         }) {
        const std::string bad_cmake = "math(EXPR BAD \"" + expr + "\")\n";
        try {
            (void)builder.build(valiant::parser::Parser(bad_cmake, "CMakeLists.txt").parse());
            FAIL() << "Expected overflow/syntax error for expr: " << expr;
        } catch (const std::runtime_error& exc) {
            EXPECT_TRUE(std::string(exc.what()).starts_with("CMakeLists.txt:")) << expr << " -> " << exc.what();
        }
    }
}

} // namespace
