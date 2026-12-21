"""REQ-VL-008: Distinct targets in a project cannot share the same target name."""

import z3

t1_id = z3.Int("t1_id")
t2_id = z3.Int("t2_id")
insert_t2_ok = z3.Bool("insert_t2_ok")
target_count = z3.Int("target_count")
unique_count = z3.Int("unique_count")

domain = z3.And(
    t1_id >= 0,
    t2_id >= 0,
    insert_t2_ok == (t1_id != t2_id),
    z3.If(
        insert_t2_ok,
        z3.And(target_count == 2, unique_count == 2),
        z3.And(target_count == 1, unique_count == 1),
    ),
)
claim = target_count == unique_count
witness = z3.And(t1_id == 1, t2_id == 2)
mutant = z3.And(insert_t2_ok, target_count == 2)
