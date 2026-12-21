"""REQ-VL-009: Target property commands reference an already registered target."""

import z3

registered_id = z3.Int("registered_id")
queried_id = z3.Int("queried_id")
find_target_non_null = z3.Bool("find_target_non_null")
command_accepted = z3.Bool("command_accepted")

domain = z3.And(
    registered_id >= 0,
    queried_id >= 0,
    find_target_non_null == (queried_id == registered_id),
    command_accepted == find_target_non_null,
)
claim = z3.Implies(command_accepted, queried_id == registered_id)
witness = z3.And(registered_id == 5, queried_id == 5)
mutant = z3.And(command_accepted, registered_id == 0)
