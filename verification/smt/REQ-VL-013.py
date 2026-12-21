"""REQ-VL-013: Emitted Makefile starts with .POSIX: and passes make -n dry-run validation."""

import z3

emits_posix_line = z3.Bool("emits_posix_line")
emits_target_rules = z3.Bool("emits_target_rules")
emits_compile_rules = z3.Bool("emits_compile_rules")
emits_lifecycle = z3.Bool("emits_lifecycle")
all_prereqs_defined = z3.Bool("all_prereqs_defined")
dry_run_exit = z3.Int("dry_run_exit")

domain = z3.And(
    emits_posix_line,
    emits_target_rules,
    emits_compile_rules,
    emits_lifecycle,
    all_prereqs_defined == z3.And(emits_target_rules, emits_compile_rules),
    z3.If(z3.And(emits_posix_line, all_prereqs_defined, emits_lifecycle), dry_run_exit == 0, dry_run_exit == 2),
)
claim = z3.And(emits_posix_line, dry_run_exit == 0)
witness = z3.And(emits_posix_line, all_prereqs_defined)
mutant = z3.Not(all_prereqs_defined)
