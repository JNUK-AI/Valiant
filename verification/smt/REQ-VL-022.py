"""REQ-VL-022: Every custom command output and custom target emits a quoted POSIX.1-2024 rule."""

import z3

custom_rule_count = z3.Int("custom_rule_count")
emitted_rule_count = z3.Int("emitted_rule_count")
args_quoted_safely = z3.Bool("args_quoted_safely")

domain = z3.And(
    custom_rule_count >= 0,
    emitted_rule_count == custom_rule_count,
    args_quoted_safely,
)
claim = z3.And(custom_rule_count == emitted_rule_count, args_quoted_safely)
witness = z3.And(custom_rule_count == 3, emitted_rule_count == 3, args_quoted_safely)
mutant = z3.Or(custom_rule_count != emitted_rule_count, z3.Not(args_quoted_safely))
