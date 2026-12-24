# Valiant Architecture

Valiant is a model-driven, formally modelled C++23 CMake builder targeting `POSIX.1-2024`. The `SysML` v2 model defines correctness. C++23 header modules implement the pipeline, and Vanguard (`tools/vanguard`) verifies every gate.

## Design Goals

- **Model-Driven Correctness:** Keep `models/sysml/*.sysml` authoritative for AST types, project model rules, Makefile output, ABI values, and module dependencies.
- **Fail-Closed Errors:** Abort immediately on invalid syntax, model errors, or unsupported extensions. Throw `std::runtime_error` with `file:line:col` context.
- **Header-Centric Modularity:** Place core library logic in `include/valiant/<module>/*.hpp` so `gcov`, `libFuzzer`, Doxygen AST, and `DAG` checks cover every line.
- **Deterministic Emission:** Emit targets in topological dependency order with repeatable variable and rule layouts.
- **Standard Library and Shared `libs` Only:** Depend only on the C++23 standard library and `POSIX.1-2024`. Reuse, extend, or add any non-standard library under `../victorios/userspace/libs/`.

## Three-Phase Pipeline

`ValiantBuilderSystem` executes three fail-closed phases modelled by `EndToEndPipelineState` (`Init` to `Succeeded` or `Failed`):

```text
CMakeLists.txt (text input)
  -> Phase 1: ValiantParser        (include/valiant/parser/, include/valiant/ast/)
  -> AST: File -> Command[] -> Argument variant
  -> Phase 2: ProjectModelBuilder  (include/valiant/model/)
  -> Project Model: Project -> Target[] -> sources / includes / links
  -> Phase 3: MakefileGenerator    (include/valiant/codegen/)
  -> POSIX.1-2024 Makefile (output)
```

- **Phase 1 (`ValiantParser`, `AstVisitor`, `Serializer`):** Parses commands, line comments, `#[[...]]` bracket comments, whitespace, quoted arguments, unquoted legacy arguments, and bracket arguments. Decodes `\t`, `\r`, `\n`, `\;`, and non-alphanumeric escapes, and rejects alphanumeric escapes. Preserves `${}`, `$ENV{}`, and `$CACHE{}` verbatim with one-based `SourceLocation` spans and `serialize` round-trip checks (`VC-1` to `VC-7`).
- **Phase 2 (`ProjectModelBuilder`, `ScriptState`, `HostDiscovery`):** Interprets 31 commands covering scripting, strings, checked 64-bit arithmetic, subdirectories, options, host discovery, custom rules, compile options, and tests. Seeds global variables from configure-mode `-D` definitions and drains subprocess `stdout` and `stderr` pipes concurrently with `POSIX` `poll` (`VC-20`). Checks target uniqueness and safe non-reserved names (`VC-8`), references (`VC-9`), sources (`VC-10`), `DAG` acyclicity (`VC-11`), and command coverage (`VC-12`). Enforces lexical scoping (`VC-18`), depth bounds (`VC-19`), custom rules (`VC-21`), options (`VC-24`), string or math bounds (`VC-25`), and subdirectories (`VC-26`).
- **Phase 3 (`MakefileGenerator`):** Emits `.POSIX:`, `:::=` toolchain macros (`CC`, `CXX`, `AS`, `AR`, `CFLAGS`, `CXXFLAGS`, `ASFLAGS`), and collision-free per-target `_SOURCES`, `_OBJECTS`, `_INCLUDES`, and `_COMPILE_OPTIONS` macros. Validates normalised artefact containment and `Make` path safety fail-closed, rebases out-of-source `-S`/`-B` paths, preserves extensions with `__abs__`/`__up__` disambiguation, and rejects duplicate object paths. Emits explicit compile rules with `$(@D)` for `.c`, `.cpp`, `.s`, and `.S` (`VC-17`), `ar rcs` archives, and `-shared -fPIC` shared links (`-Wl,-rpath,'$$ORIGIN'`). Orders static links reverse-topologically (`VC-14`, `VC-15`), guards multi-output custom commands with `build/.stamps/` and `!=` force checks (`VC-22`), and emits `test`/`all`/`clean`/`.PHONY` rules (`VC-13`, `VC-16`, `VC-23`).

### Scope Boundaries

- Generator expression evaluation.
- `FetchContent`, `install`, and `export`.
- Non-Make generators (`Ninja`, `Xcode`, `Visual Studio`).
- Cross-compilation toolchains.

## Self-Hosting Bootstrap

Valiant builds itself without `CMake` or `CTest` using a two-stage `POSIX.1-2024` bootstrap in [Makefile](Makefile):

1. `Makefile` compiles stage-0 `build/stage0/valiant` from `src/cli/main.cpp` and `include/valiant/`.
2. Stage-0 parses Valiant's [CMakeLists.txt](CMakeLists.txt) and emits `build/Makefile`.
3. `make -C build` builds stage-1 `build/valiant` and all three GoogleTest binaries.
4. `make test` regenerates `build/Makefile` with stage-1 and checks byte-for-byte fixed-point equality.
5. `make install` installs stage-1 `build/valiant` and `include/valiant/` headers under `$(DESTDIR)$(PREFIX)`.

## Repository and Module Map

| Path | Responsibility |
| :--- | :--- |
| `LICENSE` | `MIT` licence covering `Valiant` sources, models, proofs, tests, and documentation. |
| `Makefile` | Root `POSIX.1-2024` self-hosting bootstrap, installation rules, fixed-point check, and Vanguard gate runner. |
| `CMakeLists.txt` | Valiant's own build definition parsed during self-hosting bootstrap. |
| `models/sysml/` | `SysML` v2 specification: AST, project model, Makefile model, ABI, requirements, architecture, and traces. |
| `include/valiant/ast/` | `SourceLocation`, `Argument` variant, `Command`, `File`, visitor interface, and round-trip serializer. |
| `include/valiant/parser/` | Recursive-descent `Parser` class with escape decoding, variable preservation, and bracket matching. |
| `include/valiant/model/` | `ScriptState`, `HostDiscovery`, `ProjectModelBuilder`, custom rules, tests, and `DAG` cycle checks. |
| `include/valiant/codegen/` | `MakefileGenerator` emitting topological rules, compile options, object rules, custom rules, and `test` targets. |
| `src/cli/` | Thin `valiant` `CLI` entry point (`main.cpp`) supporting `-S`/`-B`, `-D`, `-P`, and `-E` modes. |
| `docs/Doxyfile.in` | `Doxygen` configuration template defining the `@satisfies` alias and XML output. |
| `docs/reports/commits/` | Dated commit engineering reports and `SVG` diff profiles validated by Vanguard `commit-report`. |
| `verification/` | `toolchain.lock`, `TCB.md`, per-requirement `Z3` `SMT` scripts, and `ValiantPipeline.tla`. |
| `tests/host/` | GoogleTest unit tests, property-based tests, live `make` builds, out-of-source tests, and `CMake` equivalence tests. |
| `fuzz/` | `libFuzzer` harness (`parser_fuzz.cpp`) compiled with `ASan` and `UBSan`. |
| `tools/vanguard/` | Vanguard Git submodule (`https://github.com/JNUK-AI/Vanguard.git`) providing formal verification and quality gates. |

## `SysML` v2 Package Map

| File | Package | Role |
| :--- | :--- | :--- |
| [models/sysml/valiant_ast.sysml](models/sysml/valiant_ast.sysml) | `ValiantAstModel` | Phase 1 grammar, AST nodes, parser actions, and `VC-1` to `VC-7` constraints. |
| [models/sysml/valiant_project.sysml](models/sysml/valiant_project.sysml) | `ValiantProjectModel` | Phase 2 project model, script evaluation, host discovery, and `VC-8` to `VC-12`, `VC-18` to `VC-21`, and `VC-24` to `VC-26` constraints. |
| [models/sysml/valiant_makefile.sysml](models/sysml/valiant_makefile.sysml) | `ValiantMakefileModel` | Phase 3 `POSIX.1-2024` `Makefile` model and `VC-13` to `VC-17`, `VC-22`, and `VC-23` constraints. |
| [models/sysml/valiant_abi.sysml](models/sysml/valiant_abi.sysml) | `ValiantAbiSpec` | Declarative ABI enums and constants for C++23 refinement checks. |
| [models/sysml/valiant_requirements.sysml](models/sysml/valiant_requirements.sysml) | `ValiantRequirements` | Normative requirements `REQ-VL-001` through `REQ-VL-026`. |
| [models/sysml/valiant_architecture.sysml](models/sysml/valiant_architecture.sysml) | `ValiantSystemArchitecture` | System assembly, `ModuleDagSpec`, and requirement satisfaction links. |
| [models/sysml/valiant_verification.sysml](models/sysml/valiant_verification.sysml) | `ValiantVerification` | `@VerificationTrace` definitions linking requirements to proofs and tests. |

## Module `DAG` Specification

`ModuleDagSpec` in [models/sysml/valiant_architecture.sysml](models/sysml/valiant_architecture.sysml) defines all permitted C++23 `#include` edges:

| Module | Permitted Dependencies | Role |
| :--- | :--- | :--- |
| `ast` | None | Leaf AST definitions, visitor, and serializer. |
| `parser` | `ast` | Phase 1 recursive-descent parser. |
| `model` | `ast`, `parser` | Phase 2 command interpreter, script evaluator, host discovery, and target graph validator. |
| `codegen` | `ast`, `model` | Phase 3 `POSIX.1-2024` `Makefile` emitter. |
| `cli` | `ast`, `parser`, `model`, `codegen` | Thin `CLI` frontend and `TCB` boundary. |

## Data Model and ABI Refinement

- **Phase 1 AST:** `SourceLocation` (`line`, `column`, `offset`, `file`), `QuotedArgument`, `UnquotedArgument` (`is_legacy`), `BracketArgument` (`bracket_count`), `Argument`, `Command` (`is_quoted_name`), and `File`.
- **Phase 2 Model:** `TargetType`, `VisibilityScope`, `Target` (`sources`, `header_deps`, `include_dirs`, `public_include_dirs`, `compile_options`, `links`, `public_links`, `link_dirs`, `topo_order`, `loc`), and `Project`. Adds `source_compile_options`, `CustomCommand`, `CustomTarget`, `ImportedTarget`, `TestSpec`, `ScriptState`, and `HostDiscovery` for scripting, discovery, and test registries.
- **Phase 3 Layout:** Makefiles open with `.POSIX:` and `:::=` macro bindings. Prefix-free macro encoding maps target names to `<prefix>_SOURCES`, `<prefix>_OBJECTS`, and `<prefix>_INCLUDES`, and injective object paths isolate absolute, parent-relative, and `__`-prefixed segments under `build/<prefix>/` (`build/app/src/main.cpp.o`). Source and include paths rebase after lexical normalisation and fail-closed containment checks, and compile rules use `$(@D)`. Emits optional `<prefix>_COMPILE_OPTIONS`, per-source compile options, header prerequisites, `build/.stamps/` rules with `POSIX.1-2024` `!=` regeneration, and sequential `test` rules.
- **ABI Refinement:** `models/sysml/valiant_abi.sysml` binds `TargetTypeAbiSpec`, `LinkVisibilityAbiSpec`, `EnabledLanguageAbiSpec`, and `ValiantConstantsAbiSpec` (`kSupportedCommandCount = 31`, `kSupportedSourceExtCount = 4`).

## Vanguard Verification Pipeline

Vanguard runs these fail-closed gates against Valiant:

```text
INIT
  -> toolchain.lock SHA-256 and version pin check
  -> SysML v2 validation (syster 0.5.1-alpha, doc blocks, wired defs, strict hygiene)
  -> Declarative ABI refinement check (TargetTypeAbiSpec, LinkVisibilityAbiSpec, EnabledLanguageAbiSpec, ValiantConstantsAbiSpec)
  -> @NormativeRef, @VerificationTrace bijection, requirement granularity, and zero-orphan audit
  -> 26 per-requirement Z3 SMT obligations (unsat counterexample, sat witness, sat mutant)
  -> TLA+ / TLC state-machine check (ValiantPipeline.tla)
  -> 11-discipline test matrix with executed-test closure (unit, smoke, integration, system, coverage, fuzz, performance, security, resilience, usability, accessibility)
  -> Quality gates (format, doxygen AST coverage, ASD-STE100, British English, SI units, module DAG, commit-report)
  -> PASS (report and traceability matrix emitted)
```

Any gate failure stops the pipeline with a non-zero exit code.

## Trusted Computing Base

The `TCB` boundary is limited to `src/cli/main.cpp`, the C++23 compiler, `POSIX.1-2024` `make`, OS calls, and Vanguard's pinned verification tools (`syster`, `Z3`, `TLC`). See [verification/TCB.md](verification/TCB.md) for the complete boundary.
