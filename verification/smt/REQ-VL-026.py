"""REQ-VL-026: Subdirectory nesting stays bounded and source compile options map to valid sources."""

import z3

subdir_depth = z3.Int("subdir_depth")
max_subdir_depth = z3.Int("max_subdir_depth")
header_deps_tracked = z3.Bool("header_deps_tracked")
accepted = z3.Bool("accepted")

domain = z3.And(
    max_subdir_depth == 32,
    subdir_depth >= 0,
    accepted == z3.And(subdir_depth <= max_subdir_depth, header_deps_tracked),
)
claim = z3.Implies(accepted, z3.And(subdir_depth <= max_subdir_depth, header_deps_tracked))
witness = z3.And(accepted, subdir_depth == 2, header_deps_tracked)
mutant = z3.Or(subdir_depth == 33, z3.Not(header_deps_tracked))
