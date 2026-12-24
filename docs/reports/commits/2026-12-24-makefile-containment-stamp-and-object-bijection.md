# Engineering Report: Makefile Containment Stamp And Object Bijection

- **Date:** `2026-12-24`
- **Scope:** `5` non-report file(s), `+319` / `-75` lines (`Delta = +244` LOC)

## 1. Executive Summary

This follow-up fix closes three remaining Phase 3 `MakefileGenerator` defects identified after commit `dbcacb5`: interior `..` custom-output escapes bypassing containment checks, deleted stamped outputs failing `@test -e $@` instead of regenerating, and object-path collisions between absolute, relative, and `__`-prefixed source paths. We normalised paths before `lexically_relative`, rejected every `.` and `..` component in `is_contained_rel_path`, added `POSIX.1-2024` `!=` `.valiant_force` probes on multi-output stamp targets, implemented injective `__abs__` and `___` object-path encoding with explicit duplicate-object rejection, strengthened `REQ-VL-016.py` and `REQ-VL-022.py`, and expanded Phase 3 regression tests. Full `make verify` passed with `49/49` host tests, `26/26` `Z3` `SMT` obligations, `TLC` `2.19` (`0.702 s`), `93.7%` line coverage, `429/429` documented declarations, `285` traced symbols, `0` orphans, and `0` `MISRA` C++:2023 findings.

## 2. Architectural and Behavioural Analysis

```mermaid
flowchart LR
    Commit["Repository Diff"]
    S0["include (1 files, +141/-42)"]
    Commit --> S0
    S1["tests (1 files, +106/-20)"]
    Commit --> S1
    S2["verification (2 files, +70/-11)"]
    Commit --> S2
    S3["(root) (1 files, +2/-2)"]
    Commit --> S3
    Gate["Verification Gates"]
    S0 --> Gate
    S1 --> Gate
    S2 --> Gate
    S3 --> Gate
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

- **Lexical Normalisation and Component Containment:** `MakefileGenerator::generate` normalises `abs_src` and `abs_build` with `lexically_normal()`. Both `rebase_path` and `normalize_make_path` normalise input paths before calling `lexically_relative`, and `normalize_make_path` also normalises the resulting relative path. `has_dot_or_parent_segment` inspects every path component, so `is_contained_rel_path` rejects `.`, `..`, `gen/../../escape.txt`, leading or trailing slashes, `Makefile`, and `build/...` paths fail-closed.
- **Missing-Output Stamp Invalidation (`POSIX.1-2024` `!=`):** Multi-output custom commands emit `VALIANT_CC_<idx>_FORCE != (test -e ... && ...) || printf '.valiant_force'` and list `$(VALIANT_CC_<idx>_FORCE)` as a prerequisite of `build/.stamps/cc_<idx>.stamp`. When all outputs exist, the macro expands empty so incremental `make` stays a no-op; when any output is missing, `.PHONY` target `.valiant_force` forces the stamp recipe to regenerate once even under parallel `make -j`. Under `make -n`, `!=` runs only read-only `test -e` checks.
- **Injective Object Paths and Duplicate Rejection:** `object_path_for` places absolute paths under `__abs__` (with `__root_<enc>` for non-empty Windows-style root names) and escapes any segment starting with `__` via `encode_object_segment` (`..` to `__up__`, `__*` to `___*`). `validate_single_target_paths` tracks `seen_objects` per target and rejects duplicate object paths with `file:line:col` diagnostics.

## 3. Mathematical and Scientific Formulation

Let $\mathcal{P}$ denote the domain of lexically normalised source paths split into a root discriminator $r(p) \in \{\text{rel}, \text{abs}\}$ and a sequence of non-empty segments $(s_1, \dots, s_m)$ with $s_i \neq \text{``.''}$. The encoder $\phi : \mathcal{P} \to \mathcal{O}$ prepends `__abs__` when $r(p) = \text{abs}$ and maps each segment by:

$$
e(s) = \begin{cases}
\texttt{\_\_up\_\_} & \text{if } s = \texttt{..} \\
\texttt{\_} \mathbin{\Vert} s & \text{if } s \text{ starts with } \texttt{\_\_} \\
s & \text{otherwise}
\end{cases}
$$

Because $e$ is injective and no relative normal segment equals `__abs__` after escaping, distinct normalised paths map to disjoint object trees:

$$
\forall p, q \in \mathcal{P}:\quad p \neq q \implies \phi(p) \neq \phi(q)
$$

For a multi-output custom command with normalised outputs $O_0, \dots, O_{k-1}$ ($k \ge 2$) and stamp $S$, the `POSIX.1-2024` `!=` force predicate $F$ triggers a single rebuild whenever any output is absent:

$$
F = \neg \bigwedge_{i=0}^{k-1} \text{exists}(O_i), \qquad R_{\text{rebuild}} = \neg \text{exists}(S) \lor \left(\max_{d \in D} T(d) > T(S)\right) \lor F
$$

$$
\Delta L = L_{\text{added}} - L_{\text{deleted}} = 319 - 75 = 244
$$

$$
\mu_L = 78.80\ \text{LOC/file}, \qquad \sigma_L = 66.78\ \text{LOC/file}
$$

## 4. Quantitative Findings and Visualisations

![Subsystem diff profile for makefile-containment-stamp-and-object-bijection](figures/2026-12-24-makefile-containment-stamp-and-object-bijection-diff-profile.svg)

```mermaid
xychart-beta
    title "Total Line Churn by Subsystem (LOC)"
    x-axis ["include", "tests", "verification", "(root)"]
    y-axis "Changed Lines" 0 --> 190
    bar [183, 126, 81, 4]
```

| Subsystem | Files | Added | Deleted | Total Churn |
| :--- | ---: | ---: | ---: | ---: |
| `include` | 1 | +141 | -42 | 183 |
| `tests` | 1 | +106 | -20 | 126 |
| `verification` | 2 | +70 | -11 | 81 |
| `(root)` | 1 | +2 | -2 | 4 |

## 5. Verification Evidence

All local build, bootstrap, formal-verification, testing, coverage, sanitiser, and documentation gates exited with code `0`:

| Command | Exit Code | Key Result |
| :--- | ---: | :--- |
| `make clean && make && make verify` | `0` | Fixed point (`stage0.mk == Makefile`); `49/49` host tests passed (`10` Phase 1, `26` Phase 2, `13` Phase 3) |
| `vanguard.py format .` / `dag .` | `0` | `13` `C++23` files formatted; `ModuleDagSpec` include isolation verified |
| `vanguard.py code-standards .` | `0` | `cpp=9`, `cpp23_exemptions=0`, `findings=0` |
| `vanguard.py doxygen . build` | `0` | `139` HTML, `58` XML, `429` declarations `100%` documented |
| `vanguard.py sysml-verify . build` | `0` | `syster` (`8` files, `0` warnings), `26/26` `Z3` `SMT`, `TLC` `2.19` (`0.702 s`), `285` symbols traced, `0` orphans |
| `vanguard.py test-matrix . build` | `0` | `13` gates, `11/11` categories, `0` waivers; lines `93.7%`, functions `98.0%`, branches `61.3%`; `libFuzzer` (`5000` runs) + `ASan+UBSan` passed |

## 6. Risks, Limitations, and Trade-Offs

- **Shell Macro Portability:** Missing-output stamp invalidation relies on `POSIX.1-2024` `!=` shell macro assignment, matching Valiant's `.POSIX:` Issue 8 target (`:::=` immediate assignment). Legacy pre-Issue-8 `make` implementations without `!=` are outside supported scope.
- **Symlink Containment Boundary:** Path containment checks operate lexically after `weakly_canonical` on `source_dir` and `build_dir`; hostile pre-existing symlinks inside a build directory pointing outside remain part of the host filesystem trust boundary in `verification/TCB.md`.
- **Rollback Strategy:** This commit sits cleanly on top of published commit `dbcacb5` with no external dependencies or ABI changes, so reverting restores `dbcacb5` directly.
