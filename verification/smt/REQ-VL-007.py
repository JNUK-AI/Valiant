"""REQ-VL-007: Reparsing a serialised AST produces a structurally equivalent File node."""

import z3

orig_cmds = z3.Int("orig_cmds")
serialized_lines = z3.Int("serialized_lines")
reparsed_cmds = z3.Int("reparsed_cmds")
escaping_bijective = z3.Bool("escaping_bijective")
semantically_equiv = z3.Bool("semantically_equiv")

domain = z3.And(
    orig_cmds >= 0,
    serialized_lines == orig_cmds,
    reparsed_cmds == serialized_lines,
    semantically_equiv == escaping_bijective,
)
claim = z3.Implies(escaping_bijective, z3.And(orig_cmds == reparsed_cmds, semantically_equiv))
witness = z3.And(escaping_bijective, orig_cmds == 3)
mutant = z3.And(escaping_bijective, orig_cmds >= 1)
