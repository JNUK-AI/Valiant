"""REQ-VL-001: Grammar-conforming inputs terminate in AcceptEof without parser fault."""

import z3

eof_reached = z3.Bool("eof_reached")
open_parens = z3.Int("open_parens")
lex_error = z3.Bool("lex_error")
final_mode = z3.Int("final_mode")  # 0=TopLevel, 1=AcceptEof, 2=Faulted
has_exception = z3.Bool("has_exception")

domain = z3.And(
    open_parens >= 0,
    z3.If(
        z3.Or(lex_error, z3.Not(eof_reached), open_parens != 0),
        z3.And(final_mode == 2, has_exception),
        z3.And(final_mode == 1, z3.Not(has_exception)),
    ),
)
claim = z3.Implies(
    z3.And(eof_reached, open_parens == 0, z3.Not(lex_error)),
    z3.And(final_mode == 1, z3.Not(has_exception)),
)
witness = z3.And(eof_reached, open_parens == 0, z3.Not(lex_error))
mutant = z3.And(eof_reached, open_parens == 0)
