# Engineering Report: Harden Safety And Verification

- **Date:** `2026-12-24`
- **Scope:** `25` non-report file(s), `+1119` / `-175` lines (`Delta = +944` LOC)

## 1. Executive Summary

This change resolves all non-CI findings from an external security and assurance assessment of `Valiant` across the `SysML` v2 models, `Z3` `SMT` specification obligations, `C++23` header libraries, `CLI`, documentation, licensing, and host test suites. We enforced conservative non-reserved target-name validation and build-directory artefact containment, replaced blocking sequential pipe reads with non-blocking `POSIX` `poll` multiplexing, added checked 64-bit integer arithmetic in `math(EXPR)`, forwarded configure-mode `-D` definitions, preserved source extensions with bijective macro prefix encoding, guarded multi-output custom commands with stamp files, added the root `MIT` `LICENSE`, and aligned verification claims and `TCB` soundness limits. Verification passed end-to-end under `make verify` with `49/49` passing host tests, `26/26` `Z3` `SMT` obligations, `TLC` `2.19` state-space model checking, `94.1%` line coverage, `98.3%` function coverage, `61.6%` branch coverage, `424/424` documented declarations, and `0` `MISRA` C++:2023 findings.

## 2. Architectural and Behavioural Analysis

```mermaid
flowchart LR
    Commit["Repository Diff"]
    S0["include (4 files, +497/-90)"]
    Commit --> S0
    S1["tests (2 files, +295/-4)"]
    Commit --> S1
    S2["verification (7 files, +242/-45)"]
    Commit --> S2
    S3["(root) (7 files, +64/-20)"]
    Commit --> S3
    S4["models (4 files, +19/-14)"]
    Commit --> S4
    S5["src (1 files, +2/-2)"]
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

- **Phase 2 Model and Subprocess Hardening:** `ProjectModelBuilder::is_valid_target_name` rejects empty, dot-prefixed, hyphen-prefixed, metacharacter-bearing, path-separator, and reserved lifecycle target names (`all`, `clean`, `test`, `install`, `uninstall`, `build`, `help`) across `add_executable`, `add_library`, and `add_custom_target`. `ProjectModelBuilder::build` now accepts configure-mode `-D` definitions and synchronises `CMAKE_CXX_STANDARD`, `CMAKE_CXX_EXTENSIONS`, and `CMAKE_C_STANDARD`. `HostDiscovery::execute_process` configures `O_NONBLOCK` on both pipe descriptors and drains `stdout` and `stderr` concurrently with `::poll()`, eliminating deadlock when `stderr` exceeds pipe capacity (`262 144 B` verified on both streams). `MathExprParser` parses unsigned magnitudes with `std::from_chars` and guards unary negation, addition, subtraction, multiplication, division, and modulo against signed 64-bit overflow and `INT64_MIN / -1`.
- **Phase 3 `Makefile` Containment and Emission Safety:** `MakefileGenerator::object_path_for` preserves source extensions (`.c.o`, `.cpp.o`) instead of stripping them. `macro_prefix` applies a prefix-free bijective encoding (`_` to `__`, `-` to `_d`, `+` to `_p`, `.` to `_t`, other bytes to `_xHH`) so distinct targets such as `a-b` and `a_b` never collide. `validate_project_paths` and `validate_custom_paths` verify artefact containment and `Make`-safe path characters fail-closed before emitting rules, and `shell_quote` wraps `-I`, link, `-c`, and `clean` recipe tokens. Multi-output `add_custom_command` entries emit a stamp target (`build/.stamps/cc_<idx>.stamp`) creating `$@.tmp` before recipe execution and renaming with `mv -f $@.tmp $@`, paired with `@test -e $@` output rules so parallel `make -j` runs the recipe once without side effects under `make -n`.
- **Specification, Proofs, Licensing, and Documentation:** `SysML` v2 requirements, constraints, and `proofScope` strings (`REQ-VL-008`, `REQ-VL-016`, `REQ-VL-022`, `REQ-VL-025`) reflect the hardened invariants. Operational `Z3` `SMT` encodings replaced tautological assumptions in `REQ-VL-008.py`, `REQ-VL-016.py`, `REQ-VL-020.py`, `REQ-VL-022.py`, and `REQ-VL-025.py`. Added the root `MIT` [LICENSE](../../../LICENSE), documented bootstrap prerequisites (including `GoogleTest`) and tool provisioning across `README.md`, `ARCHITECTURE.md`, `AGENTS.md`, and `CONTRIBUTING.md`, updated `verification/toolchain.lock` and `TLC` `2.19` in `verification/TCB.md`, and explicitly documented the design-level abstraction boundary between `Z3`/`TLC` models and `C++23` syntax trees.

## 3. Mathematical and Scientific Formulation

The prefix-free macro encoder $E : \Sigma^* \to \mathcal{A}^+$ maps every ASCII alphanumeric character to itself and every non-alphanumeric byte to a unique `_`-escaped token with no token forming a prefix of another, guaranteeing injectivity across distinct target names:

$$
\forall u, v \in \Sigma^*:\quad u \neq v \implies E(u) \neq E(v)
$$

Checked signed 64-bit arithmetic operates over the two's-complement domain $\mathbb{I}_{64} = [-2^{63}, 2^{63}-1]$. For multiplication of non-zero operands $a, b \in \mathbb{I}_{64}$ with result sign $s \in \{-1, +1\}$, unsigned magnitude arithmetic rejects overflow exactly when:

$$
|a| \cdot |b| > M(s), \qquad M(s) = \begin{cases} 2^{63} & \text{if } s = -1 \\ 2^{63} - 1 & \text{if } s = +1 \end{cases}
$$

For a multi-output custom command producing $k \ge 2$ outputs $O_0, \dots, O_{k-1}$ from dependencies $D$, creating `$@.tmp` before execution and renaming atomically to `stamp` after success preserves timestamp order and guarantees single invocation:

$$
\max_{d \in D} T(d) \le T(\text{stamp}) \le \min_{0 \le i < k} T(O_i), \qquad N_{\text{exec}} = 1
$$

$$
\Delta L = L_{\text{added}} - L_{\text{deleted}} = 1119 - 175 = 944
$$

$$
\mu_L = 51.76\ \text{LOC/file}, \qquad \sigma_L = 63.14\ \text{LOC/file}
$$

## 4. Quantitative Findings and Visualisations

![Subsystem diff profile for harden-safety-and-verification](figures/2026-12-24-harden-safety-and-verification-diff-profile.svg)

```mermaid
xychart-beta
    title "Total Line Churn by Subsystem (LOC)"
    x-axis ["include", "tests", "verification", "(root)", "models", "src"]
    y-axis "Changed Lines" 0 --> 590
    bar [587, 299, 287, 84, 33, 4]
```

| Subsystem | Files | Added | Deleted | Total Churn |
| :--- | ---: | ---: | ---: | ---: |
| `include` | 4 | +497 | -90 | 587 |
| `tests` | 2 | +295 | -4 | 299 |
| `verification` | 7 | +242 | -45 | 287 |
| `(root)` | 7 | +64 | -20 | 84 |
| `models` | 4 | +19 | -14 | 33 |
| `src` | 1 | +2 | -2 | 4 |

## 5. Verification Evidence

All local build, bootstrap, formal-verification, testing, coverage, sanitiser, and documentation gates exited with code `0`:

| Command | Exit Code | Key Result |
| :--- | ---: | :--- |
| `make clean && make && make test` | `0` | Self-hosting fixed point (`stage0.mk == Makefile`); `49/49` host tests passed (`10` Phase 1, `26` Phase 2, `13` Phase 3) |
| `make install` / `make uninstall` | `0` | Staged install and uninstall into `DESTDIR` succeeded cleanly |
| `vanguard.py format .` | `0` | `13` `C++23` files match `.clang-format` |
| `vanguard.py dag .` | `0` | `ModuleDagSpec` include isolation verified |
| `vanguard.py code-standards .` | `0` | `cpp=9`, `cpp23_exemptions=0`, `findings=0` |
| `vanguard.py doxygen . build` | `0` | `139` HTML, `58` XML, `424` declarations `100%` documented |
| `vanguard.py ste100 . build` | `0` | `21` files, `3240` sentences checked in `ASD-STE100` British English |
| `vanguard.py sysml-verify . build` | `0` | `toolchain.lock` (`3` tools), `syster` (`8` files, `0` warnings), `26/26` `Z3` `SMT`, `TLC` `2.19` (`0.773 s`), `280` symbols traced, `0` orphans |
| `vanguard.py test-matrix . build` | `0` | `13` gates, `11/11` categories, `0` waivers; lines `94.1%`, functions `98.3%`, branches `61.6%`; `libFuzzer` (`5000` runs) + `ASan+UBSan` passed |

## 6. Risks, Limitations, and Trade-Offs

- **Fail-Closed `Make` Path Character Set:** `validate_make_token` rejects whitespace, `$`, `#`, `:`, and control characters in `Make` target and prerequisite positions because `POSIX` `make` implementations parse those tokens inconsistently. Projects requiring spaces or `$` in source filenames remain outside supported scope.
- **Specification-to-Implementation Boundary:** The `Z3` `SMT` obligations and `TLA+` model verify design-level contracts rather than machine-extracted `C++23` syntax trees. Runtime property tests, `libFuzzer` runs, `ASan`, and `UBSan` test the implementation against those contracts, and `verification/TCB.md` records this limit explicitly.
- **Rollback Strategy:** All fixes are self-contained inside this commit with no external dependency additions; reverting this commit restores `ef4c159` cleanly.
