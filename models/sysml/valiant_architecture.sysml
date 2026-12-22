package ValiantSystemArchitecture {
    doc /* End-to-end Valiant architecture, module DAG specification, and requirement satisfaction. */
    private import ValiantAstModel::*;
    private import ValiantProjectModel::*;
    private import ValiantMakefileModel::*;
    private import ValiantRequirements::*;

    part def ModuleDagSpec {
        doc /* Allowed C++23 header dependency edges across Valiant modules. */
        attribute astDeps : String = "";
        attribute parserDeps : String = "ast";
        attribute modelDeps : String = "ast,parser";
        attribute codegenDeps : String = "ast,model";
        attribute cliDeps : String = "ast,parser,model,codegen";
    }

    part def CliFrontend {
        doc /* Thin CLI wrapper invoking pipeline phases plus -E and -P modes. */
        port textOut : ~CmakeTextInputPort;
        port makefileIn : ~MakefileOutputPort;
        port diagIn : ~DiagnosticOutputPort;
    }

    action def RunValiantEndToEndPipeline {
        doc /* Executes parsing, project model construction, and POSIX.1-2024 Makefile emission in order. */
    }

    state def EndToEndPipelineState {
        doc /* Fail-closed execution progression of the three-phase Valiant builder pipeline. */
        state Init;
        state Phase1Parsing;
        state Phase2Modelling;
        state Phase3Generating;
        state Succeeded;
        state Failed;
    }

    part def ValiantBuilderSystem {
        doc /* Top-level Valiant builder system assembling all three verification phases. */
        part parser : ValiantParser;
        part modelBuilder : ProjectModelBuilder;
        part makefileGenerator : MakefileGenerator;
        part cli : CliFrontend;
        part moduleDag : ModuleDagSpec;
        action pipeline : RunValiantEndToEndPipeline;
        state pipelineMode : EndToEndPipelineState;
    }

    part valiantSystem : ValiantBuilderSystem;

    assert satisfy requirement VC1_ParsingCompleteness by valiantSystem.parser;
    assert satisfy requirement VC2_LocationPreservation by valiantSystem.parser;
    assert satisfy requirement VC3_ArgumentClassification by valiantSystem.parser;
    assert satisfy requirement VC4_EscapeProcessing by valiantSystem.parser;
    assert satisfy requirement VC5_VariableRefPreservation by valiantSystem.parser;
    assert satisfy requirement VC6_BracketMatching by valiantSystem.parser;
    assert satisfy requirement VC7_AstRoundTrip by valiantSystem.parser;

    assert satisfy requirement VC8_TargetUniqueness by valiantSystem.modelBuilder;
    assert satisfy requirement VC9_ReferenceIntegrity by valiantSystem.modelBuilder;
    assert satisfy requirement VC10_SourceExistence by valiantSystem.modelBuilder;
    assert satisfy requirement VC11_DependencyAcyclicity by valiantSystem.modelBuilder;
    assert satisfy requirement VC12_CommandCoverage by valiantSystem.modelBuilder;

    assert satisfy requirement VC13_MakefileValidity by valiantSystem.makefileGenerator;
    assert satisfy requirement VC14_BuildEquivalence by valiantSystem.makefileGenerator;
    assert satisfy requirement VC15_DependencyOrdering by valiantSystem.makefileGenerator;
    assert satisfy requirement VC16_PathCorrectness by valiantSystem.makefileGenerator;
    assert satisfy requirement VC17_CompileRuleCompleteness by valiantSystem.makefileGenerator;

    assert satisfy requirement VC18_VariableAndListEvaluation by valiantSystem.modelBuilder;
    assert satisfy requirement VC19_ControlFlowAndIncludes by valiantSystem.modelBuilder;
    assert satisfy requirement VC20_HostDiscoveryAndConfig by valiantSystem.modelBuilder;
    assert satisfy requirement VC21_CustomBuildRulesModel by valiantSystem.modelBuilder;
    assert satisfy requirement VC22_CustomRuleEmission by valiantSystem.makefileGenerator;
    assert satisfy requirement VC23_TestTargetEmission by valiantSystem.makefileGenerator;
    assert satisfy requirement VC24_TargetOptionsAndTestsModel by valiantSystem.modelBuilder;
    assert satisfy requirement VC25_StringAndMathEvaluation by valiantSystem.modelBuilder;
    assert satisfy requirement VC26_SubdirectoryAndSourceProperties by valiantSystem.modelBuilder;
}
