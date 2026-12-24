"""REQ-VL-008: Registered target names stay unique, non-reserved, and syntactically safe."""

import z3

t1_id = z3.Int("t1_id")
t2_id = z3.Int("t2_id")
name_len = z3.Int("name_len")
valid_start_char = z3.Bool("valid_start_char")
allowed_charset = z3.Bool("allowed_charset")
has_path_sep = z3.Bool("has_path_sep")
is_dot_segment = z3.Bool("is_dot_segment")
is_reserved_lifecycle = z3.Bool("is_reserved_lifecycle")
name_valid = z3.Bool("name_valid")
insert_ok = z3.Bool("insert_ok")
target_count = z3.Int("target_count")
unique_count = z3.Int("unique_count")

domain = z3.And(
    t1_id >= 0,
    t2_id >= 0,
    name_len >= 0,
    z3.Implies(allowed_charset, z3.Not(has_path_sep)),
    z3.Implies(valid_start_char, z3.Not(is_dot_segment)),
    name_valid == z3.And(name_len >= 1, valid_start_char, allowed_charset, z3.Not(is_reserved_lifecycle)),
    insert_ok == z3.And(name_valid, t1_id != t2_id),
    z3.If(
        insert_ok,
        z3.And(target_count == 2, unique_count == 2),
        z3.And(target_count == 1, unique_count == 1),
    ),
)
claim = z3.Implies(
    insert_ok,
    z3.And(
        target_count == unique_count,
        z3.Not(has_path_sep),
        z3.Not(is_dot_segment),
        z3.Not(is_reserved_lifecycle),
    ),
)
witness = z3.And(insert_ok, t1_id == 1, t2_id == 2, name_len == 5)
mutant = z3.Or(has_path_sep, is_dot_segment, is_reserved_lifecycle, target_count != unique_count)
