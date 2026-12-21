"""REQ-VL-015: Every linked internal library rule appears before its dependent rule."""

import z3

lib_topo_rank = z3.Int("lib_topo_rank")
consumer_topo_rank = z3.Int("consumer_topo_rank")
lib_emission_idx = z3.Int("lib_emission_idx")
consumer_emission_idx = z3.Int("consumer_emission_idx")

domain = z3.And(
    lib_topo_rank >= 0,
    consumer_topo_rank > lib_topo_rank,
    lib_emission_idx == lib_topo_rank,
    consumer_emission_idx == consumer_topo_rank,
)
claim = lib_emission_idx < consumer_emission_idx
witness = z3.And(lib_topo_rank == 0, consumer_topo_rank == 1)
mutant = z3.And(lib_emission_idx == 0, consumer_emission_idx == 1)
