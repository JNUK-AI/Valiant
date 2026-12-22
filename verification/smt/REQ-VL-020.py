"""REQ-VL-020: Missing required packages or programs fail immediately with diagnostics."""

import z3

is_required = z3.Bool("is_required")
is_found = z3.Bool("is_found")
accepted = z3.Bool("accepted")

domain = z3.And(
    accepted == z3.Or(z3.Not(is_required), is_found),
)
claim = z3.Implies(accepted, z3.Or(z3.Not(is_required), is_found))
witness = z3.And(is_required, is_found, accepted)
mutant = z3.And(is_required, z3.Not(is_found))
