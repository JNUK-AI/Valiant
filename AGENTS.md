# Valiant Agent and Contributor Guide

This guide defines the mandatory rules for agents and contributors working in Valiant.

## Core Principles

- **Model First:** Update `models/sysml/*.sysml` before changing requirements, headers, proofs, or verification logic.
- **Direct Documentation:** Add a direct `doc /* ... */` block to every `SysML` v2 `package` and definition.
- **Wired Definitions:** Wire every `part def`, `port def`, and `action def` to at least one usage.
- **Zero-Orphan Traceability:** Trace every implementation file under `include/` and `src/` to a requirement or `verification/TCB.md`.
- **Symbol-Level Binding:** Add Doxygen `///` comments and `@satisfies REQ-VL-XXX` to every C++23 declaration under `include/valiant/`.
- **Module `DAG` Isolation:** Respect include edges declared in `ModuleDagSpec` across `ast`, `parser`, `model`, `codegen`, and `cli`.
- **Clean Code and `MISRA` C++:2023:** Enforce `<= 50` body lines, `<= 5` parameters, `<= 4` nesting levels, and `<= 12` cyclomatic complexity. Follow `tools/vanguard/rules/CODING_STANDARDS.md`, Rule of Zero or Five, `const` defaults, obvious `auto`, and directory-matched namespaces.
- **WebKit Formatting:** Format all C++23 headers, sources, tests, and fuzz targets with `.clang-format` (`clang-format -style=file`). Avoid `using namespace` directives.
- **Commit Engineering Reports:** Include a `YYYY-MM-DD-<slug>.md` report under `docs/reports/commits/` for substantive commits per Vanguard `[commit_report]` rules.
- **Shared Verified Libraries:** Use only the C++23 standard library and `POSIX.1-2024` directly. Reuse, extend, or create extra libraries in `../victorios/userspace/libs/` with local `SysML` v2 models and proofs.

## Requirement Ownership Map

All 26 requirements map one-to-one to verification conditions `VC-1` through `VC-26`. All 26 traces carry `verified` status with header modules, `Z3` proofs, `TLA+` checks, and host tests on disk.

| Requirement | Condition | Phase | Owning Component | `Z3` Proof | Runtime Test |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `REQ-VL-001` | `VC-1` | Phase 1 | `include/valiant/parser/parser.hpp` | `verification/smt/REQ-VL-001.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-002` | `VC-2` | Phase 1 | `include/valiant/ast/ast.hpp`, `include/valiant/parser/parser.hpp` | `verification/smt/REQ-VL-002.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-003` | `VC-3` | Phase 1 | `include/valiant/ast/ast.hpp`, `include/valiant/ast/visitor.hpp` | `verification/smt/REQ-VL-003.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-004` | `VC-4` | Phase 1 | `include/valiant/parser/parser.hpp` | `verification/smt/REQ-VL-004.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-005` | `VC-5` | Phase 1 | `include/valiant/parser/parser.hpp` | `verification/smt/REQ-VL-005.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-006` | `VC-6` | Phase 1 | `include/valiant/parser/parser.hpp` | `verification/smt/REQ-VL-006.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-007` | `VC-7` | Phase 1 | `include/valiant/ast/serializer.hpp` | `verification/smt/REQ-VL-007.py` | `tests/host/test_phase1_parser.cpp` |
| `REQ-VL-008` | `VC-8` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-008.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-009` | `VC-9` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-009.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-010` | `VC-10` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-010.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-011` | `VC-11` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-011.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-012` | `VC-12` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-012.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-013` | `VC-13` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-013.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-014` | `VC-14` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-014.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-015` | `VC-15` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-015.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-016` | `VC-16` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-016.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-017` | `VC-17` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-017.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-018` | `VC-18` | Phase 2 | `include/valiant/model/script_evaluator.hpp` | `verification/smt/REQ-VL-018.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-019` | `VC-19` | Phase 2 | `include/valiant/model/script_evaluator.hpp`, `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-019.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-020` | `VC-20` | Phase 2 | `include/valiant/model/host_discovery.hpp` | `verification/smt/REQ-VL-020.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-021` | `VC-21` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-021.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-022` | `VC-22` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-022.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-023` | `VC-23` | Phase 3 | `include/valiant/codegen/makefile_generator.hpp` | `verification/smt/REQ-VL-023.py` | `tests/host/test_phase3_makefile.cpp` |
| `REQ-VL-024` | `VC-24` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-024.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-025` | `VC-25` | Phase 2 | `include/valiant/model/script_evaluator.hpp`, `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-025.py` | `tests/host/test_phase2_model.cpp` |
| `REQ-VL-026` | `VC-26` | Phase 2 | `include/valiant/model/project_model.hpp` | `verification/smt/REQ-VL-026.py` | `tests/host/test_phase2_model.cpp` |

## Mandatory Verification Commands

Run these checks before completing any change:

```bash
# Initialize the Vanguard submodule (https://github.com/JNUK-AI/Vanguard.git)
git submodule update --init --recursive

# Provision pinned verification tools (syster, Z3, and TLC) into .cache/verify-tools
python3 tools/vanguard/scripts/provision_tools.py --tools-dir .cache/verify-tools

# Validate SysML v2 models with syster (staged with VanguardNormative)
syster -v --no-stdlib /tmp/valiant-sysml-stage

# Build Valiant, verify self-hosting fixed point and staged install, and run all gates
make
make install DESTDIR=/tmp/valiant-stage
make uninstall DESTDIR=/tmp/valiant-stage
make test
make verify

# Run Vanguard verification gates directly
python3 tools/vanguard/vanguard.py sysml-verify . build
python3 tools/vanguard/vanguard.py test-matrix . build
python3 tools/vanguard/vanguard.py dag .
python3 tools/vanguard/vanguard.py format .
python3 tools/vanguard/vanguard.py code-standards .
python3 tools/vanguard/vanguard.py doxygen . build
python3 tools/vanguard/vanguard.py ste100 . build
python3 tools/vanguard/vanguard.py commit-report . --rev HEAD
python3 tools/vanguard/vanguard.py coverage . build
python3 tools/vanguard/vanguard.py sanitisers . build
```

## Documentation and Proof Rules

- **Style Compliance:** Write Markdown docs, `SysML` blocks, and C++ `///` comments in `ASD-STE100` British English with metric SI units. Keep sentences at 25 words or fewer (20 for numbered steps).
- **Acronym Discipline:** Wrap specialised acronyms and identifiers in backticks. Avoid forbidden modals, passive auxiliaries, contractions, and unapproved words.
- **Per-Requirement `SMT` Proofs:** Match each `verification/smt/REQ-VL-XXX.py` module name and docstring to its `requirementId` and `proofScope`.
- **Three-Query Rigour:** Give every `Z3` obligation an `unsat` counterexample, a `sat` witness, and a `sat` relaxed-mutant check.
- **State-Space Model Check:** Keep `verification/tla/ValiantPipeline.tla` and its `.cfg` file green under `TLC`.
- **`TCB` Accuracy:** Keep `verification/TCB.md` accurate and minimal so `strict_tcb_paths = true` passes.
- **Commit and Source Conventions:** Follow [CONTRIBUTING.md](CONTRIBUTING.md) for external source citations, Conventional Commits, commit engineering reports, and `.githooks/` setup.
- **`SysML` Hygiene:** Avoid `block`, `struct`, and `state machine` keywords outside comments. Avoid reserved feature names (`state`, `frame`, `standard`, `message`, `done`). Use `assert satisfy requirement` for every satisfaction link.
