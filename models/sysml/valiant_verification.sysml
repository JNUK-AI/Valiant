package ValiantVerification {
    doc /* Machine-readable verification traces linking REQ-VL-001 through REQ-VL-017 to artifacts. */
    private import VanguardNormative::*;

    verification def VerifyVC01ParsingCompleteness {
        doc /* Traces parsing completeness for grammar-conforming inputs. */
        @VerificationTrace {
            requirementId = "REQ-VL-001";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-001.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC02LocationPreservation {
        doc /* Traces source location tracking across all parsed AST nodes. */
        @VerificationTrace {
            requirementId = "REQ-VL-002";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/ast/ast.hpp, include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-002.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC03ArgumentClassification {
        doc /* Traces mutually exclusive argument variant classification. */
        @VerificationTrace {
            requirementId = "REQ-VL-003";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/ast/ast.hpp, include/valiant/ast/visitor.hpp";
            smtProof = "verification/smt/REQ-VL-003.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC04EscapeProcessing {
        doc /* Traces escape sequence decoding and rejection of invalid escapes. */
        @VerificationTrace {
            requirementId = "REQ-VL-004";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-004.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC05VariableRefPreservation {
        doc /* Traces verbatim preservation of normal, environment, and cache variable references. */
        @VerificationTrace {
            requirementId = "REQ-VL-005";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-005.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC06BracketMatching {
        doc /* Traces equality of opening and closing equals counts in bracket arguments. */
        @VerificationTrace {
            requirementId = "REQ-VL-006";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-006.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC07AstRoundTrip {
        doc /* Traces AST serialization and reparse equivalence. */
        @VerificationTrace {
            requirementId = "REQ-VL-007";
            subsystem = "Parser";
            status = "planned";
            targetPhase = "Phase 1";
            component = "include/valiant/ast/serializer.hpp";
            smtProof = "verification/smt/REQ-VL-007.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
        }
    }

    verification def VerifyVC08TargetUniqueness {
        doc /* Traces duplicate target name detection in the project model registry. */
        @VerificationTrace {
            requirementId = "REQ-VL-008";
            subsystem = "ProjectModel";
            status = "planned";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp";
            smtProof = "verification/smt/REQ-VL-008.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
        }
    }

    verification def VerifyVC09ReferenceIntegrity {
        doc /* Traces target reference validation in link and include commands. */
        @VerificationTrace {
            requirementId = "REQ-VL-009";
            subsystem = "ProjectModel";
            status = "planned";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp";
            smtProof = "verification/smt/REQ-VL-009.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
        }
    }

    verification def VerifyVC10SourceExistence {
        doc /* Traces source file existence validation relative to project root. */
        @VerificationTrace {
            requirementId = "REQ-VL-010";
            subsystem = "ProjectModel";
            status = "planned";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp";
            smtProof = "verification/smt/REQ-VL-010.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
        }
    }

    verification def VerifyVC11DependencyAcyclicity {
        doc /* Traces cycle detection across the target dependency graph. */
        @VerificationTrace {
            requirementId = "REQ-VL-011";
            subsystem = "ProjectModel";
            status = "planned";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp";
            smtProof = "verification/smt/REQ-VL-011.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
        }
    }

    verification def VerifyVC12CommandCoverage {
        doc /* Traces complete dispatch or rejection of every AST command. */
        @VerificationTrace {
            requirementId = "REQ-VL-012";
            subsystem = "ProjectModel";
            status = "planned";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp";
            smtProof = "verification/smt/REQ-VL-012.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
        }
    }

    verification def VerifyVC13MakefileValidity {
        doc /* Traces POSIX.1-2024 make -n dry-run validation of emitted Makefiles. */
        @VerificationTrace {
            requirementId = "REQ-VL-013";
            subsystem = "MakefileGenerator";
            status = "planned";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-013.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
        }
    }

    verification def VerifyVC14BuildEquivalence {
        doc /* Traces build output equivalence between Valiant and CMake builds. */
        @VerificationTrace {
            requirementId = "REQ-VL-014";
            subsystem = "MakefileGenerator";
            status = "planned";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-014.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
        }
    }

    verification def VerifyVC15DependencyOrdering {
        doc /* Traces topological emission order of internal library rules. */
        @VerificationTrace {
            requirementId = "REQ-VL-015";
            subsystem = "MakefileGenerator";
            status = "planned";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-015.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
        }
    }

    verification def VerifyVC16PathCorrectness {
        doc /* Traces relative path resolution for sources and build objects. */
        @VerificationTrace {
            requirementId = "REQ-VL-016";
            subsystem = "MakefileGenerator";
            status = "planned";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-016.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
        }
    }

    verification def VerifyVC17CompileRuleCompleteness {
        doc /* Traces coverage of all supported source extensions by explicit POSIX.1-2024 compile rules. */
        @VerificationTrace {
            requirementId = "REQ-VL-017";
            subsystem = "MakefileGenerator";
            status = "planned";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-017.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
        }
    }
}
