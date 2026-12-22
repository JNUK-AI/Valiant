package ValiantProjectModel {
    doc /* Phase 2 project model, target registry, dependency graph, and constraints. */
    private import ValiantAstModel::*;

    enum def TargetType {
        doc /* Supported v1 build target types. */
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
        doc /* Exact set of CMake commands interpreted by Valiant v1. */
        enum CmakeMinimumRequired;
        enum ProjectDecl;
        enum AddExecutable;
        enum AddLibrary;
        enum TargetLinkLibraries;
        enum TargetIncludeDirectories;
    }

    enum def EnabledLanguage {
        doc /* Programming languages supported in Valiant v1. */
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

    item def Target {
        doc /* Single executable or library build target in the project model. */
        attribute name : ScalarValues::String;
        attribute targetType : TargetType;
        attribute sources : ScalarValues::String[1..*];
        attribute include_dirs : ScalarValues::String[0..*];
        attribute public_include_dirs : ScalarValues::String[0..*];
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
        attribute languages : EnabledLanguage[0..*];
        item targets : Target[0..*];
        item dependencyEdges : TargetDependencyEdge[0..*];
        attribute loc : SourceLocation;
    }

    constraint def TargetNameUniquenessConstraint {
        doc /* VC-8: Distinct targets in a project cannot share the same target name. */
        in attribute targetNameCount : ScalarValues::Natural;
        in attribute uniqueTargetNameCount : ScalarValues::Natural;
        targetNameCount == uniqueTargetNameCount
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

    part def Phase2ModelContract {
        doc /* Verification contract grouping all five Phase 2 project model constraints. */
        constraint vc8UniqueTargets : TargetNameUniquenessConstraint;
        constraint vc9RefIntegrity : TargetReferenceIntegrityConstraint;
        constraint vc10SourceExists : SourceExistenceConstraint;
        constraint vc11AcyclicGraph : DependencyAcyclicityConstraint;
        constraint vc12CommandCoverage : CommandCoverageConstraint;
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

    part def ProjectModelBuilder {
        doc /* Phase 2 command interpreter, target registry, and DAG validator component. */
        attribute projectRoot : ScalarValues::String;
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

        part contract : Phase2ModelContract;
    }
}
