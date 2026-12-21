# Valiant

**Valiant** is a model-driven, formally verified C++23 build system for `POSIX.1-2024`. It parses a CMake subset into a typed AST, constructs a project model, and emits `POSIX.1-2024` Makefiles.

Formal specifications live in `SysML` v2 under `models/sysml/`. Vanguard (`tools/vanguard`) verifies models, traceability, proofs, formatting, documentation, coverage, and sanitizers.

## Capabilities by Phase

### Phase 1: Parser and Validator

- Parses `CMakeLists.txt` files with a recursive-descent parser.
- Records exact line, column, byte offset, and file metadata on every AST node.
- Supports quoted, unquoted, legacy embedded-quote, and Lua-style bracket arguments.
- Decodes `\t`, `\r`, `\n`, `\;`, and non-alphanumeric escape sequences deterministically.
- Rejects unspecified alphanumeric escape sequences with a formatted location error.
- Preserves unescaped `${}`, `$ENV{}`, and `$CACHE{}` variable references verbatim.
- Serializes the AST back to equivalent CMake text for round-trip verification.

### Phase 2: Project Model

- Interprets `cmake_minimum_required`, `project`, `add_executable`, `add_library`, `target_link_libraries`, and `target_include_directories`.
- Builds an in-memory graph of executable, static library, and shared library targets.
- Rejects duplicate target names with source location diagnostics (`VC-8`).
- Checks that target property commands reference an existing target (`VC-9`).
- Checks that declared source files exist on disk or are generated (`VC-10`).
- Rejects cycles in the target dependency graph (`VC-11`).
- Rejects unsupported commands with source location diagnostics (`VC-12`).

### Phase 3: Makefile Generator

- Emits a leading `.POSIX:` special target at the top of each generated `Makefile`.
- Emits `:::=` macro bindings for `CC`, `CXX`, `AR`, `CFLAGS`, `CXXFLAGS`, and `INCLUDES`.
- Emits per-target `_SOURCES` and `_OBJECTS` lists mirroring relative paths under `build/`.
- Emits explicit `POSIX.1-2024` object compile rules using `$(@D)` for `.c` and `.cpp` sources (`VC-17`).
- Emits link rules for executables and `-shared -fPIC` shared libraries.
- Emits archive rules for static libraries using `ar rcs`.
- Orders internal library rules before dependent target rules (`VC-15`).
- Emits `all`, `clean`, and `.PHONY` lifecycle rules.

### Out of Scope for v1

- `.cmake` script mode and control-flow commands (`set`, `if`, `foreach`, `function`, `macro`).
- Generator expression evaluation.
- `find_package`, `FetchContent`, `install`, and `export`.
- Non-Make generators (`Ninja`, `Xcode`, `Visual Studio`).
- Cross-compilation toolchains.

## Build and CLI Usage

Configure, build, and test Valiant once the C++23 sources and `CMakeLists.txt` exist:

```bash
cmake -S . -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Run the `valiant` CLI to generate a `POSIX.1-2024` `Makefile` from a `CMakeLists.txt`:

```bash
./build/valiant -S path/to/project -B path/to/project
make -C path/to/project -n
make -C path/to/project
```

## Formal Verification with Vanguard

Initialize the Vanguard submodule (`git@github.com:JNUK-AI/Vanguard.git`) at `tools/vanguard`:

```bash
git submodule update --init --recursive
```

Run `syster` and Vanguard verification gates from the repository root:

```bash
python3 tools/vanguard/vanguard.py sysml-verify . build
python3 tools/vanguard/vanguard.py dag .
python3 tools/vanguard/vanguard.py format .
python3 tools/vanguard/vanguard.py doxygen . build
python3 tools/vanguard/vanguard.py ste100 . build
python3 tools/vanguard/vanguard.py coverage . build
python3 tools/vanguard/vanguard.py sanitizers . build
```

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md): Three-phase pipeline, module `DAG`, ABI refinement, and Vanguard gate flow.
- [AGENTS.md](AGENTS.md): Contributor rules, requirement ownership map, and mandatory verification commands.
- [CONTRIBUTING.md](CONTRIBUTING.md): Development workflow, external source citations, `ASD-STE100` documentation rules, and Conventional Commit setup.
- [models/sysml/valiant_ast.sysml](models/sysml/valiant_ast.sysml): Phase 1 grammar, AST, and `VC-1` to `VC-7` constraints.
- [models/sysml/valiant_project.sysml](models/sysml/valiant_project.sysml): Phase 2 project model, target graph, and `VC-8` to `VC-12` constraints.
- [models/sysml/valiant_makefile.sysml](models/sysml/valiant_makefile.sysml): Phase 3 `POSIX.1-2024` `Makefile` model and `VC-13` to `VC-17` constraints.
- [models/sysml/valiant_abi.sysml](models/sysml/valiant_abi.sysml): Declarative ABI enums and constants for C++23 refinement checks.
- [models/sysml/valiant_requirements.sysml](models/sysml/valiant_requirements.sysml): Normative requirements `REQ-VL-001` through `REQ-VL-017`.
- [models/sysml/valiant_architecture.sysml](models/sysml/valiant_architecture.sysml): System assembly, `ModuleDagSpec`, and requirement satisfaction links.
- [models/sysml/valiant_verification.sysml](models/sysml/valiant_verification.sysml): `@VerificationTrace` definitions linking requirements to proofs and tests.

## Naming

Valiant honors `HMS` Valiant (1915), a *Queen Elizabeth*-class battleship and cornerstone of the Royal Navy battle fleet. The name conveys reliable, heavy-duty construction and suits a formally verified build system.
