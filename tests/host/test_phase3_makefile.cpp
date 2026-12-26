#include "valiant/codegen/makefile_generator.hpp"
#include "valiant/model/project_model.hpp"
#include "valiant/parser/parser.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace {

class TempBuildWorkspace {
public:
    explicit TempBuildWorkspace(const std::string& suffix)
        : path_(std::filesystem::temp_directory_path() / ("valiant_test_p3_" + suffix))
    {
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }

    ~TempBuildWorkspace()
    {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    void write_file(const std::string& rel, const std::string& content) const
    {
        const std::filesystem::path full = path_ / rel;
        std::filesystem::create_directories(full.parent_path());
        std::ofstream ofs(full);
        ofs << content;
    }

    const std::filesystem::path& path() const
    {
        return path_;
    }

private:
    std::filesystem::path path_;
};

TEST(Phase3Makefile, EmitsPosixHeaderVariablesAndTopologicalRules)
{
    TempBuildWorkspace ws("layout");
    ws.write_file("src/lib.c", "int add_one(int x) { return x + 1; }\n");
    ws.write_file("src/main.cpp", "extern \"C\" int add_one(int);\nint main() { return add_one(41) - 42; }\n");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(Mixed LANGUAGES C CXX)\n"
                              "add_library(core STATIC src/lib.c)\n"
                              "add_executable(app src/main.cpp)\n"
                              "target_link_libraries(app PRIVATE core)\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(ws.path());
    const valiant::model::Project project = builder.build(parser.parse());

    valiant::codegen::MakefileGenerator generator;
    const std::string makefile = generator.generate(project, ws.path(), ws.path());

    EXPECT_TRUE(makefile.starts_with(".POSIX:\n"));
    EXPECT_NE(makefile.find("CC :::= cc"), std::string::npos);
    EXPECT_NE(makefile.find("CXX :::= c++"), std::string::npos);
    EXPECT_NE(makefile.find("AR :::= ar"), std::string::npos);
    EXPECT_NE(makefile.find("core_SOURCES :::= src/lib.c"), std::string::npos);
    EXPECT_NE(makefile.find("core_OBJECTS :::= build/core/src/lib.c.o"), std::string::npos);
    EXPECT_NE(makefile.find("app_SOURCES :::= src/main.cpp"), std::string::npos);
    EXPECT_NE(makefile.find("app_OBJECTS :::= build/app/src/main.cpp.o"), std::string::npos);
    EXPECT_NE(makefile.find("build/core/src/lib.c.o: src/lib.c"), std::string::npos);
    EXPECT_NE(makefile.find("build/app/src/main.cpp.o: src/main.cpp"), std::string::npos);
    EXPECT_NE(makefile.find("@mkdir -p $(@D)"), std::string::npos);
    EXPECT_NE(makefile.find(".PHONY: all clean"), std::string::npos);

    const std::size_t lib_pos = makefile.find("libcore.a:");
    const std::size_t app_pos = makefile.find("app:");
    ASSERT_NE(lib_pos, std::string::npos);
    ASSERT_NE(app_pos, std::string::npos);
    EXPECT_LT(lib_pos, app_pos);
}

TEST(Phase3Makefile, PassesDryRunAndBuildsExecutableViaMake)
{
    TempBuildWorkspace ws("live_make");
    ws.write_file("include/math_api.h", "#pragma once\nint square_val(int x);\n");
    ws.write_file("src/math_api.cpp", "#include \"math_api.h\"\nint square_val(int x) { return x * x; }\n");
    ws.write_file("src/main.cpp", "#include \"math_api.h\"\nint main() { return square_val(3) == 9 ? 0 : 1; }\n");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(LiveMake LANGUAGES CXX)\n"
                              "add_library(mathlib STATIC src/math_api.cpp)\n"
                              "target_include_directories(mathlib PUBLIC include)\n"
                              "add_executable(runner src/main.cpp)\n"
                              "target_link_libraries(runner PRIVATE mathlib)\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(ws.path());
    const valiant::model::Project project = builder.build(parser.parse());

    valiant::codegen::MakefileGenerator generator;
    ws.write_file("Makefile", generator.generate(project, ws.path(), ws.path()));

    const std::string dry_cmd = "make -C \"" + ws.path().string() + "\" -n >/dev/null";
    EXPECT_EQ(std::system(dry_cmd.c_str()), 0);

    const std::string build_cmd = "CCACHE_DISABLE=1 make -C \"" + ws.path().string() + "\" >/dev/null";
    EXPECT_EQ(std::system(build_cmd.c_str()), 0);

    const std::string run_cmd = "\"" + (ws.path() / "runner").string() + "\"";
    EXPECT_EQ(std::system(run_cmd.c_str()), 0);

    const std::string clean_cmd = "make -C \"" + ws.path().string() + "\" clean >/dev/null";
    EXPECT_EQ(std::system(clean_cmd.c_str()), 0);
    EXPECT_FALSE(std::filesystem::exists(ws.path() / "runner"));
}

TEST(Phase3Makefile, BuildsSharedLibraryTransitiveStaticChainAndOutOfSource)
{
    TempBuildWorkspace ws("out_of_source");
    ws.write_file("src_dir/inc_a/a.h", "#pragma once\nextern \"C\" int val_a();\n");
    ws.write_file("src_dir/a.cpp", "#include \"a.h\"\nint val_a() { return 20; }\n");
    ws.write_file("src_dir/inc_b/b.h", "#pragma once\nextern \"C\" int val_b();\n");
    ws.write_file("src_dir/b.cpp", "#include \"a.h\"\n#include \"b.h\"\nint val_b() { return val_a() + 22; }\n");
    ws.write_file("src_dir/c.cpp", "extern \"C\" int val_b();\nextern \"C\" int val_c() { return val_b(); }\n");
    ws.write_file("src_dir/main.c", "extern int val_c(void);\nint main(void) { return val_c() == 42 ? 0 : 1; }\n");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(Transitive LANGUAGES C CXX)\n"
                              "add_library(liba STATIC a.cpp)\n"
                              "target_include_directories(liba PUBLIC inc_a)\n"
                              "add_library(libb STATIC b.cpp)\n"
                              "target_include_directories(libb PUBLIC inc_b)\n"
                              "target_link_libraries(libb PUBLIC liba)\n"
                              "add_library(libc SHARED c.cpp)\n"
                              "target_link_libraries(libc PRIVATE libb)\n"
                              "add_executable(app main.c)\n"
                              "target_link_libraries(app PRIVATE libc)\n";

    const std::filesystem::path src_dir   = ws.path() / "src_dir";
    const std::filesystem::path build_dir = ws.path() / "build_dir";
    std::filesystem::create_directories(build_dir);

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(src_dir);
    const valiant::model::Project project = builder.build(parser.parse());

    valiant::codegen::MakefileGenerator generator;
    ws.write_file("build_dir/Makefile", generator.generate(project, src_dir, build_dir));

    const std::string dry_cmd = "make -C \"" + build_dir.string() + "\" -n >/dev/null";
    EXPECT_EQ(std::system(dry_cmd.c_str()), 0);

    const std::string build_cmd = "CCACHE_DISABLE=1 make -C \"" + build_dir.string() + "\" >/dev/null";
    EXPECT_EQ(std::system(build_cmd.c_str()), 0);

    const std::string run_cmd = "\"" + (build_dir / "app").string() + "\"";
    EXPECT_EQ(std::system(run_cmd.c_str()), 0);
}

TEST(Phase3Makefile, RejectsUnsupportedSourceExtensionAndMatchesCmake)
{
    TempBuildWorkspace ws("cmake_equiv");
    ws.write_file("main.cpp", "int main() { return (6 * 7) == 42 ? 0 : 1; }\n");
    ws.write_file("bad.xyz", "ignored\n");

    const std::string bad_cmake = "add_executable(bad bad.xyz)\n";
    valiant::parser::Parser bad_parser(bad_cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder bad_builder(ws.path());
    valiant::codegen::MakefileGenerator gen;
    EXPECT_THROW(gen.generate(bad_builder.build(bad_parser.parse()), ws.path(), ws.path()), std::runtime_error);

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(Equiv LANGUAGES CXX)\n"
                              "add_executable(equiv_app main.cpp)\n";
    ws.write_file("CMakeLists.txt", cmake);

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(ws.path());
    ws.write_file(
        "valiant_build/Makefile", gen.generate(builder.build(parser.parse()), ws.path(), ws.path() / "valiant_build"));

    const std::string v_cmd = "CCACHE_DISABLE=1 make -C \"" + (ws.path() / "valiant_build").string() + "\" >/dev/null";
    ASSERT_EQ(std::system(v_cmd.c_str()), 0);
    const int v_status = std::system(("\"" + (ws.path() / "valiant_build/equiv_app").string() + "\"").c_str());
    EXPECT_EQ(v_status, 0);

    const std::string ref_cmd = "CCACHE_DISABLE=1 c++ -std=c++23 -O2 \"" + (ws.path() / "main.cpp").string()
        + "\" -o \"" + (ws.path() / "ref_app").string() + "\"";
    ASSERT_EQ(std::system(ref_cmd.c_str()), 0);
    EXPECT_EQ(std::system(("\"" + (ws.path() / "ref_app").string() + "\"").c_str()), v_status);

    if (std::system("command -v cmake >/dev/null 2>&1") == 0) {
        const std::string cm_cfg = "CCACHE_DISABLE=1 cmake -S \"" + ws.path().string() + "\" -B \""
            + (ws.path() / "cm_build").string() + "\" -DCMAKE_CXX_COMPILER=/usr/bin/g++ >/dev/null 2>&1";
        const std::string cm_bld
            = "CCACHE_DISABLE=1 cmake --build \"" + (ws.path() / "cm_build").string() + "\" >/dev/null";
        ASSERT_EQ(std::system(cm_cfg.c_str()), 0);
        ASSERT_EQ(std::system(cm_bld.c_str()), 0);
        EXPECT_EQ(std::system(("\"" + (ws.path() / "cm_build/equiv_app").string() + "\"").c_str()), v_status);
    }
}

TEST(Phase3Makefile, OrdersDiamondStaticArchivesAndSanitizesObjectPaths)
{
    const std::string up_obj  = valiant::codegen::MakefileGenerator::object_path_for("app", "../common/u.cpp");
    const std::string abs_obj = valiant::codegen::MakefileGenerator::object_path_for("app", "/tmp/gen.cpp");
    EXPECT_TRUE(up_obj.starts_with("build/app/"));
    EXPECT_EQ(up_obj.find(".."), std::string::npos);
    EXPECT_TRUE(abs_obj.starts_with("build/app/"));
    EXPECT_EQ(abs_obj.find(".."), std::string::npos);

    TempBuildWorkspace ws("diamond_static");
    ws.write_file("base.c", "int base_fn(void) { return 42; }\n");
    ws.write_file("mid.c", "extern int base_fn(void);\nint mid_fn(void) { return base_fn(); }\n");
    ws.write_file("main.c", "extern int mid_fn(void);\nint main(void) { return mid_fn() == 42 ? 0 : 1; }\n");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(Diamond LANGUAGES C)\n"
                              "add_library(libbase STATIC base.c)\n"
                              "add_library(libmid STATIC mid.c)\n"
                              "target_link_libraries(libmid PRIVATE libbase)\n"
                              "add_executable(app main.c)\n"
                              "target_link_libraries(app PRIVATE libbase libmid)\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(ws.path());
    const valiant::model::Project project = builder.build(parser.parse());

    valiant::codegen::MakefileGenerator gen;
    ws.write_file("Makefile", gen.generate(project, ws.path(), ws.path()));

    const std::string build_cmd = "CCACHE_DISABLE=1 make -C \"" + ws.path().string() + "\" >/dev/null";
    EXPECT_EQ(std::system(build_cmd.c_str()), 0);
    EXPECT_EQ(std::system(("\"" + (ws.path() / "app").string() + "\"").c_str()), 0);
}

TEST(Phase3Makefile, BuildsAssemblyAndCWithMake)
{
    TempBuildWorkspace ws("asm_c");
    ws.write_file("include/asm_defs.h", "#define ASM_RET 42\n");

#if defined(__x86_64__)
    const std::string pp_asm  = "#include \"asm_defs.h\"\n"
                                ".text\n"
                                ".globl val_pp\n"
                                "val_pp:\n"
                                "    movl $ASM_RET, %eax\n"
                                "    ret\n"
                                ".section .note.GNU-stack,\"\",@progbits\n";
    const std::string raw_asm = ".text\n"
                                ".globl val_raw\n"
                                "val_raw:\n"
                                "    movl $0, %eax\n"
                                "    ret\n"
                                ".section .note.GNU-stack,\"\",@progbits\n";
#elif defined(__aarch64__)
    const std::string pp_asm  = "#include \"asm_defs.h\"\n"
                                ".text\n"
                                ".globl val_pp\n"
                                "val_pp:\n"
                                "    mov w0, #ASM_RET\n"
                                "    ret\n"
                                ".section .note.GNU-stack,\"\",@progbits\n";
    const std::string raw_asm = ".text\n"
                                ".globl val_raw\n"
                                "val_raw:\n"
                                "    mov w0, #0\n"
                                "    ret\n"
                                ".section .note.GNU-stack,\"\",@progbits\n";
#else
#error "Unsupported host architecture for assembly test"
#endif

    ws.write_file("src/val_pp.S", pp_asm);
    ws.write_file("src/val_raw.s", raw_asm);
    ws.write_file("src/main.c",
        "extern int val_pp(void);\n"
        "extern int val_raw(void);\n"
        "int main(void) { return (val_pp() == 42 && val_raw() == 0) ? 0 : 1; }\n");

    const std::string cmake = "cmake_minimum_required(VERSION 3.20)\n"
                              "project(AsmDemo LANGUAGES C ASM)\n"
                              "add_library(asmshared SHARED src/val_pp.S)\n"
                              "target_include_directories(asmshared PUBLIC include)\n"
                              "add_executable(app src/main.c src/val_pp.S src/val_raw.s)\n"
                              "target_include_directories(app PRIVATE include)\n";

    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(ws.path());
    const valiant::model::Project project = builder.build(parser.parse());

    valiant::codegen::MakefileGenerator gen;
    const std::string makefile = gen.generate(project, ws.path(), ws.path());
    ws.write_file("Makefile", makefile);

    EXPECT_NE(makefile.find("AS :::= cc\n"), std::string::npos);
    EXPECT_NE(makefile.find("ASFLAGS :::=\n"), std::string::npos);
    EXPECT_NE(makefile.find("$(AS) $(ASFLAGS) -fPIC $(asmshared_INCLUDES) -c src/val_pp.S -o $@"), std::string::npos);
    EXPECT_NE(makefile.find("$(AS) $(ASFLAGS) $(app_INCLUDES) -c src/val_pp.S -o $@"), std::string::npos);
    EXPECT_NE(makefile.find("$(AS) $(ASFLAGS) $(app_INCLUDES) -c src/val_raw.s -o $@"), std::string::npos);
    EXPECT_NE(makefile.find("\t$(CC) $(CFLAGS) -o $@ $(app_OBJECTS)\n"), std::string::npos);
    EXPECT_EQ(makefile.find("\t$(CXX) $(CXXFLAGS) -o $@ $(app_OBJECTS)"), std::string::npos);

    const std::string dry_cmd = "make -C \"" + ws.path().string() + "\" -n >/dev/null";
    EXPECT_EQ(std::system(dry_cmd.c_str()), 0);

    const std::string build_cmd = "CCACHE_DISABLE=1 make -C \"" + ws.path().string() + "\" >/dev/null";
    EXPECT_EQ(std::system(build_cmd.c_str()), 0);

    const std::string run_cmd = "\"" + (ws.path() / "app").string() + "\"";
    EXPECT_EQ(std::system(run_cmd.c_str()), 0);

    const std::string clean_cmd = "make -C \"" + ws.path().string() + "\" clean >/dev/null";
    EXPECT_EQ(std::system(clean_cmd.c_str()), 0);
    EXPECT_FALSE(std::filesystem::exists(ws.path() / "app"));
}

TEST(Phase3Makefile, BuildsCustomRulesCompileOptionsAndCleanTargets)
{
    TempBuildWorkspace ws("custom_rules");
    ws.write_file("src/main.cpp",
        "#ifndef CUSTOM_VAL\n"
        "#error missing CUSTOM_VAL\n"
        "#endif\n"
        "int main() { return CUSTOM_VAL == 42 ? 0 : 1; }\n");

    const std::string cmake
        = "cmake_minimum_required(VERSION 3.25)\n"
          "project(CustomBuild LANGUAGES CXX)\n"
          "set(CMAKE_CXX_STANDARD 20)\n"
          "set(CMAKE_CXX_EXTENSIONS OFF)\n"
          "add_executable(app src/main.cpp)\n"
          "target_compile_options(app PRIVATE -DCUSTOM_VAL=42 -Wall)\n"
          "add_custom_command(\n"
          "    OUTPUT \"${CMAKE_CURRENT_BINARY_DIR}/gen/hello.txt\"\n"
          "    COMMAND ${CMAKE_COMMAND} -E remove -f \"${CMAKE_CURRENT_BINARY_DIR}/gen/hello.txt\"\n"
          "    COMMAND sh -c \"echo 'hello world' > gen/hello.txt\"\n"
          "    WORKING_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}\"\n"
          "    COMMENT \"Generating hello.txt with spaces\"\n"
          "    VERBATIM\n"
          ")\n"
          "add_custom_target(gen_all ALL\n"
          "    DEPENDS \"${CMAKE_CURRENT_BINARY_DIR}/gen/hello.txt\"\n"
          ")\n"
          "add_custom_target(side_note\n"
          "    COMMAND printf '%s\\\\n' \"it's ok $PATH\"\n"
          "    COMMENT \"Printing quoted note\"\n"
          "    VERBATIM\n"
          ")\n";

    const std::filesystem::path self_candidate = std::filesystem::exists("build/valiant")
        ? std::filesystem::path("build/valiant")
        : std::filesystem::path("valiant");
    const std::string self_cmd                 = std::filesystem::exists(self_candidate)
        ? std::filesystem::weakly_canonical(self_candidate).generic_string()
        : "valiant";
    valiant::parser::Parser parser(cmake, "CMakeLists.txt");
    valiant::model::ProjectModelBuilder builder(ws.path(), { }, ws.path(), self_cmd);
    const valiant::model::Project project = builder.build(parser.parse());

    valiant::codegen::MakefileGenerator gen;
    const std::string makefile = gen.generate(project, ws.path(), ws.path());
    ws.write_file("Makefile", makefile);

    EXPECT_NE(makefile.find("-std=c++20"), std::string::npos);
    EXPECT_NE(makefile.find("app_COMPILE_OPTIONS :::= -DCUSTOM_VAL=42 -Wall"), std::string::npos);
    EXPECT_NE(makefile.find(".PHONY: all clean gen_all side_note"), std::string::npos);
    EXPECT_NE(makefile.find("'it'\\''s ok $$PATH'"), std::string::npos);

    const std::string dry_cmd = "make -C \"" + ws.path().string() + "\" -n >/dev/null";
    EXPECT_EQ(std::system(dry_cmd.c_str()), 0);

    const std::string build_cmd = "CCACHE_DISABLE=1 make -C \"" + ws.path().string() + "\" >/dev/null";
    EXPECT_EQ(std::system(build_cmd.c_str()), 0);
    EXPECT_TRUE(std::filesystem::exists(ws.path() / "gen/hello.txt"));
    EXPECT_EQ(std::system(("\"" + (ws.path() / "app").string() + "\"").c_str()), 0);

    const std::string clean_cmd = "make -C \"" + ws.path().string() + "\" clean >/dev/null";
    EXPECT_EQ(std::system(clean_cmd.c_str()), 0);
    EXPECT_FALSE(std::filesystem::exists(ws.path() / "gen/hello.txt"));
}

TEST(Phase3Makefile, BuildsAndRunsSequentialTestTarget)
{
    TempBuildWorkspace ws("test_target");
    ws.write_file("src/ok.cpp", "int main() { return 0; }\n");
    ws.write_file("src/fail.cpp", "int main() { return 1; }\n");

    const std::string cmake_pass = "cmake_minimum_required(VERSION 3.25)\n"
                                   "project(TestPass LANGUAGES CXX)\n"
                                   "add_executable(ok_bin src/ok.cpp)\n"
                                   "enable_testing()\n"
                                   "add_test(NAME exe_ok COMMAND ok_bin)\n"
                                   "add_test(NAME sh_ok COMMAND sh -c \"exit 0\")\n";

    valiant::model::ProjectModelBuilder builder(ws.path());
    valiant::codegen::MakefileGenerator gen;
    const std::string mk_pass = gen.generate(
        builder.build(valiant::parser::Parser(cmake_pass, "CMakeLists.txt").parse()), ws.path(), ws.path());
    ws.write_file("Makefile", mk_pass);

    EXPECT_NE(mk_pass.find("test:\n"), std::string::npos);
    EXPECT_NE(mk_pass.find("./ok_bin"), std::string::npos);
    EXPECT_NE(mk_pass.find(".PHONY: all clean test"), std::string::npos);
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + ws.path().string() + "\" >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("make -C \"" + ws.path().string() + "\" test >/dev/null").c_str()), 0);

    const std::string cmake_fail = "cmake_minimum_required(VERSION 3.25)\n"
                                   "project(TestFail LANGUAGES CXX)\n"
                                   "add_executable(fail_bin src/fail.cpp)\n"
                                   "enable_testing()\n"
                                   "add_test(NAME exe_fail COMMAND fail_bin)\n";
    ws.write_file("Makefile",
        gen.generate(
            builder.build(valiant::parser::Parser(cmake_fail, "CMakeLists.txt").parse()), ws.path(), ws.path()));
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + ws.path().string() + "\" >/dev/null").c_str()), 0);
    EXPECT_NE(std::system(("make -C \"" + ws.path().string() + "\" test >/dev/null 2>&1").c_str()), 0);
}

TEST(Phase3Makefile, BuildsVictoriOsStyleScriptedProjectWithGTest)
{
    TempBuildWorkspace ws("scripted_gtest");
    ws.write_file("tpl.in", "#define MAGIC_VAL @MAGIC@\n");
    ws.write_file("src/test_main.cpp",
        "#include <gtest/gtest.h>\n"
        "#include \"magic.h\"\n"
        "TEST(Scripted, MagicIs42) { EXPECT_EQ(MAGIC_VAL, 42); }\n");

    const std::string cmake
        = "cmake_minimum_required(VERSION 3.25)\n"
          "project(ScriptedGTest LANGUAGES CXX)\n"
          "set(CMAKE_CXX_STANDARD 23)\n"
          "set(CMAKE_CXX_EXTENSIONS OFF)\n"
          "find_package(GTest REQUIRED)\n"
          "set(MAGIC 42)\n"
          "configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/tpl.in\" \"${CMAKE_CURRENT_BINARY_DIR}/inc/magic.h\" @ONLY)\n"
          "add_executable(unit_runner src/test_main.cpp)\n"
          "target_include_directories(unit_runner PRIVATE \"${CMAKE_CURRENT_BINARY_DIR}/inc\")\n"
          "target_compile_options(unit_runner PRIVATE -Wall -Wextra -Werror)\n"
          "target_link_libraries(unit_runner PRIVATE GTest::gtest_main)\n"
          "enable_testing()\n"
          "add_test(NAME unit_runner_test COMMAND unit_runner)\n";

    const std::filesystem::path bld = ws.path() / "bld";
    std::filesystem::create_directories(bld);
    valiant::model::ProjectModelBuilder builder(ws.path(), { }, bld, "valiant");
    valiant::codegen::MakefileGenerator gen;
    ws.write_file("bld/Makefile",
        gen.generate(builder.build(valiant::parser::Parser(cmake, "CMakeLists.txt").parse()), ws.path(), bld));

    EXPECT_EQ(std::system(("make -C \"" + bld.string() + "\" -n >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld.string() + "\" >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("make -C \"" + bld.string() + "\" test >/dev/null").c_str()), 0);
}

TEST(Phase3Makefile, BuildsSubdirectoryScriptModeAndSourceCompileOptions)
{
    TempBuildWorkspace ws("subdir_script");
    ws.write_file("sub/gen.cmake",
        "file(READ \"${IN_FILE}\" RAW)\n"
        "string(FIND \"${RAW}\" \"=\" EQ_POS)\n"
        "math(EXPR START \"${EQ_POS} + 1\")\n"
        "string(SUBSTRING \"${RAW}\" ${START} -1 NUM)\n"
        "file(WRITE \"${OUT_FILE}\" \"#define GEN_VAL ${NUM}\\n\")\n");
    ws.write_file("sub/val.txt", "k=42");
    ws.write_file("sub/src/unit.cpp",
        "#include \"gen.hpp\"\n"
        "#ifndef PER_FILE_DEF\n"
        "#error missing PER_FILE_DEF\n"
        "#endif\n"
        "int get_val() { return GEN_VAL + PER_FILE_DEF; }\n");
    ws.write_file("sub/CMakeLists.txt",
        "project(Sub LANGUAGES CXX)\n"
        "set(GEN_HDR \"${CMAKE_CURRENT_BINARY_DIR}/gen.hpp\")\n"
        "add_custom_command(\n"
        "    OUTPUT \"${GEN_HDR}\"\n"
        "    COMMAND ${CMAKE_COMMAND} \"-DIN_FILE=${CMAKE_CURRENT_SOURCE_DIR}/val.txt\" \"-DOUT_FILE=${GEN_HDR}\" -P "
        "\"${CMAKE_CURRENT_SOURCE_DIR}/gen.cmake\"\n"
        "    DEPENDS \"${CMAKE_CURRENT_SOURCE_DIR}/val.txt\" \"${CMAKE_CURRENT_SOURCE_DIR}/gen.cmake\"\n"
        "    VERBATIM\n"
        ")\n"
        "add_library(sublib STATIC src/unit.cpp \"${GEN_HDR}\")\n"
        "target_include_directories(sublib PRIVATE \"${CMAKE_CURRENT_BINARY_DIR}\")\n"
        "set_source_files_properties(src/unit.cpp PROPERTIES COMPILE_OPTIONS \"-DPER_FILE_DEF=0\")\n"
        "target_compile_features(sublib PUBLIC cxx_std_23)\n"
        "include(CTest)\n");
    ws.write_file("main.cpp", "int get_val();\nint main() { return get_val() == 42 ? 0 : 1; }\n");
    ws.write_file("CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.25)\n"
        "project(Top LANGUAGES CXX)\n"
        "add_subdirectory(sub)\n"
        "add_executable(top_app main.cpp)\n"
        "target_link_libraries(top_app PRIVATE sublib)\n"
        "add_test(NAME top_app_test COMMAND top_app)\n");

    const std::filesystem::path self_candidate = std::filesystem::exists("build/valiant")
        ? std::filesystem::path("build/valiant")
        : std::filesystem::path("valiant");
    const std::string self_cmd                 = std::filesystem::exists(self_candidate)
        ? std::filesystem::weakly_canonical(self_candidate).generic_string()
        : "valiant";
    const std::filesystem::path bld            = ws.path() / "bld";
    std::filesystem::create_directories(bld);

    valiant::model::ProjectModelBuilder builder(ws.path(), { }, bld, self_cmd);
    std::ifstream ifs(ws.path() / "CMakeLists.txt");
    std::string cmake((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    valiant::codegen::MakefileGenerator gen;
    const std::string makefile = gen.generate(
        builder.build(valiant::parser::Parser(cmake, (ws.path() / "CMakeLists.txt").string()).parse()), ws.path(), bld);
    ws.write_file("bld/Makefile", makefile);

    EXPECT_NE(makefile.find("-DPER_FILE_DEF=0"), std::string::npos);
    EXPECT_NE(makefile.find("sub/gen.hpp"), std::string::npos);
    EXPECT_EQ(std::system(("make -C \"" + bld.string() + "\" -n >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld.string() + "\" >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("make -C \"" + bld.string() + "\" test >/dev/null").c_str()), 0);
}

TEST(Phase3Makefile, BuildsSameStemMixedLanguageSourcesAndDistinctTargetNames)
{
    EXPECT_NE(valiant::codegen::MakefileGenerator::object_path_for("app", "/tmp/foo.c"),
        valiant::codegen::MakefileGenerator::object_path_for("app", "tmp/foo.c"));
    EXPECT_NE(valiant::codegen::MakefileGenerator::object_path_for("app", "/tmp/foo.c"),
        valiant::codegen::MakefileGenerator::object_path_for("app", "__abs__/tmp/foo.c"));
    EXPECT_NE(valiant::codegen::MakefileGenerator::object_path_for("app", "../foo.c"),
        valiant::codegen::MakefileGenerator::object_path_for("app", "__up__/foo.c"));
    EXPECT_EQ(valiant::codegen::MakefileGenerator::object_path_for("app", "../ext_up/foo.c"),
        "build/app/__up__/ext_up/foo.c.o");

    TempBuildWorkspace ws("collisions");
    const std::filesystem::path proj_dir = ws.path() / "proj";
    const std::filesystem::path abs_dir  = ws.path() / "external/tmp";
    ws.write_file("proj/src/foo.c", "int c_foo(void) { return 10; }\n");
    ws.write_file("proj/src/foo.cpp",
        "extern \"C\" int c_foo(void);\n"
        "extern \"C\" int c_rel_tmp(void);\n"
        "extern \"C\" int c_abs_tmp(void);\n"
        "extern \"C\" int c_lit_up(void);\n"
        "extern \"C\" int c_parent_up(void);\n"
        "extern \"C\" int cxx_foo() { return c_foo() + c_rel_tmp() + c_abs_tmp() + c_lit_up() + c_parent_up(); }\n");
    ws.write_file("proj/tmp/foo.c", "int c_rel_tmp(void) { return 5; }\n");
    ws.write_file("external/tmp/foo.c", "int c_abs_tmp(void) { return 7; }\n");
    ws.write_file("proj/__up__/foo.c", "int c_lit_up(void) { return 9; }\n");
    ws.write_file("ext_up/foo.c", "int c_parent_up(void) { return 11; }\n");
    ws.write_file("proj/src/main.c", "extern int cxx_foo(void);\nint main(void) { return cxx_foo() == 42 ? 0 : 1; }\n");

    const std::string abs_src = (abs_dir / "foo.c").generic_string();
    const std::string cmake   = "cmake_minimum_required(VERSION 3.25)\n"
                                "project(Collisions LANGUAGES C CXX)\n"
                                "add_library(a-b STATIC src/foo.c src/foo.cpp tmp/foo.c \""
        + abs_src
        + "\" __up__/foo.c ../ext_up/foo.c)\n"
          "add_executable(a_b src/main.c)\n"
          "target_link_libraries(a_b PRIVATE a-b)\n";

    valiant::model::ProjectModelBuilder builder(proj_dir);
    valiant::codegen::MakefileGenerator gen;
    const std::string makefile
        = gen.generate(builder.build(valiant::parser::Parser(cmake, "CMakeLists.txt").parse()), proj_dir, proj_dir);
    ws.write_file("proj/Makefile", makefile);

    EXPECT_NE(makefile.find("a_db_OBJECTS :::="), std::string::npos);
    EXPECT_NE(makefile.find("build/a_db/src/foo.c.o"), std::string::npos);
    EXPECT_NE(makefile.find("build/a_db/src/foo.cpp.o"), std::string::npos);
    EXPECT_NE(makefile.find("build/a_db/tmp/foo.c.o"), std::string::npos);
    EXPECT_NE(makefile.find("build/a_db/__abs__/"), std::string::npos);
    EXPECT_NE(makefile.find("build/a_db/___up__/foo.c.o"), std::string::npos);
    EXPECT_NE(makefile.find("ext_up/foo.c.o"), std::string::npos);
    EXPECT_NE(makefile.find("a__b_OBJECTS :::= build/a__b/src/main.c.o"), std::string::npos);

    EXPECT_EQ(std::system(("make -C \"" + proj_dir.string() + "\" -n >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + proj_dir.string() + "\" >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("\"" + (proj_dir / "a_b").string() + "\"").c_str()), 0);
    EXPECT_EQ(std::system(("make -C \"" + proj_dir.string() + "\" clean >/dev/null").c_str()), 0);
    EXPECT_FALSE(std::filesystem::exists(proj_dir / "a_b"));
    EXPECT_FALSE(std::filesystem::exists(proj_dir / "liba-b.a"));
}

TEST(Phase3Makefile, RejectsEscapingArtefactsAndUnsafeMakePaths)
{
    TempBuildWorkspace ws("escape_reject");
    valiant::codegen::MakefileGenerator gen;
    const valiant::ast::SourceLocation loc { 1, 1, 0, "CMakeLists.txt" };

    for (const std::string bad_name : { "../outside", "clean", "all", "test", "a b", "a$b" }) {
        valiant::model::Project proj;
        valiant::model::Target t;
        t.name = bad_name;
        t.type = valiant::model::TargetType::Executable;
        t.sources.push_back("src/main.cpp");
        t.loc = loc;
        proj.targets.push_back(t);
        EXPECT_THROW(gen.generate(proj, ws.path(), ws.path()), std::runtime_error) << bad_name;
    }

    const std::filesystem::path oos_src = ws.path() / "sub_src";
    const std::filesystem::path oos_bld = oos_src / "bld";
    std::filesystem::create_directories(oos_bld);

    for (const std::string& bad_out : std::vector<std::string> {
             "../escape.txt",
             "gen/../../escape.txt",
             (ws.path() / "gen/../../escape.txt").generic_string(),
             "/tmp/escape.txt",
             "Makefile",
             "build/sneaky.txt",
             "gen/bad space.txt",
             "gen/a$b.txt",
         }) {
        valiant::model::Project proj;
        valiant::model::CustomCommand cc;
        cc.outputs.push_back(bad_out);
        cc.commands.push_back({ "echo", "hi" });
        cc.loc = loc;
        proj.custom_commands.push_back(cc);
        EXPECT_THROW(gen.generate(proj, ws.path(), ws.path()), std::runtime_error) << bad_out;
    }

    {
        valiant::model::Project proj;
        valiant::model::CustomCommand cc;
        cc.outputs.push_back((oos_bld / "gen/../../escape.txt").generic_string());
        cc.commands.push_back({ "echo", "hi" });
        cc.loc = loc;
        proj.custom_commands.push_back(cc);
        EXPECT_THROW(gen.generate(proj, oos_src, oos_bld), std::runtime_error);
    }

    for (const std::string bad_path : { "src/bad space.cpp", "inc/$var", "inc/a#b", "inc/a:b" }) {
        valiant::model::Project proj;
        valiant::model::Target t;
        t.name = "safe_app";
        t.type = valiant::model::TargetType::Executable;
        t.sources.push_back(bad_path);
        t.loc = loc;
        proj.targets.push_back(t);
        EXPECT_THROW(gen.generate(proj, ws.path(), ws.path()), std::runtime_error) << bad_path;
    }

    {
        valiant::model::Project proj;
        valiant::model::Target t;
        t.name    = "dup_obj_app";
        t.type    = valiant::model::TargetType::Executable;
        t.sources = { "src/dup.cpp", "./src/dup.cpp" };
        t.loc     = loc;
        proj.targets.push_back(t);
        EXPECT_THROW(gen.generate(proj, ws.path(), ws.path()), std::runtime_error);
    }
}

TEST(Phase3Makefile, BuildsMultiOutputCustomCommandOnceAndHonoursCliDefines)
{
    TempBuildWorkspace ws("multi_out");
    const std::filesystem::path src_dir = ws.path() / "src_dir";
    const std::filesystem::path bld_dir = ws.path() / "bld_dir";
    std::filesystem::create_directories(src_dir / "src");
    std::filesystem::create_directories(bld_dir);

    ws.write_file("src_dir/spec.in", "v1\n");
    ws.write_file("src_dir/src/main.cpp",
        "#include \"a.hpp\"\n"
        "#include \"b.hpp\"\n"
        "#ifndef CLI_BONUS\n"
        "#error missing CLI_BONUS\n"
        "#endif\n"
        "int main() { return (VA + VB + CLI_BONUS) == 50 ? 0 : 1; }\n");

    ws.write_file("src_dir/CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.25)\n"
        "project(MultiOut LANGUAGES CXX)\n"
        "add_custom_command(\n"
        "    OUTPUT \"${CMAKE_CURRENT_BINARY_DIR}/gen/a.hpp\" \"${CMAKE_CURRENT_BINARY_DIR}/gen/b.hpp\"\n"
        "    COMMAND sh -c \"echo run >> count.log && echo '#define VA 20' > gen/a.hpp && "
        "echo '#define VB 22' > gen/b.hpp\"\n"
        "    DEPENDS \"${CMAKE_CURRENT_SOURCE_DIR}/spec.in\"\n"
        "    WORKING_DIRECTORY \"${CMAKE_CURRENT_BINARY_DIR}\"\n"
        "    COMMENT \"Generating paired headers\"\n"
        "    VERBATIM\n"
        ")\n"
        "add_executable(multi_app src/main.cpp "
        "\"${CMAKE_CURRENT_BINARY_DIR}/gen/a.hpp\" \"${CMAKE_CURRENT_BINARY_DIR}/gen/b.hpp\")\n"
        "target_include_directories(multi_app PRIVATE \"${CMAKE_CURRENT_BINARY_DIR}/gen\")\n"
        "target_compile_options(multi_app PRIVATE \"-DCLI_BONUS=${CLI_BONUS}\")\n");

    const std::filesystem::path self_candidate = std::filesystem::exists("build/valiant")
        ? std::filesystem::path("build/valiant")
        : std::filesystem::path("valiant");
    const std::string self_cmd                 = std::filesystem::exists(self_candidate)
        ? std::filesystem::weakly_canonical(self_candidate).generic_string()
        : "valiant";

    const std::string cfg_cmd
        = "\"" + self_cmd + "\" -DCLI_BONUS=8 -S \"" + src_dir.string() + "\" -B \"" + bld_dir.string() + "\"";
    ASSERT_EQ(std::system(cfg_cmd.c_str()), 0);

    const std::filesystem::path count_log  = bld_dir / "count.log";
    const std::filesystem::path stamp_file = bld_dir / "build/.stamps/cc_0.stamp";
    EXPECT_EQ(std::system(("make -C \"" + bld_dir.string() + "\" -n >/dev/null").c_str()), 0);
    EXPECT_FALSE(std::filesystem::exists(count_log));

    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld_dir.string() + "\" -j4 >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("\"" + (bld_dir / "multi_app").string() + "\"").c_str()), 0);

    const auto count_lines = [&]() {
        std::ifstream ifs(count_log);
        std::string line;
        std::size_t n = 0;
        while (std::getline(ifs, line)) {
            if (!line.empty()) {
                ++n;
            }
        }
        return n;
    };
    EXPECT_EQ(count_lines(), 1U);

    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld_dir.string() + "\" >/dev/null").c_str()), 0);
    EXPECT_EQ(count_lines(), 1U);

    // Deleting a stamped output must regenerate via a single invocation.
    ASSERT_TRUE(std::filesystem::exists(stamp_file));
    std::filesystem::remove(bld_dir / "gen/b.hpp");
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld_dir.string() + "\" -j4 >/dev/null").c_str()), 0);
    EXPECT_TRUE(std::filesystem::exists(bld_dir / "gen/b.hpp"));
    EXPECT_EQ(std::system(("\"" + (bld_dir / "multi_app").string() + "\"").c_str()), 0);
    EXPECT_EQ(count_lines(), 2U);

    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld_dir.string() + "\" >/dev/null").c_str()), 0);
    EXPECT_EQ(count_lines(), 2U);

    // Updating a dependency must re-run the stamped custom command once.
    ws.write_file("src_dir/spec.in", "v2\n");
    std::filesystem::last_write_time(
        stamp_file, std::filesystem::last_write_time(src_dir / "spec.in") - std::chrono::seconds(2));
    EXPECT_EQ(std::system(("CCACHE_DISABLE=1 make -C \"" + bld_dir.string() + "\" -j4 >/dev/null").c_str()), 0);
    EXPECT_EQ(std::system(("\"" + (bld_dir / "multi_app").string() + "\"").c_str()), 0);
    EXPECT_EQ(count_lines(), 3U);

    EXPECT_EQ(std::system(("make -C \"" + bld_dir.string() + "\" clean >/dev/null").c_str()), 0);
    EXPECT_FALSE(std::filesystem::exists(bld_dir / "gen/a.hpp"));
    EXPECT_FALSE(std::filesystem::exists(bld_dir / "gen/b.hpp"));
    EXPECT_FALSE(std::filesystem::exists(bld_dir / "build/.stamps"));
}

} // namespace
