# Engineering Report: Vanguard ef3c1d3 Alignment

- **Date:** `2026-12-26`
- **Scope:** `21` non-report file(s), `+3202` / `-2924` lines (`Delta = +278` LOC)

## 1. Executive Summary

This change advances the `tools/vanguard` submodule from `6e66e35` to `ef3c1d3` (`origin/main`) and brings Valiant into strict compliance with all updated Vanguard rules with zero exemptions and zero test waivers. We migrated `vanguard.toml` to the fail-closed manifest schema (`require_leaf_symbol_binding`), split three oversized headers exceeding the `CC-009` limit of `800` lines into cohesive modules, updated `SysML` v2 `component` bindings and `ABI` paths, eliminated all `220` `MISRA` C++:2023 and Clean Code findings, and aligned `.clang-format` with `CC-008` consecutive assignment alignment. Verification passed across `make test` (`49/49` host tests and fixed-point bootstrap), `format`, `dag`, `code-standards` (`0` findings), `doxygen` (`445` declarations `100%` documented), `ste100` (`2717` sentences), `test-matrix` (`11/11` categories, `0` waivers), `syster`, `ABI`, `@NormativeRef` traceability, zero-orphan audits, and proof hygiene.

## 2. Architectural and Behavioural Analysis

```mermaid
flowchart LR
    Commit["Repository Diff"]
    S0["include (12 files, +3107/-2835)"]
    Commit --> S0
    S1["tests (3 files, +55/-55)"]
    Commit --> S1
    S2["models (1 file, +16/-16)"]
    Commit --> S2
    S3["src (1 file, +12/-12)"]
    Commit --> S3
    S4["(root) (3 files, +11/-5)"]
    Commit --> S4
    S5["tools (1 file, +1/-1)"]
    Commit --> S5
    Gate["Vanguard ef3c1d3 Gates"]
    S0 --> Gate
    S1 --> Gate
    S2 --> Gate
    S3 --> Gate
    S4 --> Gate
    S5 --> Gate
```

```mermaid
sequenceDiagram
    autonumber
    participant Dev as Developer or Agent
    participant Mod as Split C++23 Headers
    participant Gate as Vanguard Verification
    Dev->>Mod: Decompose CC-009 files and fix MISRA rules
    Mod->>Gate: Run format, DAG, code-standards, Doxygen, STE100
    Gate-->>Dev: PASS (0 findings, 0 exemptions)
    Mod->>Gate: Run test-matrix, syster, ABI, orphan, proof hygiene
    Gate-->>Dev: PASS (11/11 categories, 0 waivers)
```

To meet `CC-009` (`<= 800` lines per source file) without altering public APIs or breaking the `ModuleDagSpec` include DAG (`ast -> parser -> model -> codegen -> cli`), we decomposed three headers:

- `include/valiant/codegen/makefile_generator.hpp` (`1040` lines) split out `include/valiant/codegen/makefile_paths.hpp` (`EmitPaths`, path validation, escaping, and transitive link traversal).
- `include/valiant/model/script_evaluator.hpp` (`1334` lines) split out `include/valiant/model/script_expressions.hpp` (`ExpandedArg`, `MathExprParser`, `IfConditionEvaluator`, and boolean helpers).
- `include/valiant/model/project_model.hpp` (`2202` lines) split out `include/valiant/model/project_types.hpp`, `include/valiant/model/target_handlers.hpp`, and `include/valiant/model/host_handlers.hpp`.

All `220` initial `code-standards` findings (`MISRA-M23-021`, `023`, `024`, `025`, `027`, `029`, `033`, `CC-008`, and `CC-009`) were resolved cleanly without adding any `misra-cpp23-exempt` suppression comments.

## 3. Mathematical and Scientific Formulation

Every C++23 source and header file $u \in \mathcal{U}$ under `include/` and `src/` satisfies both the `CC-009` file-length invariant and per-function Clean Code bounds:

$$
\forall u \in \mathcal{U}: \quad |u| \le 800
$$

$$
\forall f \in \mathcal{F}: \quad L(f) \le 50 \;\land\; P(f) \le 5 \;\land\; D(f) \le 4 \;\land\; V(G_f) \le 12
$$

Across the `14` checked C++23 files, static code-standards findings dropped from $F_{\text{before}} = 220$ to $F_{\text{after}} = 0$ with $E_{\text{exempt}} = 0$:

$$
R_{\text{remediation}} = \frac{F_{\text{before}} - F_{\text{after}}}{F_{\text{before}}} = \frac{220 - 0}{220} = 1.00
$$

Line-churn statistics across the `21` non-report files are:

$$
\Delta L = L_{\text{added}} - L_{\text{deleted}} = 3202 - 2924 = 278
$$

Floating-point equality in `IfConditionEvaluator::numbers_equal` avoids direct `==` comparison (`MISRA-M23-029`) via the exact total-order equivalence:

$$
\text{numbers\_equal}(x, y) \iff \neg\text{isnan}(x) \land \neg\text{isnan}(y) \land \neg(x < y) \land \neg(y < x)
$$

## 4. Quantitative Findings and Visualisations

```mermaid
xychart-beta
    title "Total Line Churn by Subsystem (LOC)"
    x-axis ["include", "tests", "models", "src", "(root)", "tools"]
    y-axis "Changed Lines" 0 --> 6000
    bar [5942, 110, 32, 24, 16, 2]
```

| Subsystem | Files | Added | Deleted | Total Churn |
| :--- | ---: | ---: | ---: | ---: |
| `include` | 12 | +3107 | -2835 | 5942 |
| `tests` | 3 | +55 | -55 | 110 |
| `models` | 1 | +16 | -16 | 32 |
| `src` | 1 | +12 | -12 | 24 |
| `(root)` | 3 | +11 | -5 | 16 |
| `tools` | 1 | +1 | -1 | 2 |

## 5. Verification Evidence

All verification gates passed with exit code `0` on the local host:

| Command | Exit Code | Key Result |
| :--- | ---: | :--- |
| `CCACHE_DISABLE=1 make test` | `0` | Fixed-point self-hosting `Makefile` verified; `49/49` host tests passed (`3.85 s` total test time) |
| `python3 tools/vanguard/vanguard.py format .` | `0` | `18` C++23 files match `.clang-format` |
| `python3 tools/vanguard/vanguard.py dag .` | `0` | `ModuleDagSpec` include isolation verified |
| `python3 tools/vanguard/vanguard.py code-standards .` | `0` | `cpp=14`, `cpp23_exemptions=0`, `findings=0` |
| `python3 tools/vanguard/vanguard.py doxygen . build` | `0` | `153` HTML files, `67` XML files, `445` declarations `100%` documented |
| `python3 tools/vanguard/vanguard.py ste100 . build` | `0` | `26` files, `2717` sentences checked in `ASD-STE100` British English |
| `CCACHE_DISABLE=1 python3 tools/vanguard/vanguard.py test-matrix . build` | `0` | `profile=cli_tool`, `gates=13`, `categories=11/11`, `waivers=0` |
| `syster` `SysML` v2 validation | `0` | `8` files validated cleanly |
| `ABI`, `@NormativeRef`, zero-orphan, and proof hygiene | `0` | `26/26` requirements cited, `14` files traced, `0` orphans, `26` `SMT` scripts, `1` `TLA+` spec |

## 6. Risks, Limitations, and Trade-Offs

- **Toolchain Lock Host Pin:** Upstream `verification/toolchain.lock` (`dbcacb5`) pins a different host's `syster` SHA-256 (`e8993d3d...`), `python3.13` `libz3.so`, and `TLC 2.19`, whereas this machine holds `syster` (`73f51251...`), `python3.14`, and `TLC 2026.12.16.022133`. The lock file was left untouched to preserve upstream pins.
- **Granularity Fan-Out:** Splitting `project_model.hpp` into four headers increased `max_components_per_leaf` from `2` to `4` in `vanguard.toml` so `SysML` `component` bindings remain truthful without introducing synthetic requirement splits.
- **Rollback Strategy:** All splits keep existing `#include` entry points (`project_model.hpp`, `script_evaluator.hpp`, `makefile_generator.hpp`) intact and preserve public APIs and `CLI` flags, so reverting this commit restores the prior `6e66e35` baseline directly.
