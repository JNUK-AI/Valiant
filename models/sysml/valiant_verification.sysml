package ValiantVerification {
    doc /* Machine-readable verification traces linking REQ-VL-001 through REQ-VL-026 to artefacts. */
    private import VanguardNormative::*;

    verification def VerifyVC01ParsingCompleteness {
        doc /* Traces parsing completeness for grammar-conforming inputs. */
        @VerificationTrace {
            requirementId = "REQ-VL-001";
            proofScope = "REQ-VL-001: Grammar-conforming inputs terminate in AcceptEof without parser fault.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-001.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC02LocationPreservation {
        doc /* Traces source location tracking across all parsed AST nodes. */
        @VerificationTrace {
            requirementId = "REQ-VL-002";
            proofScope = "REQ-VL-002: Every AST node keeps one-based line and column and bounded offset.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/ast/ast.hpp, include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-002.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC03ArgumentClassification {
        doc /* Traces mutually exclusive argument variant classification. */
        @VerificationTrace {
            requirementId = "REQ-VL-003";
            proofScope = "REQ-VL-003: Each parsed argument populates exactly one variant alternative.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/ast/ast.hpp, include/valiant/ast/visitor.hpp";
            smtProof = "verification/smt/REQ-VL-003.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC04EscapeProcessing {
        doc /* Traces escape sequence decoding and rejection of invalid escapes. */
        @VerificationTrace {
            requirementId = "REQ-VL-004";
            proofScope = "REQ-VL-004: Known escapes decode deterministically and invalid alphanumeric escapes fail.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-004.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC05VariableRefPreservation {
        doc /* Traces verbatim preservation of normal, environment, and cache variable references. */
        @VerificationTrace {
            requirementId = "REQ-VL-005";
            proofScope = "REQ-VL-005: Unescaped variable references remain textually intact after parsing.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-005.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC06BracketMatching {
        doc /* Traces equality of opening and closing equals counts in bracket arguments. */
        @VerificationTrace {
            requirementId = "REQ-VL-006";
            proofScope = "REQ-VL-006: Opening and closing bracket delimiters contain equal counts of equals signs.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/parser/parser.hpp";
            smtProof = "verification/smt/REQ-VL-006.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC07AstRoundTrip {
        doc /* Traces AST serialisation and reparse equivalence. */
        @VerificationTrace {
            requirementId = "REQ-VL-007";
            proofScope = "REQ-VL-007: Reparsing a serialised AST produces a structurally equivalent File node.";
            subsystem = "Parser";
            status = "verified";
            targetPhase = "Phase 1";
            component = "include/valiant/ast/serializer.hpp";
            smtProof = "verification/smt/REQ-VL-007.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase1_parser.cpp";
            testCategories = "unit,coverage,fuzz";
            testTargets = "unit_phase1_parser,coverage_cpp,fuzz_and_sanitisers";
        }
    }

    verification def VerifyVC08TargetUniqueness {
        doc /* Traces duplicate target name detection in the project model registry. */
        @VerificationTrace {
            requirementId = "REQ-VL-008";
            proofScope = "REQ-VL-008: Registered target names stay unique, non-reserved, and syntactically safe.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp, include/valiant/model/project_types.hpp, include/valiant/model/target_handlers.hpp";
            smtProof = "verification/smt/REQ-VL-008.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC09ReferenceIntegrity {
        doc /* Traces target reference validation in link and include commands. */
        @VerificationTrace {
            requirementId = "REQ-VL-009";
            proofScope = "REQ-VL-009: Target property commands reference an already registered target.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_types.hpp, include/valiant/model/target_handlers.hpp";
            smtProof = "verification/smt/REQ-VL-009.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC10SourceExistence {
        doc /* Traces source file existence validation relative to project root. */
        @VerificationTrace {
            requirementId = "REQ-VL-010";
            proofScope = "REQ-VL-010: Every declared source path exists on disk or is marked generated.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp, include/valiant/model/project_types.hpp";
            smtProof = "verification/smt/REQ-VL-010.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC11DependencyAcyclicity {
        doc /* Traces cycle detection across the target dependency graph. */
        @VerificationTrace {
            requirementId = "REQ-VL-011";
            proofScope = "REQ-VL-011: Every internal dependency edge obeys strict topological rank order.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/host_handlers.hpp, include/valiant/model/project_types.hpp";
            smtProof = "verification/smt/REQ-VL-011.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC12CommandCoverage {
        doc /* Traces complete dispatch or rejection of every AST command. */
        @VerificationTrace {
            requirementId = "REQ-VL-012";
            proofScope = "REQ-VL-012: Each AST command is either supported or explicitly rejected.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/host_handlers.hpp, include/valiant/model/project_model.hpp, include/valiant/model/project_types.hpp, include/valiant/model/target_handlers.hpp";
            smtProof = "verification/smt/REQ-VL-012.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC13MakefileValidity {
        doc /* Traces POSIX.1-2024 make -n dry-run validation of emitted Makefiles. */
        @VerificationTrace {
            requirementId = "REQ-VL-013";
            proofScope = "REQ-VL-013: Emitted Makefile starts with .POSIX: and passes make -n dry-run validation.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp, include/valiant/codegen/makefile_paths.hpp";
            smtProof = "verification/smt/REQ-VL-013.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC14BuildEquivalence {
        doc /* Traces build output equivalence between Valiant and CMake builds. */
        @VerificationTrace {
            requirementId = "REQ-VL-014";
            proofScope = "REQ-VL-014: Built artefacts match reference CMake build flags and outputs.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp, include/valiant/codegen/makefile_paths.hpp";
            smtProof = "verification/smt/REQ-VL-014.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC15DependencyOrdering {
        doc /* Traces topological emission order of internal library rules. */
        @VerificationTrace {
            requirementId = "REQ-VL-015";
            proofScope = "REQ-VL-015: Every linked internal library rule appears before its dependent rule.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-015.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC16PathCorrectness {
        doc /* Traces relative path resolution for sources and build objects. */
        @VerificationTrace {
            requirementId = "REQ-VL-016";
            proofScope = "REQ-VL-016: Contained artefacts and distinct object paths stay under buildDir.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp, include/valiant/codegen/makefile_paths.hpp";
            smtProof = "verification/smt/REQ-VL-016.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC17CompileRuleCompleteness {
        doc /* Traces coverage of all supported source extensions by explicit POSIX.1-2024 compile rules. */
        @VerificationTrace {
            requirementId = "REQ-VL-017";
            proofScope = "REQ-VL-017: Every target source file maps to an emitted POSIX.1-2024 object compile rule.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp, include/valiant/codegen/makefile_paths.hpp";
            smtProof = "verification/smt/REQ-VL-017.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC18VariableAndListEvaluation {
        doc /* Traces lexical variable scope lookup, list operations, path components, and argument expansion. */
        @VerificationTrace {
            requirementId = "REQ-VL-018";
            proofScope = "REQ-VL-018: Variable lookup resolves the innermost active lexical binding.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/script_evaluator.hpp, include/valiant/model/script_expressions.hpp";
            smtProof = "verification/smt/REQ-VL-018.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC19ControlFlowAndIncludes {
        doc /* Traces bounded nesting for include scripts and scoped function calls. */
        @VerificationTrace {
            requirementId = "REQ-VL-019";
            proofScope = "REQ-VL-019: Include and function call depths stay within configured limits.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp, include/valiant/model/script_evaluator.hpp, include/valiant/model/script_expressions.hpp";
            smtProof = "verification/smt/REQ-VL-019.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC20HostDiscoveryAndConfig {
        doc /* Traces fail-closed package discovery, program lookup, template configuration, and subprocess execution. */
        @VerificationTrace {
            requirementId = "REQ-VL-020";
            proofScope = "REQ-VL-020: Missing required packages or programs fail immediately with diagnostics.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/host_discovery.hpp";
            smtProof = "verification/smt/REQ-VL-020.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC21CustomBuildRulesModel {
        doc /* Traces uniqueness of custom command outputs and custom targets in the project model. */
        @VerificationTrace {
            requirementId = "REQ-VL-021";
            proofScope = "REQ-VL-021: Custom outputs and custom targets have unique names across the project.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/host_handlers.hpp, include/valiant/model/project_model.hpp, include/valiant/model/project_types.hpp";
            smtProof = "verification/smt/REQ-VL-021.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC22CustomRuleEmission {
        doc /* Traces POSIX.1-2024 emission and safe shell quoting for custom rules and target compile options. */
        @VerificationTrace {
            requirementId = "REQ-VL-022";
            proofScope = "REQ-VL-022: Custom rules emit quoted POSIX.1-2024 recipes and run multi-output commands once.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp, include/valiant/codegen/makefile_paths.hpp";
            smtProof = "verification/smt/REQ-VL-022.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC23TestTargetEmission {
        doc /* Traces emission of the phony sequential POSIX.1-2024 test target. */
        @VerificationTrace {
            requirementId = "REQ-VL-023";
            proofScope = "REQ-VL-023: Enabled testing with registered tests emits a phony sequential test rule.";
            subsystem = "MakefileGenerator";
            status = "verified";
            targetPhase = "Phase 3";
            component = "include/valiant/codegen/makefile_generator.hpp";
            smtProof = "verification/smt/REQ-VL-023.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase3_makefile.cpp";
            testCategories = "unit,integration,system,coverage";
            testTargets = "unit_phase3_makefile,integration_pipeline,system_bootstrap,coverage_cpp";
        }
    }

    verification def VerifyVC24TargetOptionsAndTestsModel {
        doc /* Traces target compile options, imported library targets, language standards, and test specifications. */
        @VerificationTrace {
            requirementId = "REQ-VL-024";
            proofScope = "REQ-VL-024: Test names stay unique and imported links resolve in the registry.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/host_handlers.hpp, include/valiant/model/project_types.hpp, include/valiant/model/target_handlers.hpp";
            smtProof = "verification/smt/REQ-VL-024.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC25StringAndMathEvaluation {
        doc /* Traces fail-closed evaluation of string commands, integer math expressions, and script mode. */
        @VerificationTrace {
            requirementId = "REQ-VL-025";
            proofScope = "REQ-VL-025: Arithmetic overflow, division by zero, and invalid string or script inputs fail closed.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp, include/valiant/model/script_evaluator.hpp, include/valiant/model/script_expressions.hpp, include/valiant/model/target_handlers.hpp";
            smtProof = "verification/smt/REQ-VL-025.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }

    verification def VerifyVC26SubdirectoryAndSourceProperties {
        doc /* Traces bounded subdirectory evaluation, options, compile features, and source file properties. */
        @VerificationTrace {
            requirementId = "REQ-VL-026";
            proofScope = "REQ-VL-026: Subdirectory nesting stays bounded and source compile options map to valid sources.";
            subsystem = "ProjectModel";
            status = "verified";
            targetPhase = "Phase 2";
            component = "include/valiant/model/project_model.hpp, include/valiant/model/project_types.hpp, include/valiant/model/target_handlers.hpp";
            smtProof = "verification/smt/REQ-VL-026.py";
            bmcProof = "";
            tlaModel = "verification/tla/ValiantPipeline.tla";
            runtimeTest = "tests/host/test_phase2_model.cpp";
            testCategories = "unit,coverage,resilience";
            testTargets = "unit_phase2_model,coverage_cpp,resilience_faults";
        }
    }
}
