"""REQ-VL-016: Object paths stay under build/<target>/ and sources resolve from buildDir."""

import z3

src_is_relative = z3.Bool("src_is_relative")
rebase_applied = z3.Bool("rebase_applied")
build_prefix_added = z3.Bool("build_prefix_added")
object_under_build_dir = z3.Bool("object_under_build_dir")
src_reachable_from_build = z3.Bool("src_reachable_from_build")

domain = z3.And(
    build_prefix_added,
    rebase_applied == src_is_relative,
    object_under_build_dir == build_prefix_added,
    src_reachable_from_build == z3.Or(z3.Not(src_is_relative), rebase_applied),
)
claim = z3.Implies(src_is_relative, z3.And(object_under_build_dir, src_reachable_from_build))
witness = z3.And(src_is_relative, rebase_applied)
mutant = src_is_relative
