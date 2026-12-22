"""REQ-VL-019: Include and function call depths stay within configured limits."""

import z3

include_depth = z3.Int("include_depth")
max_include_depth = z3.Int("max_include_depth")
call_depth = z3.Int("call_depth")
max_call_depth = z3.Int("max_call_depth")
accepted = z3.Bool("accepted")

domain = z3.And(
    max_include_depth == 32,
    max_call_depth == 64,
    include_depth >= 0,
    call_depth >= 0,
    accepted == z3.And(include_depth <= max_include_depth, call_depth <= max_call_depth),
)
claim = z3.Implies(accepted, z3.And(include_depth <= max_include_depth, call_depth <= max_call_depth))
witness = z3.And(accepted, include_depth == 1, call_depth == 2)
mutant = z3.And(accepted, include_depth == 33)
