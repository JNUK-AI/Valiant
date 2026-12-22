"""REQ-VL-025: Division by zero and invalid string or script inputs fail closed."""

import z3

divisor_is_zero = z3.Bool("divisor_is_zero")
valid_operation = z3.Bool("valid_operation")
accepted = z3.Bool("accepted")

domain = z3.And(
    accepted == z3.And(valid_operation, z3.Not(divisor_is_zero)),
)
claim = z3.Implies(accepted, z3.And(valid_operation, z3.Not(divisor_is_zero)))
witness = z3.And(valid_operation, z3.Not(divisor_is_zero), accepted)
mutant = z3.Or(divisor_is_zero, z3.Not(valid_operation))
