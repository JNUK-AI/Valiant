package ValiantMakefileModel {
    doc /* Phase 3 POSIX.1-2024 Makefile emission model, rules, and formal constraints. */
    private import ValiantAstModel::*;
    private import ValiantProjectModel::*;

    enum def SourceExtensionKind {
        doc /* Source file extensions covered by emitted POSIX.1-2024 object compile rules. */
        enum CExtension;
        enum CppExtension;
        enum AsmLowerExtension;
        enum AsmUpperExtension;
    }

    enum def RuleCategory {
        doc /* Classification of emitted POSIX.1-2024 make rules and special targets. */
        enum PosixSpecialTarget;
        enum ExecutableLink;
        enum StaticArchive;
        enum SharedLibraryLink;
        enum ObjectCompileC;
        enum ObjectCompileCpp;
        enum ObjectCompileAsm;
        enum AllRule;
        enum CleanRule;
        enum PhonyDeclaration;
    }

    item def MakeVariableBinding {
        doc /* Single POSIX.1-2024 make immediate macro assignment binding using :::=. */
        attribute varName : ScalarValues::String;
        attribute assignOp : ScalarValues::String;
        attribute varValue : ScalarValues::String;
    }

    item def TargetVariableGroup {
        doc /* Per-target SOURCES, OBJECTS, and INCLUDES bindings with mapped object paths. */
        attribute targetName : ScalarValues::String;
        item sourcesVar : MakeVariableBinding;
        item objectsVar : MakeVariableBinding;
        item includesVar : MakeVariableBinding;
        attribute mappedObjects : ScalarValues::String[1..*];
    }

    item def MakeRule {
        doc /* Single POSIX.1-2024 make rule with target artefact, prerequisites, and recipes. */
        attribute category : RuleCategory;
        attribute targetArtefact : ScalarValues::String;
        attribute prerequisites : ScalarValues::String[0..*];
        attribute recipeLines : ScalarValues::String[0..*];
        attribute emissionOrder : ScalarValues::Natural;
    }

    item def MakefileDocument {
        doc /* Complete emitted POSIX.1-2024 Makefile structure for a Project model. */
        item posixDirective : MakeRule;
        item ccBinding : MakeVariableBinding;
        item cxxBinding : MakeVariableBinding;
        item asBinding : MakeVariableBinding;
        item arBinding : MakeVariableBinding;
        item cflagsBinding : MakeVariableBinding;
        item cxxflagsBinding : MakeVariableBinding;
        item asflagsBinding : MakeVariableBinding;
        item targetGroups : TargetVariableGroup[0..*];
        item rules : MakeRule[1..*];
    }

    constraint def MakefileDryRunValidityConstraint {
        doc /* VC-13: Emitted Makefile starts with .POSIX: and passes make -n dry-run validation. */
        in attribute dryRunExitCode : ScalarValues::Integer;
        in attribute allPrerequisitesDefined : ScalarValues::Boolean;
        (dryRunExitCode == 0) and allPrerequisitesDefined
    }

    constraint def BuildEquivalenceConstraint {
        doc /* VC-14: Built artefacts match reference CMake build flags and outputs. */
        in attribute flagsMatchReference : ScalarValues::Boolean;
        in attribute runtimeBehaviourEquivalent : ScalarValues::Boolean;
        flagsMatchReference and runtimeBehaviourEquivalent
    }

    constraint def DependencyEmissionOrderConstraint {
        doc /* VC-15: Every linked internal library rule appears before its dependent rule. */
        in attribute libEmissionOrder : ScalarValues::Natural;
        in attribute consumerEmissionOrder : ScalarValues::Natural;
        libEmissionOrder < consumerEmissionOrder
    }

    constraint def RelativePathResolutionConstraint {
        doc /* VC-16: Object paths stay under build/<target>/ and sources resolve from buildDir. */
        in attribute sourceIsRelative : ScalarValues::Boolean;
        in attribute objectUnderBuildDir : ScalarValues::Boolean;
        sourceIsRelative implies objectUnderBuildDir
    }

    constraint def CompileRuleCoverageConstraint {
        doc /* VC-17: Every target source file maps to an emitted POSIX.1-2024 object compile rule. */
        in attribute sourceExtensionSupported : ScalarValues::Boolean;
        in attribute matchedCompileRuleCount : ScalarValues::Natural;
        sourceExtensionSupported implies (matchedCompileRuleCount >= 1)
    }

    part def Phase3MakefileContract {
        doc /* Verification contract grouping all five Phase 3 Makefile constraints. */
        constraint vc13DryRunValid : MakefileDryRunValidityConstraint;
        constraint vc14BuildEquivalence : BuildEquivalenceConstraint;
        constraint vc15DependencyOrder : DependencyEmissionOrderConstraint;
        constraint vc16RelativePaths : RelativePathResolutionConstraint;
        constraint vc17CompileCoverage : CompileRuleCoverageConstraint;
    }

    port def MakefileOutputPort {
        doc /* Output port delivering the emitted POSIX.1-2024 Makefile document. */
        out item makefileDoc : MakefileDocument;
    }

    action def GenerateMakefileAction {
        doc /* Transforms a validated Project model into a POSIX.1-2024 MakefileDocument. */
        in item projectModel : Project;
        in attribute sourceDir : ScalarValues::String;
        in attribute buildDir : ScalarValues::String;
        out item makefileDoc : MakefileDocument;
    }

    action def EmitToolchainHeaderAction {
        doc /* Emits .POSIX: and CC, CXX, AS, AR, CFLAGS, CXXFLAGS, and ASFLAGS macro bindings. */
        out item headerBinding : MakeVariableBinding;
    }

    action def EmitTargetVariablesAction {
        doc /* Emits per-target SOURCES, OBJECTS, and INCLUDES macro bindings using :::=. */
        in item targetModel : Target;
        out item varGroup : TargetVariableGroup;
    }

    action def EmitTargetBuildRulesAction {
        doc /* Emits link and archive rules in DAG order with reverse-topological static links. */
        in item targetModel : Target;
        out item targetRule : MakeRule;
    }

    action def EmitObjectCompileRulesAction {
        doc /* Emits explicit POSIX.1-2024 build/<target>/<path>.o compile rules using $(@D). */
        out item compileRule : MakeRule;
    }

    action def EmitLifecycleRulesAction {
        doc /* Emits all, clean, and .PHONY rules at the end of the Makefile. */
        out item lifecycleRule : MakeRule;
    }

    part def MakefileGenerator {
        doc /* Phase 3 POSIX.1-2024 Makefile generator component. */
        port modelIn : ~ProjectModelOutputPort;
        port makefileOut : MakefileOutputPort;
        port diagOut : DiagnosticOutputPort;

        action generateMakefile : GenerateMakefileAction;
        action emitHeader : EmitToolchainHeaderAction;
        action emitTargetVars : EmitTargetVariablesAction;
        action emitTargetRules : EmitTargetBuildRulesAction;
        action emitCompileRules : EmitObjectCompileRulesAction;
        action emitLifecycleRules : EmitLifecycleRulesAction;

        part contract : Phase3MakefileContract;
    }
}
