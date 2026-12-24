# Engineering Report: Vanguard 6e66e35 Alignment

- **Date:** `2026-12-24`
- **Scope:** `20` non-report file(s), `+2332` / `-1760` lines (`Delta = +572` LOC)

## 1. Executive Summary

This change advances the `tools/vanguard` submodule from `40e5d24` to `6e66e35` and aligns Valiant strictly with all newly introduced Vanguard quality gates. We enabled Clean Code, `MISRA` C++:2023, Clang JSON-AST checks, directory-matched namespace enforcement, per-commit engineering report enforcement, per-file coverage floors, sanitiser suite completeness, and explicit solver resource caps in `vanguard.toml`, `.clang-format`, `.clang-tidy`, `Makefile`, and `.githooks/`. Refactoring all nine C++23 source files reduced static code-standards findings from `135` to `0` with `0` exemptions while preserving full self-hosting fixed-point behaviour, `42/42` passing host tests, `95.2%` line coverage, `62.8%` branch coverage, and `100%` Doxygen and `ASD-STE100` compliance.

## 2. Architectural and Behavioural Analysis

```mermaid
flowchart LR
    Commit["Repository Diff"]
    S0["include (7 files, +1882/-1557)"]
    Commit --> S0
    S1["src (1 files, +177/-93)"]
    Commit --> S1
    S2["tests (3 files, +140/-105)"]
    Commit --> S2
    S3["(root) (6 files, +118/-4)"]
    Commit --> S3
    S4[".githooks (2 files, +14/-0)"]
    Commit --> S4
    S5["tools (1 files, +1/-1)"]
    Commit --> S5
    Gate["Verification Gates"]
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
    participant Git as Git Hook or CI
    participant Gate as Vanguard Verification
    Dev->>Git: Stage changes and commit message
    Git->>Gate: Classify diff and validate report
    Gate-->>Git: PASS, EXEMPT, or FAIL verdict
    Git-->>Dev: Accept or block commit
```

To satisfy Clean Code and `MISRA` C++:2023 limits without altering external semantics or breaking the module `DAG` (`ast -> parser -> model -> codegen -> cli`), we encapsulated shared recursive interpreter state into `ProjectModelBuilder::EvalContext`, extracted `MakefileGenerator::EmitPaths` and `LinkTraversalState`, separated expression and condition parsers (`MathExprParser` and `IfConditionEvaluator`) inside `ScriptState`, eliminated `const_cast` in `HostDiscovery::execute_process`, completed the Rule of Five on `AstVisitor`, added an explicit `default:` branch in `MakefileGenerator::artifact_name`, and replaced all non-obvious `auto` declarations with explicit types.

## 3. Mathematical and Scientific Formulation

Every C++23 function $f \in \mathcal{F}$ across `include/valiant/` and `src/cli/` now satisfies the conjunctive Clean Code and `MISRA` C++:2023 invariant vector:

$$
\forall f \in \mathcal{F}: \quad L(f) \le 50 \;\land\; P(f) \le 5 \;\land\; D(f) \le 4 \;\land\; V(G_f) \le 12
$$

where $L(f)$ is body length in lines, $P(f)$ is parameter arity, $D(f)$ is maximum control-flow nesting depth, and $V(G_f) = E - N + 2$ is McCabe cyclomatic complexity. Over the `9` checked C++23 translation units and headers, the static finding count dropped from $F_{\text{before}} = 135$ to $F_{\text{after}} = 0$ with $E_{\text{exempt}} = 0$:

$$
R_{\text{remediation}} = \frac{F_{\text{before}} - F_{\text{after}}}{F_{\text{before}}} = \frac{135 - 0}{135} = 1.00
$$

Line-churn statistics across the `20` non-report files are:

$$
\Delta L = L_{\text{added}} - L_{\text{deleted}} = 2332 - 1760 = 572
$$

$$
\mu_L = 204.60\ \text{LOC/file}, \qquad \sigma_L = 383.04\ \text{LOC/file}
$$

Per-file coverage floors enforce $C_{\text{line}}(u) \ge 75.0\%$ and $C_{\text{branch}}(u) \ge 40.0\%$ for every header $u$ under `include/`, while requirement granularity remains bounded at $\max_{r} |\text{Sym}(r)| = 29 \le 32$.

## 4. Quantitative Findings and Visualisations

![Subsystem diff profile for vanguard-6e66e35-alignment](figures/2026-12-24-vanguard-6e66e35-alignment-diff-profile.svg)

```mermaid
xychart-beta
    title "Total Line Churn by Subsystem (LOC)"
    x-axis ["include", "src", "tests", "(root)", ".githooks", "tools"]
    y-axis "Changed Lines" 0 --> 3440
    bar [3439, 270, 245, 122, 14, 2]
```

| Subsystem | Files | Added | Deleted | Total Churn |
| :--- | ---: | ---: | ---: | ---: |
| `include` | 7 | +1882 | -1557 | 3439 |
| `src` | 1 | +177 | -93 | 270 |
| `tests` | 3 | +140 | -105 | 245 |
| `(root)` | 6 | +118 | -4 | 122 |
| `.githooks` | 2 | +14 | -0 | 14 |
| `tools` | 1 | +1 | -1 | 2 |

## 5. Verification Evidence

All local build, runtime, static-analysis, documentation, coverage, sanitiser, and traceability checks passed with exit code `0`:

| Command | Exit Code | Key Result |
| :--- | ---: | :--- |
| `make test` | `0` | Fixed-point self-hosting `Makefile` verified; `42/42` host tests passed (`2.51 s` test runtime) |
| `python3 tools/vanguard/vanguard.py format .` | `0` | `13` C++23 files match `.clang-format` |
| `python3 tools/vanguard/vanguard.py dag .` | `0` | `ModuleDagSpec` include isolation verified |
| `python3 tools/vanguard/vanguard.py code-standards .` | `0` | `cpp=9`, `cpp23_exemptions=0`, `findings=0` (`19 s`) |
| `python3 tools/vanguard/vanguard.py doxygen . build` | `0` | `405` declarations `100%` documented (`139` HTML, `58` XML) |
| `python3 tools/vanguard/vanguard.py ste100 . build` | `0` | `21` files, `3007` sentences checked in `ASD-STE100` British English |
| `python3 tools/vanguard/vanguard.py coverage . build` | `0` | Lines `95.2%`, functions `98.6%`, branches `62.8%`; all per-file floors passed |
| `python3 tools/vanguard/vanguard.py sanitisers . build` | `0` | `3/3` completeness verified; `libFuzzer` (`5000` runs) and `ASan+UBSan` suites passed |
| ABI, `@NormativeRef`, and zero-orphan audit | `0` | `26/26` requirements, `261` traced symbols, `0` orphans, `0` mismatches, max leaf `29` symbols |

## 6. Risks, Limitations, and Trade-Offs

- **Code Volume vs. Decomposition:** Splitting monolithic handlers into single-responsibility helpers increased total header size by `+572` lines (including full Doxygen `///` blocks and `@satisfies` tags), trading modest line growth for bounded cyclomatic complexity and zero `MISRA` C++:2023 exemptions.
- **Formal Solver Provisioning:** `sysml-verify` requires a provisioned `VANGUARD_TOOLS_DIR` (`.cache/verify-tools`) containing pinned `syster`, `Z3`, and `TLC` binaries; environments without that cache run `sysml-verify` after provisioning via `tools/vanguard/scripts/provision_tools.py`.
- **Rollback Strategy:** All structural refactors preserve public C++23 APIs, `CLI` flags, and `SysML` ABI contracts, so reverting this single commit restores the prior `40e5d24` baseline cleanly without migration steps.
