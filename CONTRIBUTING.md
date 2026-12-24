# Contributing to Valiant

Follow [AGENTS.md](AGENTS.md), [ARCHITECTURE.md](ARCHITECTURE.md), and [README.md](README.md) when modifying Valiant.

## Development Loop

1. Update the governing requirement in `models/sysml/*.sysml` before editing C++23 code or proofs.
2. Add or update the `Z3` obligation under `verification/smt/` and tests under `tests/host/`.
3. Implement the smallest C++23 change under `include/valiant/` or `src/cli/` for that contract.
4. Run `make verify` and update documentation in the same change.

## Formal Verification

Keep one distinct `Z3` `SMT` module (`verification/smt/REQ-VL-XXX.py`) for every requirement. Match its module docstring to `proofScope` in `models/sysml/valiant_verification.sysml`.

Define four Boolean expressions in each module: `domain`, `claim`, `witness`, and `mutant`. Run each obligation with `tools/vanguard/verification/check_obligation.py` using the pinned interpreter in `verification/toolchain.lock`.

- `domain AND NOT claim` returns `unsat`.
- `domain AND claim AND witness` returns `sat`.
- `domain AND claim AND NOT mutant` returns `sat`.

Keep `verification/tla/ValiantPipeline.tla` and its `.cfg` file green under `TLC`. Set `VANGUARD_TOOLS_DIR` or link `.cache/verify-tools` to a provisioned tool cache. Run `python3 tools/vanguard/scripts/provision_tools.py --tools-dir .cache/verify-tools` to populate that cache.

## Documentation Conventions

### External Sources and Normative Citations

Cite every external standard, manual, or specification used for Valiant behaviour or validation. Include the issuing body, title, edition, clause, and link in `@NormativeRef` and adjacent docs.

Core Valiant specifications include the `CMake Language Manual`, `CMake Command Reference`, `CMake Buildsystem Manual`, `POSIX.1-2024`, and `OMG` `SysML` v2.

- State which rules Valiant enforces directly.
- State which features remain outside supported scope.
- Record trusted boundary assumptions in `verification/TCB.md`.
- Update citations in the same commit as behaviour changes.

### Prose and API Documentation

Write all Markdown documents, `SysML` blocks, and C++23 `///` comments in `ASD-STE100` British English with metric SI units.

- Limit descriptive sentences to 25 words and numbered steps to 20 words.
- Limit paragraphs to 6 sentences.
- Wrap specialised acronyms and identifiers in backticks.
- Avoid forbidden modals, passive auxiliaries, contractions, Latin abbreviations, and unapproved words.
- Document every C++23 declaration under `include/valiant/` with Doxygen `///` comments and `@satisfies REQ-VL-XXX`.
- Include `@brief`, `@tparam`, `@param`, and `@return` tags where applicable.

## Commit Conventions

Use Conventional Commits. Keep each commit focused on one change with matching model, code, tests, and documentation.

Write an imperative subject of 72 characters or fewer (`type(scope): summary` or `type: summary`).

```text
feat(parser): decode quoted escape sequences
fix(model): reject cyclic target dependencies
test(codegen): verify POSIX.1-2024 dry-run output
docs: explain submodule setup and commit hooks
feat(ast)!: change SourceLocation field layout
```

- Allowed types: `feat`, `fix`, `docs`, `test`, `refactor`, `perf`, `build`, `ci`, `style`, `chore`, `revert`.
- Recommended scopes: `ast`, `parser`, `model`, `codegen`, `cli`, `sysml`, `verify`.
- Separate the body from the subject with a blank line.
- Explain why the change matters and list affected `REQ-VL-XXX` IDs and verification evidence.
- For substantive commits, add a dated engineering report under `docs/reports/commits/` or include a justified `Report-Exempt:` trailer.
- For incompatible changes, add `!` before `:` and describe migration in a `BREAKING CHANGE:` footer.

## Local Git Setup

Run these commands once per clone to enable `.githooks/pre-commit`, `.githooks/commit-msg`, and `.gitmessage`:

```sh
git config --local core.hooksPath .githooks
git config --local commit.template .gitmessage
```

Inspect staged changes before every commit:

```sh
git diff --cached --check
git diff --cached --stat
git diff --cached
```

The hook accepts Git-generated merge, revert, and autosquash subjects.
