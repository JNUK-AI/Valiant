"""REQ-VL-005: Unescaped variable references remain textually intact after parsing."""

import z3

is_escaped_dollar = z3.Bool("is_escaped_dollar")
has_nonempty_name = z3.Bool("has_nonempty_name")
has_closing_brace = z3.Bool("has_closing_brace")
raw_len = z3.Int("raw_len")
emitted_len = z3.Int("emitted_len")

domain = z3.And(
    raw_len >= 4,
    z3.If(
        z3.And(z3.Not(is_escaped_dollar), has_nonempty_name, has_closing_brace),
        emitted_len == raw_len,
        emitted_len == raw_len - 1,
    ),
)
claim = z3.Implies(
    z3.And(z3.Not(is_escaped_dollar), has_nonempty_name, has_closing_brace),
    emitted_len == raw_len,
)
witness = z3.And(z3.Not(is_escaped_dollar), has_nonempty_name, has_closing_brace, raw_len == 7)
mutant = z3.And(z3.Not(is_escaped_dollar), has_closing_brace)
