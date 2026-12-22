# Valiant

**Valiant** is a formally verified C++23 build system for `POSIX.1-2024`. It reads a `CMakeLists.txt` subset and generates portable `POSIX.1-2024` Makefiles.

## Quick Start

Initialise the submodule and build Valiant with `POSIX.1-2024` `make`:

```bash
git submodule update --init --recursive
make
```

Valiant bootstraps itself and builds from its own `CMakeLists.txt` without `CMake`.

Install the `valiant` binary and C++23 headers under `PREFIX` (default `/usr/local`, with optional `DESTDIR` staging):

```bash
make install
make install DESTDIR=/tmp/stage PREFIX=/usr
```

Remove the binary and headers with `make uninstall`.

Generate a `Makefile` and build a `C`, `C++`, or `ASM` project:

```bash
./build/valiant -S path/to/project -B path/to/build
make -C path/to/build -n
make -C path/to/build
```

## CLI Options

- `-S <source_dir>`: Directory containing `CMakeLists.txt` (defaults to `.`).
- `-B <build_dir>`: Output directory for `Makefile` and `build/` artefacts (defaults to `.`).
- `-h`, `--help`: Print usage instructions and exit.

## Supported `CMake` Subset (`v1`)

| Command | Purpose |
| :--- | :--- |
| `cmake_minimum_required(VERSION x.y)` | Record the minimum required `CMake` version. |
| `project(name [VERSION v] [LANGUAGES ...])` | Set project name, version, and `C`/`CXX`/`ASM`/`NONE` languages. |
| `add_executable(name sources...)` | Define an executable target. |
| `add_library(name [STATIC\|SHARED] sources...)` | Define a static or shared library target. |
| `target_link_libraries(target PUBLIC\|PRIVATE libs...)` | Add internal target or external library links. |
| `target_include_directories(target PUBLIC\|PRIVATE dirs...)` | Add private or public include directories. |

Valiant compiles `.c`, `.cpp`, `.s`, and `.S` source files and supports quoted, unquoted, and bracket arguments. Out of scope for `v1`: `.cmake` scripts, control-flow commands, generator expressions, `find_package`, `FetchContent`, `install`/`export`, non-Make generators, and cross-compilation.

## Testing and Verification

Run the fixed-point bootstrap check and host test suite with `make test`:

```bash
make test
```

Run tests and all Vanguard verification gates (including the 11-discipline test matrix inside `sysml-verify`) with `make verify`:

```bash
make verify
```

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md): Three-phase pipeline, `SysML` v2 package map, module `DAG`, ABI refinement, and Vanguard gates.
- [AGENTS.md](AGENTS.md): Contributor rules, requirement ownership map, and verification commands.
- [CONTRIBUTING.md](CONTRIBUTING.md): Development loop, citation rules, `ASD-STE100` style rules, and commit conventions.
- [verification/TCB.md](verification/TCB.md): Trusted Computing Base boundary and soundness limits.

## Naming

Valiant honours `HMS` Valiant (1915), a *Queen Elizabeth*-class battleship and cornerstone of the Royal Navy battle fleet. The name conveys reliable, heavy-duty construction and suits a formally verified build system.
