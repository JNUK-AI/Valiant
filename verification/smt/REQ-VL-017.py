"""REQ-VL-017: Every target source file maps to an emitted POSIX.1-2024 object compile rule."""

import z3

ext_is_c = z3.Bool("ext_is_c")
ext_is_cpp = z3.Bool("ext_is_cpp")
ext_is_asm = z3.Bool("ext_is_asm")
supported_ext = z3.Bool("supported_ext")
emitted_c_rules = z3.Int("emitted_c_rules")
emitted_cpp_rules = z3.Int("emitted_cpp_rules")
emitted_asm_rules = z3.Int("emitted_asm_rules")

domain = z3.And(
    z3.Not(z3.And(ext_is_c, ext_is_cpp)),
    z3.Not(z3.And(ext_is_c, ext_is_asm)),
    z3.Not(z3.And(ext_is_cpp, ext_is_asm)),
    supported_ext == z3.Or(ext_is_c, ext_is_cpp, ext_is_asm),
    emitted_c_rules == z3.If(ext_is_c, 1, 0),
    emitted_cpp_rules == z3.If(ext_is_cpp, 1, 0),
    emitted_asm_rules == z3.If(ext_is_asm, 1, 0),
)
claim = z3.Implies(supported_ext, (emitted_c_rules + emitted_cpp_rules + emitted_asm_rules) >= 1)
witness = z3.And(ext_is_asm, z3.Not(ext_is_c), z3.Not(ext_is_cpp))
mutant = z3.And(supported_ext, emitted_asm_rules == 1)
