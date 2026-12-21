package ValiantRequirements {
    doc /* Normative requirements REQ-VL-001 through REQ-VL-017 mapping to VC-1 through VC-17. */
    private import VanguardNormative::*;

    requirement def <'REQ-VL-001'> VC1_ParsingCompleteness {
        doc /* Valiant shall parse every grammar-conforming CMakeLists file into an AST without throwing an exception. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Grammar";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-002'> VC2_LocationPreservation {
        doc /* Valiant shall record exact line, column, offset, and file span metadata on every AST node. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Source Locations";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-003'> VC3_ArgumentClassification {
        doc /* Valiant shall classify each parsed command argument as exactly one of quoted, unquoted, or bracket. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Command Arguments";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-004'> VC4_EscapeProcessing {
        doc /* Valiant shall decode tab, carriage return, newline, semicolon, and non-alphanumeric escape sequences deterministically. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Escape Sequences";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-005'> VC5_VariableRefPreservation {
        doc /* Valiant shall preserve unescaped normal, environment, and cache variable references verbatim in parsed text. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Variable References";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-006'> VC6_BracketMatching {
        doc /* Valiant shall match opening and closing equals counts for every parsed bracket argument. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Bracket Argument";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-007'> VC7_AstRoundTrip {
        doc /* Valiant shall serialize every AST back into CMake text that reparses to an equivalent AST. */
        @NormativeRef {
            'standard' = "CMake Language Manual";
            volume = "1";
            clause = "cmake-language(7) Lexical Equivalence";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-language.7.html";
        }
    }

    requirement def <'REQ-VL-008'> VC8_TargetUniqueness {
        doc /* Valiant shall reject duplicate target names within the same project model with source location diagnostics. */
        @NormativeRef {
            'standard' = "CMake Command Reference";
            volume = "1";
            clause = "cmake-commands(7) Target Names";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-commands.7.html";
        }
    }

    requirement def <'REQ-VL-009'> VC9_ReferenceIntegrity {
        doc /* Valiant shall verify that target link and include commands reference an existing target in the registry. */
        @NormativeRef {
            'standard' = "CMake Command Reference";
            volume = "1";
            clause = "cmake-commands(7) Target Properties";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-commands.7.html";
        }
    }

    requirement def <'REQ-VL-010'> VC10_SourceExistence {
        doc /* Valiant shall verify that every source file listed in a target exists or is generated. */
        @NormativeRef {
            'standard' = "POSIX.1-2024";
            volume = "1";
            clause = "Path Resolution";
            normType = "shall";
            uri = "https://pubs.opengroup.org/onlinepubs/9799919799/";
        }
    }

    requirement def <'REQ-VL-011'> VC11_DependencyAcyclicity {
        doc /* Valiant shall reject any cycle in the target dependency graph with a formatted cycle diagnostic. */
        @NormativeRef {
            'standard' = "CMake Buildsystem Manual";
            volume = "1";
            clause = "cmake-buildsystem(7) Target Graph DAG";
            normType = "shall";
            uri = "https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html";
        }
    }

    requirement def <'REQ-VL-012'> VC12_CommandCoverage {
        doc /* Valiant shall interpret every supported v1 command and reject unsupported commands with source location diagnostics. */
        @NormativeRef {
            'standard' = "Valiant Specification";
            volume = "4";
            clause = "Section 4.3 Supported Commands";
            normType = "shall";
            uri = "docs/SPECIFICATION.md";
        }
    }

    requirement def <'REQ-VL-013'> VC13_MakefileValidity {
        doc /* Valiant shall emit POSIX.1-2024 Makefiles with a leading .POSIX: target that pass make -n validation. */
        @NormativeRef {
            'standard' = "POSIX.1-2024";
            volume = "Shell and Utilities";
            clause = "make Special Targets and Target Rules";
            normType = "shall";
            uri = "https://pubs.opengroup.org/onlinepubs/9799919799/utilities/make.html";
        }
    }

    requirement def <'REQ-VL-014'> VC14_BuildEquivalence {
        doc /* Valiant shall emit POSIX.1-2024 Makefiles whose built binaries match the equivalent CMake-generated build output. */
        @NormativeRef {
            'standard' = "POSIX.1-2024";
            volume = "Shell and Utilities";
            clause = "make Target Rule Execution";
            normType = "shall";
            uri = "https://pubs.opengroup.org/onlinepubs/9799919799/utilities/make.html";
        }
    }

    requirement def <'REQ-VL-015'> VC15_DependencyOrdering {
        doc /* Valiant shall emit every internal link dependency rule before all rules that depend on it. */
        @NormativeRef {
            'standard' = "POSIX.1-2024";
            volume = "Shell and Utilities";
            clause = "make Prerequisite Ordering";
            normType = "shall";
            uri = "https://pubs.opengroup.org/onlinepubs/9799919799/utilities/make.html";
        }
    }

    requirement def <'REQ-VL-016'> VC16_PathCorrectness {
        doc /* Valiant shall resolve source and object paths relative to the emitted Makefile location. */
        @NormativeRef {
            'standard' = "POSIX.1-2024";
            volume = "Base Definitions";
            clause = "Pathname Resolution";
            normType = "shall";
            uri = "https://pubs.opengroup.org/onlinepubs/9799919799/";
        }
    }

    requirement def <'REQ-VL-017'> VC17_CompileRuleCompleteness {
        doc /* Valiant shall emit an explicit POSIX.1-2024 object compile rule for every supported target source file. */
        @NormativeRef {
            'standard' = "POSIX.1-2024";
            volume = "Shell and Utilities";
            clause = "make Explicit Compile Rules";
            normType = "shall";
            uri = "https://pubs.opengroup.org/onlinepubs/9799919799/utilities/make.html";
        }
    }
}
