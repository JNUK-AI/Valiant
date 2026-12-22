"""REQ-VL-018: Variable lookup resolves the innermost active lexical binding."""

import z3

has_inner = z3.Bool("has_inner")
has_outer = z3.Bool("has_outer")
inner_val = z3.Int("inner_val")
outer_val = z3.Int("outer_val")
resolved = z3.Int("resolved")
resolved_from_inner = z3.Bool("resolved_from_inner")

domain = z3.And(
    resolved == z3.If(has_inner, inner_val, z3.If(has_outer, outer_val, 0)),
    resolved_from_inner == z3.And(has_inner, resolved == inner_val),
)
claim = z3.Implies(has_inner, resolved_from_inner)
witness = z3.And(has_inner, has_outer, inner_val != outer_val)
mutant = z3.And(has_inner, resolved == outer_val)
