![HMS Valiant (1915) banner](docs/assets/valiant-banner.webp)

# Valiant

**Valiant** is a formally modelled and extensively tested C++23 build system for `POSIX.1-2024`. It reads a `CMakeLists.txt` subset and generates portable `POSIX.1-2024` Makefiles.

## Prerequisites

- A `C++23` compiler toolchain (`c++`, `cc`, and `ar`) and a `POSIX.1-2024` `make` utility.
- System `GoogleTest` headers and libraries (`gtest`, `gtest_main`, and `pthread`), linked during the default `make` bootstrap in `CMakeLists.txt`.
- `Python` 3, `clang++` (`libFuzzer`, `ASan`, and `UBSan`), `g++` with `gcov`, `clang-format`, and `Doxygen` for quality gates.
- A provisioned `VANGUARD_TOOLS_DIR` cache containing `syster`, `Z3`, and `OpenJDK` with `TLC` for `sysml-verify`.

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
- `-E <command> [args...]`: Run built-in `remove [-f]` or `make_directory` utility commands.
- `-D<VAR>=<VAL>`: Define initial variables for project configuration or `-P` script execution.
- `-P <script>`: Execute a standalone `CMake` script without `Makefile` generation.
- `-h`, `--help`: Print usage instructions and exit.

## Supported `CMake` Subset

| Command | Purpose |
| :--- | :--- |
| `cmake_minimum_required(VERSION x.y)` | Record the minimum required `CMake` version. |
| `project(name [VERSION v] [LANGUAGES ...])` | Set project name, version, and `C`/`CXX`/`ASM`/`NONE` languages. |
| `add_executable(name sources...)` | Define an executable target. |
| `add_library(name [STATIC\|SHARED] sources...)` | Define a static or shared library target. |
| `target_link_libraries(target PUBLIC\|PRIVATE libs...)` | Add internal, imported, or external library links. |
| `target_include_directories(target PUBLIC\|PRIVATE dirs...)` | Add private or public include directories. |
| `target_compile_options(target PUBLIC\|PRIVATE flags...)` | Add private or public compiler flags. |
| `target_compile_features`, `set_source_files_properties` | Record language standard features and per-source compile options. |
| `set`, `list`, `string`, `math`, `message`, `get_filename_component` | Manage lexical variables, lists, strings, arithmetic, logs, and paths. |
| `function`, `foreach`, `if`, `cmake_parse_arguments`, `include`, `add_subdirectory`, `option` | Execute bounded functions, loops, branches, scripts, and subdirectories. |
| `add_custom_command`, `add_custom_target` | Model and emit quoted custom build rules. |
| `find_package`, `find_program` | Resolve `GTest`, `Python3`, and host executables fail-closed. |
| `configure_file`, `execute_process`, `file(MAKE_DIRECTORY\|READ\|WRITE)` | Configure templates, run subprocesses, and read or write files. |
| `enable_testing`, `add_test` | Emit a sequential phony `test` rule. |

Valiant compiles `.c`, `.cpp`, `.s`, and `.S` source files and supports quoted, unquoted, and bracket arguments. Out of scope: general generator expressions, `FetchContent`, `install`/`export`, non-Make generators, and cross-compilation.

## Testing and Verification

Run the fixed-point bootstrap check and host test suite with `make test`:

```bash
make test
```

Run tests and all Vanguard verification gates (including the 11-discipline test matrix inside `sysml-verify`) with `make verify`:

```bash
make verify
```

Provision the pinned verification tools (`syster`, `Z3`, and `TLC`) into `.cache/verify-tools` once per clone:

```bash
python3 tools/vanguard/scripts/provision_tools.py --tools-dir .cache/verify-tools
```

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md): Three-phase pipeline, `SysML` v2 package map, module `DAG`, ABI refinement, and Vanguard gates.
- [AGENTS.md](AGENTS.md): Contributor rules, requirement ownership map, and verification commands.
- [CONTRIBUTING.md](CONTRIBUTING.md): Development loop, citation rules, `ASD-STE100` style rules, and commit conventions.
- [verification/TCB.md](verification/TCB.md): Trusted Computing Base boundary and soundness limits.

## Naming

Valiant honours `HMS` Valiant (1915), a *Queen Elizabeth*-class battleship and cornerstone of the Royal Navy battle fleet. The name conveys reliable, heavy-duty construction and suits a high-assurance build system.

## Licence

Valiant uses the `MIT` Licence. See [LICENSE](LICENSE) for the full licence terms.
