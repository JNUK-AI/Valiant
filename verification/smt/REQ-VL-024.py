"""REQ-VL-024: Test names stay unique and imported links resolve in the registry."""

import z3

test_count = z3.Int("test_count")
unique_test_count = z3.Int("unique_test_count")
imported_link_resolved = z3.Bool("imported_link_resolved")
accepted = z3.Bool("accepted")

domain = z3.And(
    test_count >= 0,
    unique_test_count >= 0,
    unique_test_count <= test_count,
    accepted == z3.And(test_count == unique_test_count, imported_link_resolved),
)
claim = z3.Implies(accepted, z3.And(test_count == unique_test_count, imported_link_resolved))
witness = z3.And(accepted, test_count == 4, imported_link_resolved)
mutant = z3.Or(test_count != unique_test_count, z3.Not(imported_link_resolved))
