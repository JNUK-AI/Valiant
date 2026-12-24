package ValiantProjectModel {
    doc /* Phase 2 project model, target registry, dependency graph, and constraints. */
    private import ValiantAstModel::*;

    enum def TargetType {
        doc /* Supported build target types. */
        enum Executable;
        enum StaticLibrary;
        enum SharedLibrary;
    }

    enum def VisibilityScope {
        doc /* Dependency propagation scope for target property commands. */
        enum PrivateScope;
        enum PublicScope;
    }

    enum def SupportedCommand {
        doc /* Exact set of CMake commands interpreted by Valiant. */
        enum CmakeMinimumRequired;
        enum ProjectDecl;
        enum AddExecutable;
        enum AddLibrary;
        enum TargetLinkLibraries;
        enum TargetIncludeDirectories;
        enum TargetCompileOptions;
        enum SetVar;
        enum ListOp;
        enum GetFilenameComponent;
        enum FunctionDef;
        enum ForeachLoop;
        enum IfBranch;
        enum CmakeParseArguments;
        enum IncludeScript;
        enum AddCustomCommand;
        enum AddCustomTarget;
        enum FindPackage;
        enum FindProgram;
        enum ConfigureFile;
        enum ExecuteProcess;
        enum FileOp;
        enum EnableTesting;
        enum AddTest;
        enum StringOp;
        enum MathExpr;
        enum MessageLog;
        enum AddSubdirectory;
        enum OptionDecl;
        enum TargetCompileFeatures;
        enum SetSourceFilesProperties;
    }

    enum def EnabledLanguage {
        doc /* Programming languages supported in Valiant. */
        enum LangC;
        enum LangCXX;
        enum LangASM;
    }

    item def TargetDependencyEdge {
        doc /* Directed link dependency edge from a dependent target to a library target. */
        attribute dependentTarget : ScalarValues::String;
        attribute dependencyTarget : ScalarValues::String;
        attribute visibility : VisibilityScope;
    }

    item def VariableBinding {
        doc /* Single lexical variable name and value binding in script scope. */
        attribute varName : ScalarValues::String;
        attribute varValue : ScalarValues::String;
    }

    item def FunctionDefinition {
        doc /* Stored user-defined CMake function with parameter names and command body. */
        attribute name : ScalarValues::String;
        attribute params : ScalarValues::String[0..*];
        item body : Command[0..*];
    }

    item def CustomCommand {
        doc /* Custom build command producing one or more output artefacts. */
        attribute outputs : ScalarValues::String[1..*];
        attribute depends : ScalarValues::String[0..*];
        attribute note : ScalarValues::String;
        attribute workingDirectory : ScalarValues::String;
        attribute loc : SourceLocation;
    }

    item def CustomTarget {
        doc /* Named phony custom target executing commands or driving dependencies. */
        attribute name : ScalarValues::String;
        attribute includeInAll : ScalarValues::Boolean;
        attribute depends : ScalarValues::String[0..*];
        attribute note : ScalarValues::String;
        attribute workingDirectory : ScalarValues::String;
        attribute loc : SourceLocation;
    }

    item def ImportedTarget {
        doc /* External imported library target discovered on the host system. */
        attribute name : ScalarValues::String;
        attribute links : ScalarValues::String[0..*];
        attribute include_dirs : ScalarValues::String[0..*];
    }

    item def TestSpec {
        doc /* Registered test entry executed by the POSIX.1-2024 test target. */
        attribute name : ScalarValues::String;
        attribute commandTokens : ScalarValues::String[1..*];
        attribute workingDirectory : ScalarValues::String;
        attribute loc : SourceLocation;
    }

    item def Target {
        doc /* Single executable or library build target in the project model. */
        attribute name : ScalarValues::String;
        attribute targetType : TargetType;
        attribute sources : ScalarValues::String[1..*];
        attribute header_deps : ScalarValues::String[0..*];
        attribute include_dirs : ScalarValues::String[0..*];
        attribute public_include_dirs : ScalarValues::String[0..*];
        attribute compile_options : ScalarValues::String[0..*];
        attribute public_compile_options : ScalarValues::String[0..*];
        attribute links : ScalarValues::String[0..*];
        attribute public_links : ScalarValues::String[0..*];
        attribute link_dirs : ScalarValues::String[0..*];
        attribute topoOrder : ScalarValues::Natural;
        attribute loc : SourceLocation;
    }

    item def Project {
        doc /* Complete in-memory build model constructed from a parsed File AST. */
        attribute name : ScalarValues::String;
        attribute minimumRequiredVersion : ScalarValues::String;
        attribute version : ScalarValues::String;
        attribute cxxStd : ScalarValues::String;
        attribute cxxExtensions : ScalarValues::Boolean;
        attribute cStd : ScalarValues::String;
        attribute testingEnabled : ScalarValues::Boolean;
        attribute languages : EnabledLanguage[0..*];
        item targets : Target[0..*];
        item customCommands : CustomCommand[0..*];
        item customTargets : CustomTarget[0..*];
        item importedTargets : ImportedTarget[0..*];
        item tests : TestSpec[0..*];
        item dependencyEdges : TargetDependencyEdge[0..*];
        attribute sourceCompileOptions : ScalarValues::String[0..*];
        attribute loc : SourceLocation;
    }

    constraint def TargetNameUniquenessConstraint {
        doc /* VC-8: Registered target names stay unique, non-reserved, and syntactically safe. */
        in attribute targetNameCount : ScalarValues::Natural;
        in attribute uniqueTargetNameCount : ScalarValues::Natural;
        in attribute allNamesSafeAndUnreserved : ScalarValues::Boolean;
        (targetNameCount == uniqueTargetNameCount) and allNamesSafeAndUnreserved
    }

    constraint def TargetReferenceIntegrityConstraint {
        doc /* VC-9: Target property commands reference an already registered target. */
        in attribute targetExistsInRegistry : ScalarValues::Boolean;
        in attribute commandAccepted : ScalarValues::Boolean;
        commandAccepted implies targetExistsInRegistry
    }

    constraint def SourceExistenceConstraint {
        doc /* VC-10: Every declared source path exists on disk or is marked generated. */
        in attribute existsOnDisk : ScalarValues::Boolean;
        in attribute isGenerated : ScalarValues::Boolean;
        in attribute targetAccepted : ScalarValues::Boolean;
        targetAccepted implies (existsOnDisk or isGenerated)
    }

    constraint def DependencyAcyclicityConstraint {
        doc /* VC-11: Every internal dependency edge obeys strict topological rank order. */
        in attribute dependentOrder : ScalarValues::Natural;
        in attribute dependencyOrder : ScalarValues::Natural;
        dependentOrder > dependencyOrder
    }

    constraint def CommandCoverageConstraint {
        doc /* VC-12: Each AST command is either supported or explicitly rejected. */
        in attribute isSupportedCommand : ScalarValues::Boolean;
        in attribute isExplicitlyRejected : ScalarValues::Boolean;
        isSupportedCommand xor isExplicitlyRejected
    }

    constraint def VariableListEvaluationConstraint {
        doc /* VC-18: Variable lookup resolves the innermost active lexical binding. */
        in attribute hasInnerBinding : ScalarValues::Boolean;
        in attribute resolvedFromInner : ScalarValues::Boolean;
        hasInnerBinding implies resolvedFromInner
    }

    constraint def ControlFlowBoundingConstraint {
        doc /* VC-19: Include and function call depths stay within configured limits. */
        in attribute includeDepth : ScalarValues::Natural;
        in attribute maxIncludeDepth : ScalarValues::Natural;
        in attribute callDepth : ScalarValues::Natural;
        in attribute maxCallDepth : ScalarValues::Natural;
        (includeDepth <= maxIncludeDepth) and (callDepth <= maxCallDepth)
    }

    constraint def HostDiscoveryFailClosedConstraint {
        doc /* VC-20: Missing required packages or programs fail immediately with diagnostics. */
        in attribute isRequired : ScalarValues::Boolean;
        in attribute isFound : ScalarValues::Boolean;
        in attribute accepted : ScalarValues::Boolean;
        accepted implies (not isRequired or isFound)
    }

    constraint def CustomBuildRuleIntegrityConstraint {
        doc /* VC-21: Custom outputs and custom targets have unique names across the project. */
        in attribute outputCount : ScalarValues::Natural;
        in attribute uniqueOutputCount : ScalarValues::Natural;
        in attribute hasTargetCollision : ScalarValues::Boolean;
        (outputCount == uniqueOutputCount) and not hasTargetCollision
    }

    constraint def TargetOptionsAndTestRegistryConstraint {
        doc /* VC-24: Test names stay unique and imported links resolve in the registry. */
        in attribute testCount : ScalarValues::Natural;
        in attribute uniqueTestCount : ScalarValues::Natural;
        in attribute importedLinkResolved : ScalarValues::Boolean;
        (testCount == uniqueTestCount) and importedLinkResolved
    }

    constraint def StringMathScriptConstraint {
        doc /* VC-25: Arithmetic overflow, division by zero, and invalid string or script inputs fail closed. */
        in attribute divisorIsZero : ScalarValues::Boolean;
        in attribute withinInt64Bounds : ScalarValues::Boolean;
        in attribute validOperation : ScalarValues::Boolean;
        in attribute accepted : ScalarValues::Boolean;
        accepted implies (validOperation and not divisorIsZero and withinInt64Bounds)
    }

    constraint def SubdirectorySourcePropConstraint {
        doc /* VC-26: Subdirectory nesting stays bounded and source compile options map to valid sources. */
        in attribute subdirDepth : ScalarValues::Natural;
        in attribute maxSubdirDepth : ScalarValues::Natural;
        in attribute headerDepsTracked : ScalarValues::Boolean;
        (subdirDepth <= maxSubdirDepth) and headerDepsTracked
    }

    part def Phase2ModelContract {
        doc /* Verification contract grouping all twelve Phase 2 project model constraints. */
        constraint vc8UniqueTargets : TargetNameUniquenessConstraint;
        constraint vc9RefIntegrity : TargetReferenceIntegrityConstraint;
        constraint vc10SourceExists : SourceExistenceConstraint;
        constraint vc11AcyclicGraph : DependencyAcyclicityConstraint;
        constraint vc12CommandCoverage : CommandCoverageConstraint;
        constraint vc18VariableEval : VariableListEvaluationConstraint;
        constraint vc19BoundedFlow : ControlFlowBoundingConstraint;
        constraint vc20HostDiscovery : HostDiscoveryFailClosedConstraint;
        constraint vc21CustomRules : CustomBuildRuleIntegrityConstraint;
        constraint vc24OptionsTests : TargetOptionsAndTestRegistryConstraint;
        constraint vc25StringMath : StringMathScriptConstraint;
        constraint vc26SubdirProps : SubdirectorySourcePropConstraint;
    }

    port def ProjectModelOutputPort {
        doc /* Output port delivering a validated Project model to Phase 3. */
        out item projectModel : Project;
    }

    action def BuildProjectModelAction {
        doc /* Interprets a File AST into a validated Project model. */
        in item astFile : File;
        out item projectModel : Project;
    }

    action def HandleMinimumRequiredAction {
        doc /* Records the minimum required CMake version from cmake_minimum_required. */
        in item commandNode : Command;
    }

    action def HandleProjectAction {
        doc /* Sets project name, version, and enabled languages from project. */
        in item commandNode : Command;
    }

    action def HandleAddExecutableAction {
        doc /* Registers an executable Target from add_executable. */
        in item commandNode : Command;
    }

    action def HandleAddLibraryAction {
        doc /* Registers a static or shared library Target from add_library. */
        in item commandNode : Command;
    }

    action def HandleTargetLinkLibrariesAction {
        doc /* Adds link dependencies and DAG edges from target_link_libraries. */
        in item commandNode : Command;
    }

    action def HandleTargetIncludeDirectoriesAction {
        doc /* Adds include directories from target_include_directories. */
        in item commandNode : Command;
    }

    action def ValidateTargetRegistryAction {
        doc /* Checks target uniqueness and target reference integrity across commands. */
        in item projectModel : Project;
    }

    action def VerifySourceFilesAction {
        doc /* Checks that all declared source files exist relative to the project root. */
        in item projectModel : Project;
    }

    action def CheckDependencyAcyclicityAction {
        doc /* Checks that the target dependency graph contains zero cycles. */
        in item projectModel : Project;
    }

    action def FindTargetAction {
        doc /* Looks up a registered target pointer by exact target name. */
        in attribute targetName : ScalarValues::String;
        out item matchedTarget : Target[0..1];
    }

    action def EvaluateScriptControlFlowAction {
        doc /* Evaluates variables, lists, functions, loops, branches, and included files. */
        in item varBinding : VariableBinding;
        in item fnDef : FunctionDefinition;
    }

    action def ResolveHostDiscoveryAction {
        doc /* Resolves packages, programs, template files, directories, and subprocesses. */
        in attribute searchName : ScalarValues::String;
    }

    action def RegisterCustomRulesAction {
        doc /* Validates and stores custom command outputs and custom targets. */
        in item customCmd : CustomCommand;
        in item customTarget : CustomTarget;
    }

    action def RegisterOptionsAndTestsAction {
        doc /* Records target compile options, imported targets, standards, and tests. */
        in item importedTarget : ImportedTarget;
        in item testSpec : TestSpec;
    }

    action def EvaluateStringAndMathAction {
        doc /* Evaluates string transformations, integer arithmetic, messages, and script invocations. */
        in attribute expressionText : ScalarValues::String;
    }

    action def EvaluateSubdirectoryAction {
        doc /* Evaluates subdirectories, options, compile features, and source file properties. */
        in attribute subdirPath : ScalarValues::String;
    }

    part def ProjectModelBuilder {
        doc /* Phase 2 command interpreter, target registry, and DAG validator component. */
        attribute projectRoot : ScalarValues::String;
        attribute buildDir : ScalarValues::String;
        attribute generatedSources : ScalarValues::String[0..*];
        port astIn : ~AstFileOutputPort;
        port modelOut : ProjectModelOutputPort;
        port diagOut : DiagnosticOutputPort;

        action buildModel : BuildProjectModelAction;
        action handleMinRequired : HandleMinimumRequiredAction;
        action handleProject : HandleProjectAction;
        action handleAddExecutable : HandleAddExecutableAction;
        action handleAddLibrary : HandleAddLibraryAction;
        action handleLinkLibs : HandleTargetLinkLibrariesAction;
        action handleIncludeDirs : HandleTargetIncludeDirectoriesAction;
        action validateRegistry : ValidateTargetRegistryAction;
        action verifySources : VerifySourceFilesAction;
        action checkAcyclicity : CheckDependencyAcyclicityAction;
        action findTarget : FindTargetAction;
        action evalScriptFlow : EvaluateScriptControlFlowAction;
        action resolveHost : ResolveHostDiscoveryAction;
        action registerCustom : RegisterCustomRulesAction;
        action registerOptionsTests : RegisterOptionsAndTestsAction;
        action evalStringMath : EvaluateStringAndMathAction;
        action evalSubdirectory : EvaluateSubdirectoryAction;

        part contract : Phase2ModelContract;
    }
}
