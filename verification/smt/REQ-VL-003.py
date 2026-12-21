"""REQ-VL-003: Each parsed argument populates exactly one variant alternative."""

import z3

starts_bracket = z3.Bool("starts_bracket")
starts_quote = z3.Bool("starts_quote")
has_quoted = z3.Bool("has_quoted")
has_unquoted = z3.Bool("has_unquoted")
has_bracket = z3.Bool("has_bracket")

domain = z3.And(
    z3.Not(z3.And(starts_bracket, starts_quote)),
    has_bracket == starts_bracket,
    has_quoted == z3.And(z3.Not(starts_bracket), starts_quote),
    has_unquoted == z3.And(z3.Not(starts_bracket), z3.Not(starts_quote)),
)
claim = z3.Or(
    z3.And(has_quoted, z3.Not(has_unquoted), z3.Not(has_bracket)),
    z3.And(z3.Not(has_quoted), has_unquoted, z3.Not(has_bracket)),
    z3.And(z3.Not(has_quoted), z3.Not(has_unquoted), has_bracket),
)
witness = z3.And(starts_quote, z3.Not(starts_bracket))
mutant = z3.And(has_quoted, z3.Not(has_unquoted))
