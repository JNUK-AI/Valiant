"""REQ-VL-004: Known escapes decode deterministically and invalid alphanumeric escapes fail."""

import z3

is_trn_semi = z3.Bool("is_trn_semi")
is_alnum = z3.Bool("is_alnum")
accepted = z3.Bool("accepted")
decoded_code = z3.Int("decoded_code")

domain = z3.And(
    z3.Implies(is_trn_semi, z3.And(accepted, decoded_code > 0)),
    z3.Implies(z3.And(z3.Not(is_trn_semi), is_alnum), z3.And(z3.Not(accepted), decoded_code == -1)),
    z3.Implies(z3.And(z3.Not(is_trn_semi), z3.Not(is_alnum)), z3.And(accepted, decoded_code >= 0)),
)
claim = accepted == z3.Or(is_trn_semi, z3.Not(is_alnum))
witness = z3.And(is_trn_semi, accepted)
mutant = z3.Not(is_alnum)
