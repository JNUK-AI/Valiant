package ValiantAstModel {
    doc /* Phase 1 CMake language grammar, AST nodes, parser actions, and formal constraints. */

    enum def ArgumentKind {
        doc /* Discriminator for the three CMake command argument forms. */
        enum Quoted;
        enum Unquoted;
        enum Bracket;
    }

    enum def VariableRefKind {
        doc /* Discriminator for the three CMake variable reference forms. */
        enum NormalVariable;
        enum EnvVariable;
        enum CacheVariable;
    }

    enum def EscapeKind {
        doc /* Discriminator for supported CMake escape sequences. */
        enum TabEscape;
        enum CarriageReturnEscape;
        enum NewlineEscape;
        enum SemicolonEscape;
        enum IdentityNonAlnumEscape;
    }

    enum def ParserMode {
        doc /* Operational mode of the recursive-descent CMake parser. */
        enum TopLevel;
        enum LineComment;
        enum BracketComment;
        enum CommandHeader;
        enum ArgumentList;
        enum QuotedLiteral;
        enum BracketLiteral;
        enum UnquotedLiteral;
        enum AcceptEof;
        enum Faulted;
    }

    attribute def SourceLocation {
        doc /* Source span identifying line, column, byte offset, and file name. */
        attribute line : ScalarValues::Natural;
        attribute column : ScalarValues::Natural;
        attribute offset : ScalarValues::Natural;
        attribute file : ScalarValues::String;
    }

    item def EscapeToken {
        doc /* Decoded escape sequence token with original source character. */
        attribute kind : EscapeKind;
        attribute rawChar : ScalarValues::String;
        attribute decodedChar : ScalarValues::String;
        attribute loc : SourceLocation;
    }

    item def VariableReferenceToken {
        doc /* Preserved variable reference token in normal, environment, or cache form. */
        attribute kind : VariableRefKind;
        attribute variableName : ScalarValues::String;
        attribute rawText : ScalarValues::String;
        attribute loc : SourceLocation;
    }

    item def QuotedArgument {
        doc /* Double-quoted CMake argument after escape decoding. */
        attribute value : ScalarValues::String;
        attribute loc : SourceLocation;
    }

    item def UnquotedArgument {
        doc /* Unquoted CMake argument with legacy embedded-quote flag. */
        attribute value : ScalarValues::String;
        attribute is_legacy : ScalarValues::Boolean;
        attribute loc : SourceLocation;
    }

    item def BracketArgument {
        doc /* Raw Lua-style bracket CMake argument with matching equals count. */
        attribute value : ScalarValues::String;
        attribute bracket_count : ScalarValues::Natural;
        attribute loc : SourceLocation;
    }

    item def Argument {
        doc /* Tagged union of quoted, unquoted, and bracket command arguments. */
        attribute kind : ArgumentKind;
        item quoted : QuotedArgument[0..1];
        item unquoted : UnquotedArgument[0..1];
        item bracket : BracketArgument[0..1];
        attribute loc : SourceLocation;
    }

    item def Command {
        doc /* Single CMake command invocation with name and ordered argument list. */
        attribute name : ScalarValues::String;
        item args : Argument[0..*];
        attribute is_quoted_name : ScalarValues::Boolean;
        attribute loc : SourceLocation;
    }

    item def File {
        doc /* Root AST node holding all commands parsed from one CMakeLists file. */
        item commands : Command[0..*];
        attribute loc : SourceLocation;
    }

    constraint def ParsingCompletenessConstraint {
        doc /* VC-1: Grammar-conforming input terminates in AcceptEof without parser fault. */
        in attribute inputConforms : ScalarValues::Boolean;
        in attribute finalMode : ParserMode;
        in attribute hasException : ScalarValues::Boolean;
        inputConforms implies (finalMode == ParserMode::AcceptEof and not hasException)
    }

    constraint def SourceLocationSpanConstraint {
        doc /* VC-2: Every AST node keeps one-based line and column plus non-negative offset. */
        in attribute nodeLine : ScalarValues::Natural;
        in attribute nodeColumn : ScalarValues::Natural;
        in attribute nodeOffset : ScalarValues::Natural;
        in attribute inputLength : ScalarValues::Natural;
        nodeLine >= 1 and nodeColumn >= 1 and nodeOffset <= inputLength
    }

    constraint def ArgumentVariantPartitionConstraint {
        doc /* VC-3: Each parsed argument populates exactly one variant alternative. */
        in attribute hasQuoted : ScalarValues::Boolean;
        in attribute hasUnquoted : ScalarValues::Boolean;
        in attribute hasBracket : ScalarValues::Boolean;
        (hasQuoted and not hasUnquoted and not hasBracket)
            or (not hasQuoted and hasUnquoted and not hasBracket)
            or (not hasQuoted and not hasUnquoted and hasBracket)
    }

    constraint def EscapeSequenceMappingConstraint {
        doc /* VC-4: Valid escapes decode deterministically and invalid alphanumeric escapes fail. */
        in attribute isKnownEscape : ScalarValues::Boolean;
        in attribute isAlphanumeric : ScalarValues::Boolean;
        in attribute accepted : ScalarValues::Boolean;
        accepted == (isKnownEscape or not isAlphanumeric)
    }

    constraint def VariableReferencePreservationConstraint {
        doc /* VC-5: Unescaped variable references remain textually intact after parsing. */
        in attribute isEscapedDollar : ScalarValues::Boolean;
        in attribute rawRefText : ScalarValues::String;
        in attribute emittedText : ScalarValues::String;
        (not isEscapedDollar) implies (emittedText == rawRefText)
    }

    constraint def BracketCountEqualityConstraint {
        doc /* VC-6: Opening and closing bracket delimiters contain equal counts of equals signs. */
        in attribute openBracketEquals : ScalarValues::Natural;
        in attribute closeBracketEquals : ScalarValues::Natural;
        openBracketEquals == closeBracketEquals
    }

    constraint def AstRoundTripConstraint {
        doc /* VC-7: Reparsing a serialised AST produces a structurally equivalent File node. */
        in attribute originalCommandCount : ScalarValues::Natural;
        in attribute reparsedCommandCount : ScalarValues::Natural;
        in attribute semanticallyEquivalent : ScalarValues::Boolean;
        (originalCommandCount == reparsedCommandCount) and semanticallyEquivalent
    }

    part def Phase1AstContract {
        doc /* Verification contract grouping all seven Phase 1 AST constraints. */
        constraint vc1Completeness : ParsingCompletenessConstraint;
        constraint vc2Location : SourceLocationSpanConstraint;
        constraint vc3Partition : ArgumentVariantPartitionConstraint;
        constraint vc4Escape : EscapeSequenceMappingConstraint;
        constraint vc5VarRef : VariableReferencePreservationConstraint;
        constraint vc6Bracket : BracketCountEqualityConstraint;
        constraint vc7RoundTrip : AstRoundTripConstraint;
    }

    port def CmakeTextInputPort {
        doc /* Input port delivering raw CMakeLists text and file path metadata. */
        in attribute sourceText : ScalarValues::String;
        in attribute filePath : ScalarValues::String;
    }

    port def AstFileOutputPort {
        doc /* Output port delivering a validated Phase 1 File AST node. */
        out item astFile : File;
    }

    port def DiagnosticOutputPort {
        doc /* Output port emitting formatted error diagnostics with file, line, and column. */
        out attribute diagnosticText : ScalarValues::String;
        out attribute errorLoc : SourceLocation;
    }

    action def ParseFileAction {
        doc /* Parses an entire CMakeLists text stream into a File AST node. */
        in attribute sourceText : ScalarValues::String;
        out item parsedFile : File;
    }

    action def ParseCommandAction {
        doc /* Parses one command header and its parenthesized argument list. */
        out item parsedCommand : Command;
    }

    action def ParseArgumentAction {
        doc /* Classifies and parses one quoted, bracket, or unquoted argument. */
        out item parsedArgument : Argument;
    }

    action def ParseQuotedStringAction {
        doc /* Parses a double-quoted argument with escapes and variable references. */
        out item parsedQuoted : QuotedArgument;
    }

    action def ParseBracketArgumentAction {
        doc /* Parses a bracket argument matching opening and closing equals counts. */
        out item parsedBracket : BracketArgument;
    }

    action def ParseUnquotedArgumentAction {
        doc /* Parses an unquoted argument including legacy embedded-quote forms. */
        out item parsedUnquoted : UnquotedArgument;
    }

    action def ParseVariableReferenceAction {
        doc /* Scans a normal, environment, or cache variable reference verbatim. */
        out item parsedVarRef : VariableReferenceToken;
    }

    action def ParseEscapeSequenceAction {
        doc /* Decodes one backslash escape sequence into its target character. */
        out item parsedEscape : EscapeToken;
    }

    action def SerialiseAstAction {
        doc /* Serialises a File AST node back to equivalent CMake text. */
        in item astFile : File;
        out attribute serialisedText : ScalarValues::String;
    }

    action def VisitAstAction {
        doc /* Dispatches File, Command, and Argument AST nodes to an AstVisitor. */
        in item astFile : File;
    }

    state def ParserLifecycleState {
        doc /* Lifecycle state progression for the Phase 1 recursive-descent parser. */
        state TopLevel;
        state ScanningCommand;
        state ScanningArguments;
        state Completed;
        state Rejected;
    }

    part def ValiantParser {
        doc /* Phase 1 recursive-descent parser and AST serializer component. */
        port textIn : CmakeTextInputPort;
        port astOut : AstFileOutputPort;
        port diagOut : DiagnosticOutputPort;

        action parseFile : ParseFileAction;
        action parseCommand : ParseCommandAction;
        action parseArgument : ParseArgumentAction;
        action parseQuoted : ParseQuotedStringAction;
        action parseBracket : ParseBracketArgumentAction;
        action parseUnquoted : ParseUnquotedArgumentAction;
        action parseVarRef : ParseVariableReferenceAction;
        action parseEscape : ParseEscapeSequenceAction;
        action serialiseAst : SerialiseAstAction;
        action visitAst : VisitAstAction;

        part contract : Phase1AstContract;
        state lifecycle : ParserLifecycleState;
    }
}
