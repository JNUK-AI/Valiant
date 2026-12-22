"""REQ-VL-023: Enabled testing with registered tests emits a phony sequential test rule."""

import z3

testing_enabled = z3.Bool("testing_enabled")
registered_test_count = z3.Int("registered_test_count")
test_rule_emitted = z3.Bool("test_rule_emitted")
test_is_phony = z3.Bool("test_is_phony")

domain = z3.And(
    registered_test_count >= 0,
    test_rule_emitted == z3.And(testing_enabled, registered_test_count > 0),
    test_is_phony == test_rule_emitted,
)
claim = z3.Implies(
    z3.And(testing_enabled, registered_test_count > 0),
    z3.And(test_rule_emitted, test_is_phony),
)
witness = z3.And(testing_enabled, registered_test_count == 2, test_rule_emitted)
mutant = z3.And(testing_enabled, registered_test_count == 2, z3.Not(test_rule_emitted))
