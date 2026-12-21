# Valiant Trusted Computing Base

This document defines the Trusted Computing Base (`TCB`) boundary for `Valiant`.

## External Trusted Components

`Valiant` trusts these external components during build and verification runs:

- The `C++23` compiler toolchain, standard library, and `POSIX.1-2024` `make` utility.
- The host `OS` kernel, filesystem operations, and process exit codes.
- `syster` (`0.5.1-alpha`) for `SysML` v2 model validation.
- `Z3` (`4.13.4`) for `SMT` obligation checking.
- OpenJDK and `TLC` (`2026.12.16.022133`) for `TLA+` state-space model checking.

## Internal Trusted Files

This repository file forms the thin `CLI` I/O boundary outside the verified header libraries:

- TCB_FILE: `src/cli/main.cpp` — Thin `CLI` entry point that reads `CMakeLists.txt`, runs all three phases, and writes `Makefile`.

## Known Soundness Limits

`Valiant` verifies `SysML` v2 models, `SMT` obligations, `TLA+` pipeline invariants, host tests, and sanitizer runs.
This suite does not produce a machine-checked proof of the `C++23` compiler or host `OS` kernel.
