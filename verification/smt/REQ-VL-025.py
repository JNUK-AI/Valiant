"""REQ-VL-025: Arithmetic overflow, division by zero, and invalid string or script inputs fail closed."""

import z3

INT64_MIN = -(2**63)
INT64_MAX = 2**63 - 1

op = z3.Int("op")  # 0=add, 1=sub, 2=mul, 3=div, 4=neg
lhs = z3.Int("lhs")
rhs = z3.Int("rhs")
valid_string_or_script = z3.Bool("valid_string_or_script")
add_sub_ok = z3.Bool("add_sub_ok")
mul_ok = z3.Bool("mul_ok")
div_ok = z3.Bool("div_ok")
neg_ok = z3.Bool("neg_ok")
guard_ok = z3.Bool("guard_ok")
accepted = z3.Bool("accepted")
math_res = z3.Int("math_res")

domain = z3.And(
    op >= 0,
    op <= 4,
    lhs >= INT64_MIN,
    lhs <= INT64_MAX,
    rhs >= INT64_MIN,
    rhs <= INT64_MAX,
    add_sub_ok == z3.If(
        op == 0,
        z3.And(lhs + rhs >= INT64_MIN, lhs + rhs <= INT64_MAX),
        z3.And(lhs - rhs >= INT64_MIN, lhs - rhs <= INT64_MAX),
    ),
    mul_ok == z3.And(
        z3.Not(z3.And(lhs == -1, rhs == INT64_MIN)),
        z3.Not(z3.And(rhs == -1, lhs == INT64_MIN)),
        lhs * rhs >= INT64_MIN,
        lhs * rhs <= INT64_MAX,
    ),
    div_ok == z3.And(rhs != 0, z3.Not(z3.And(lhs == INT64_MIN, rhs == -1))),
    neg_ok == (lhs != INT64_MIN),
    guard_ok == z3.If(
        op <= 1,
        add_sub_ok,
        z3.If(op == 2, mul_ok, z3.If(op == 3, div_ok, neg_ok)),
    ),
    math_res == z3.If(
        op == 0,
        lhs + rhs,
        z3.If(
            op == 1,
            lhs - rhs,
            z3.If(
                op == 2,
                lhs * rhs,
                z3.If(op == 3, z3.If(rhs != 0, lhs / rhs, 0), -lhs),
            ),
        ),
    ),
    accepted == z3.And(valid_string_or_script, guard_ok),
)
claim = z3.Implies(
    accepted,
    z3.And(
        valid_string_or_script,
        z3.Implies(op == 3, z3.And(rhs != 0, z3.Not(z3.And(lhs == INT64_MIN, rhs == -1)))),
        z3.Implies(op == 4, lhs != INT64_MIN),
        math_res >= INT64_MIN,
        math_res <= INT64_MAX,
    ),
)
witness = z3.And(valid_string_or_script, op == 0, lhs == 40, rhs == 2, accepted)
mutant = z3.Or(
    z3.And(op == 3, rhs == 0),
    z3.And(op == 3, lhs == INT64_MIN, rhs == -1),
    z3.And(op == 4, lhs == INT64_MIN),
    z3.Not(valid_string_or_script),
)
