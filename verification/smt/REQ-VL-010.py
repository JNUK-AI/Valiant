"""REQ-VL-010: Every declared source path exists on disk or is marked generated."""

import z3

exists_on_disk = z3.Bool("exists_on_disk")
in_generated_set = z3.Bool("in_generated_set")
verify_throws = z3.Bool("verify_throws")
target_accepted = z3.Bool("target_accepted")

domain = z3.And(
    verify_throws == z3.And(z3.Not(exists_on_disk), z3.Not(in_generated_set)),
    target_accepted == z3.Not(verify_throws),
)
claim = z3.Implies(target_accepted, z3.Or(exists_on_disk, in_generated_set))
witness = z3.And(exists_on_disk, z3.Not(in_generated_set))
mutant = z3.And(target_accepted, in_generated_set)
