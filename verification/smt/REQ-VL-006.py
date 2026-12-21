"""REQ-VL-006: Opening and closing bracket delimiters contain equal counts of equals signs."""

import z3

open_eq = z3.Int("open_eq")
close_eq = z3.Int("close_eq")
found_close = z3.Bool("found_close")
accepted = z3.Bool("accepted")

domain = z3.And(
    open_eq >= 0,
    close_eq >= 0,
    accepted == z3.And(found_close, open_eq == close_eq),
)
claim = z3.Implies(accepted, open_eq == close_eq)
witness = z3.And(accepted, open_eq == 2, close_eq == 2)
mutant = z3.And(accepted, open_eq == 0)
