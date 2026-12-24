"""REQ-VL-020: Missing required packages or programs fail immediately with diagnostics."""

import z3

is_required = z3.Bool("is_required")
found_on_host = z3.Bool("found_on_host")
notfound_bound = z3.Bool("notfound_bound")
diag_thrown = z3.Bool("diag_thrown")
accepted = z3.Bool("accepted")
pipe_cap = z3.Int("pipe_cap")
out_total = z3.Int("out_total")
err_total = z3.Int("err_total")
out_open = z3.Bool("out_open")
polls_both_fds = z3.Bool("polls_both_fds")
blocked_on_full_stderr = z3.Bool("blocked_on_full_stderr")

domain = z3.And(
    notfound_bound == z3.Not(found_on_host),
    diag_thrown == z3.And(is_required, notfound_bound),
    accepted == z3.Not(diag_thrown),
    pipe_cap == 65536,
    out_total >= 0,
    err_total >= 0,
    polls_both_fds,
    blocked_on_full_stderr == z3.And(z3.Not(polls_both_fds), err_total > pipe_cap, out_open),
)
claim = z3.Implies(
    accepted,
    z3.And(
        z3.Or(z3.Not(is_required), found_on_host),
        z3.Not(blocked_on_full_stderr),
    ),
)
witness = z3.And(is_required, found_on_host, accepted, out_total == 262144, err_total == 262144, out_open)
mutant = z3.Or(z3.And(is_required, z3.Not(found_on_host)), blocked_on_full_stderr)
