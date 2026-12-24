# Valiant Trusted Computing Base

This document defines the Trusted Computing Base (`TCB`) boundary for `Valiant`.

## External Trusted Components

`Valiant` trusts these external components during build and verification runs:

- The `C++23` compiler toolchain, standard library, and `POSIX.1-2024` `make` utility.
- The host `OS` kernel, filesystem operations, and process exit codes.
- `syster` (`0.5.1-alpha`) for `SysML` v2 model validation.
- `Z3` (`4.13.4`) for `SMT` obligation checking.
- OpenJDK and `TLC` (`2.19`) for `TLA+` state-space model checking.

## Internal Trusted Files

This repository file forms the thin `CLI` I/O boundary outside the modelled header libraries:

- TCB_FILE: `src/cli/main.cpp` — Thin `CLI` entry point for pipeline execution, `-D` definitions, `-E` utilities, and `-P` script mode.

## Known Soundness Limits

`Valiant` checks `SysML` v2 models, `Z3` `SMT` specification obligations, `TLA+` pipeline invariants, host tests, and sanitiser runs.
The `Z3` obligations and `TLA+` model verify design-level contracts rather than machine-extracted `C++23` syntax trees.
No mechanical refinement proof connects the `Python` `SMT` encodings directly to the `C++23` header implementation.
Runtime property tests, `libFuzzer` targets, `ASan`, and `UBSan` test the `C++23` code against those modelled contracts.
This suite also trusts the `C++23` compiler toolchain and the host `OS` kernel without machine-checked proofs.
