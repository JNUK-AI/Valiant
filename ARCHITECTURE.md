# Valiant Architecture

Valiant is a model-driven, formally verified C++23 CMake builder targeting `POSIX.1-2024`. The `SysML` v2 model defines correctness. C++23 header modules implement the pipeline, and Vanguard (`tools/vanguard`) verifies every gate.

## Design Goals

- **Model-Driven Correctness:** Keep `models/sysml/*.sysml` authoritative for AST types, project model rules, Makefile output, ABI values, and module dependencies.
- **Fail-Closed Errors:** Abort immediately on invalid syntax, model errors, or unsupported extensions. Throw `std::runtime_error` with `file:line:col` context.
- **Header-Centric Modularity:** Place verified library logic in `include/valiant/<module>/*.hpp` so `gcov`, `libFuzzer`, Doxygen AST, and `DAG` checks cover every line.
- **Deterministic Emission:** Emit targets in topological dependency order with repeatable variable and rule layouts.
- **Standard Library and Shared `libs` Only:** Depend only on the C++23 standard library and `POSIX.1-2024`. Reuse, extend, or add any non-standard library under `../victorios/userspace/libs/`.

## Three-Phase Pipeline

`ValiantBuilderSystem` executes three fail-closed phases modeled by `EndToEndPipelineState` (`Init` to `Succeeded` or `Failed`):

```text
CMakeLists.txt (text input)
  -> Phase 1: ValiantParser        (include/valiant/parser/, include/valiant/ast/)
  -> AST: File -> Command[] -> Argument variant
  -> Phase 2: ProjectModelBuilder  (include/valiant/model/)
  -> Project Model: Project -> Target[] -> sources / includes / links
  -> Phase 3: MakefileGenerator    (include/valiant/codegen/)
  -> POSIX.1-2024 Makefile (output)
```

- **Phase 1 (`ValiantParser`):** Parses commands, comments, whitespace, quoted arguments, unquoted legacy arguments, bracket arguments, escapes, and variable references. Exposes `serialize` for `VC-7` round-trip checks.
- **Phase 2 (`ProjectModelBuilder`):** Interprets the six v1 commands, populates the target registry, checks target uniqueness and references, validates source existence, and detects dependency cycles.
- **Phase 3 (`MakefileGenerator`):** Emits `.POSIX:`, `:::=` macro bindings, per-target `_SOURCES` and `_OBJECTS` lists, topological link or archive rules, explicit object compile rules, and `all`/`clean`/`.PHONY` targets.

## Repository and Module Map

| Path | Responsibility |
| :--- | :--- |
| `models/sysml/` | `SysML` v2 specification: AST, project model, Makefile model, ABI, requirements, architecture, and traces. |
| `include/valiant/ast/` | `SourceLocation`, `Argument` variant, `Command`, `File`, visitor interface, and round-trip serializer. |
| `include/valiant/parser/` | Recursive-descent `Parser` class with escape decoding, variable preservation, and bracket matching. |
| `include/valiant/model/` | `TargetType`, `VisibilityScope`, `Target`, `Project`, `ProjectModelBuilder`, and `DAG` cycle checks. |
| `include/valiant/codegen/` | `MakefileGenerator` emitting `POSIX.1-2024` Makefiles with topological ordering and explicit object compile rules. |
| `src/cli/` | Thin `valiant` CLI entry point (`main.cpp`) documented in `verification/TCB.md`. |
| `verification/` | `toolchain.lock`, `TCB.md`, per-requirement `Z3` `SMT` scripts, and `ValiantPipeline.tla`. |
| `tests/host/` | GoogleTest unit tests, deterministic property-based tests, golden Makefile tests, and live `make` integration tests. |
| `fuzz/` | `libFuzzer` harness (`parser_fuzz.cpp`) compiled with `ASan` and `UBSan`. |
| `tools/vanguard/` | Vanguard Git submodule (`git@github.com:JNUK-AI/Vanguard.git`) providing formal verification and quality gates. |

## Module `DAG` Specification

`ModuleDagSpec` in [models/sysml/valiant_architecture.sysml](models/sysml/valiant_architecture.sysml) defines all permitted C++23 `#include` edges:

| Module | Permitted Dependencies | Role |
| :--- | :--- | :--- |
| `ast` | None | Leaf AST definitions, visitor, and serializer. |
| `parser` | `ast` | Phase 1 recursive-descent parser. |
| `model` | `ast` | Phase 2 command interpreter and target graph validator. |
| `codegen` | `ast`, `model` | Phase 3 `POSIX.1-2024` `Makefile` emitter. |
| `cli` | `ast`, `parser`, `model`, `codegen` | Thin `CLI` frontend and `TCB` boundary. |

## Data Model and ABI Refinement

- **Phase 1 AST:** `SourceLocation` (`line`, `column`, `offset`, `file`), `QuotedArgument`, `UnquotedArgument` (`is_legacy`), `BracketArgument` (`bracket_count`), `Argument`, `Command` (`is_quoted_name`), and `File`.
- **Phase 2 Model:** `TargetType`, `VisibilityScope`, `Target` (`sources`, `include_dirs`, `links`, `link_dirs`, `loc`), and `Project` (`name`, `version`, `languages`, `targets`, `loc`).
- **Phase 3 Layout:** Makefiles open with `.POSIX:` and `:::=` macro bindings. Object files mirror source paths under `build/` (`build/src/main.o`). Explicit compile rules use `$(@D)`. Per-target macros use `<target>_SOURCES` and `<target>_OBJECTS`.
- **ABI Refinement:** `models/sysml/valiant_abi.sysml` binds `TargetTypeAbiSpec` (`Executable = 0`, `StaticLibrary = 1`, `SharedLibrary = 2`), `LinkVisibilityAbiSpec` (`Private = 0`, `Public = 1`), and `ValiantConstantsAbiSpec` (`kInitialLine = 1`, `kInitialColumn = 1`, `kInitialOffset = 0`, `kSupportedCommandCount = 6`, `kSupportedSourceExtCount = 2`).

## Vanguard Verification Pipeline

Vanguard runs these fail-closed gates against Valiant:

```text
INIT
  -> toolchain.lock SHA-256 and version pin check
  -> SysML v2 validation (syster 0.5.1-alpha, doc blocks, wired defs, strict hygiene)
  -> Declarative ABI refinement check (TargetTypeAbiSpec, LinkVisibilityAbiSpec, ValiantConstantsAbiSpec)
  -> @NormativeRef and @VerificationTrace bijection plus zero-orphan file and symbol audit
  -> 17 per-requirement Z3 SMT obligations (unsat counterexample, sat witness, sat mutant)
  -> TLA+ / TLC state-machine check (ValiantPipeline.tla)
  -> Quality gates (format, doxygen AST coverage, ASD-STE100, gcov, ASan/UBSan/libFuzzer, module DAG)
  -> PASS (report and traceability matrix emitted)
```

Any gate failure stops the pipeline with a non-zero exit code.

## Trusted Computing Base

The `TCB` boundary is limited to `src/cli/main.cpp`, the C++23 compiler, `POSIX.1-2024` `make`, OS calls, and Vanguard's pinned verification tools (`syster`, `Z3`, `TLC`). See `verification/TCB.md` once generated.
