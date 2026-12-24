"""REQ-VL-022: Custom rules emit quoted POSIX.1-2024 recipes and run multi-output commands once."""

import z3

custom_rule_count = z3.Int("custom_rule_count")
emitted_rule_count = z3.Int("emitted_rule_count")
raw_len = z3.Int("raw_len")
raw_dollars = z3.Int("raw_dollars")
raw_squotes = z3.Int("raw_squotes")
raw_unsafe_other = z3.Int("raw_unsafe_other")
fast_path = z3.Bool("fast_path")
emitted_dollars = z3.Int("emitted_dollars")
wrapped_single_quotes = z3.Bool("wrapped_single_quotes")
escaped_squotes = z3.Int("escaped_squotes")
unquoted_metachars = z3.Int("unquoted_metachars")
bare_make_dollars = z3.Int("bare_make_dollars")
output_count = z3.Int("output_count")
uses_stamp = z3.Bool("uses_stamp")
stamp_exists = z3.Bool("stamp_exists")
dep_newer_than_stamp = z3.Bool("dep_newer_than_stamp")
any_output_missing = z3.Bool("any_output_missing")
force_sentinel = z3.Bool("force_sentinel")
needs_rebuild = z3.Bool("needs_rebuild")
recipe_runs = z3.Int("recipe_runs")

domain = z3.And(
    custom_rule_count >= 0,
    emitted_rule_count == custom_rule_count,
    raw_len >= 0,
    raw_dollars >= 0,
    raw_squotes >= 0,
    raw_unsafe_other >= 0,
    raw_dollars + raw_squotes + raw_unsafe_other <= raw_len,
    fast_path == z3.And(raw_len > 0, raw_dollars == 0, raw_squotes == 0, raw_unsafe_other == 0),
    emitted_dollars == 2 * raw_dollars,
    wrapped_single_quotes == z3.Not(fast_path),
    escaped_squotes == z3.If(fast_path, 0, raw_squotes),
    unquoted_metachars == z3.If(fast_path, raw_dollars + raw_squotes + raw_unsafe_other, raw_squotes - escaped_squotes),
    bare_make_dollars == emitted_dollars - 2 * raw_dollars,
    output_count >= 1,
    uses_stamp == (output_count > 1),
    force_sentinel == z3.And(uses_stamp, any_output_missing),
    needs_rebuild == z3.Or(
        z3.Not(stamp_exists),
        dep_newer_than_stamp,
        z3.If(uses_stamp, force_sentinel, any_output_missing),
    ),
    recipe_runs == z3.If(needs_rebuild, z3.If(uses_stamp, 1, output_count), 0),
)
claim = z3.And(
    custom_rule_count == emitted_rule_count,
    unquoted_metachars == 0,
    bare_make_dollars == 0,
    z3.Or(fast_path, wrapped_single_quotes),
    recipe_runs <= 1,
    z3.Implies(any_output_missing, recipe_runs == 1),
    z3.Implies(dep_newer_than_stamp, recipe_runs == 1),
)
witness = z3.And(
    custom_rule_count == 2,
    raw_len == 12,
    raw_dollars == 1,
    raw_squotes == 1,
    raw_unsafe_other == 2,
    output_count == 3,
    stamp_exists,
    any_output_missing,
    z3.Not(dep_newer_than_stamp),
)
mutant = z3.Or(
    custom_rule_count != emitted_rule_count,
    unquoted_metachars > 0,
    bare_make_dollars > 0,
    recipe_runs > 1,
    z3.And(any_output_missing, recipe_runs == 0),
    z3.And(dep_newer_than_stamp, recipe_runs == 0),
)
