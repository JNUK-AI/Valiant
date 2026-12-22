"""REQ-VL-021: Custom outputs and custom targets have unique names across the project."""

import z3

output_count = z3.Int("output_count")
unique_output_count = z3.Int("unique_output_count")
has_target_collision = z3.Bool("has_target_collision")
accepted = z3.Bool("accepted")

domain = z3.And(
    output_count >= 0,
    unique_output_count >= 0,
    unique_output_count <= output_count,
    accepted == z3.And(output_count == unique_output_count, z3.Not(has_target_collision)),
)
claim = z3.Implies(accepted, z3.And(output_count == unique_output_count, z3.Not(has_target_collision)))
witness = z3.And(accepted, output_count == 2)
mutant = z3.Or(output_count != unique_output_count, has_target_collision)
