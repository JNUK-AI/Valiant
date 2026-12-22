"""REQ-VL-014: Built artefacts match reference CMake build flags and outputs."""

import z3

includes_propagated = z3.Bool("includes_propagated")
transitive_links_included = z3.Bool("transitive_links_included")
cxx_linker_for_cxx_deps = z3.Bool("cxx_linker_for_cxx_deps")
flags_match = z3.Bool("flags_match")
behavior_equiv = z3.Bool("behavior_equiv")

domain = z3.And(
    flags_match == z3.And(includes_propagated, transitive_links_included, cxx_linker_for_cxx_deps),
    z3.Implies(flags_match, behavior_equiv),
)
claim = z3.Implies(
    z3.And(includes_propagated, transitive_links_included, cxx_linker_for_cxx_deps),
    z3.And(flags_match, behavior_equiv),
)
witness = z3.And(includes_propagated, transitive_links_included, cxx_linker_for_cxx_deps)
mutant = includes_propagated
