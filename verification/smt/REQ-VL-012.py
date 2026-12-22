"""REQ-VL-012: Each AST command is either supported or explicitly rejected."""

import z3

cmd_id = z3.Int("cmd_id")
num_supported = z3.Int("num_supported")
dispatched = z3.Bool("dispatched")
rejected = z3.Bool("rejected")

domain = z3.And(
    num_supported == 24,
    cmd_id >= 0,
    dispatched == (cmd_id < num_supported),
    rejected == z3.Not(dispatched),
)
claim = z3.Xor(dispatched, rejected)
witness = z3.And(cmd_id == 0, dispatched)
mutant = z3.And(cmd_id == 24, rejected)
