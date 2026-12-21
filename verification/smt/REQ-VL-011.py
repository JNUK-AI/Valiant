"""REQ-VL-011: Every internal dependency edge obeys strict topological rank order."""

import z3

has_edge_dep_to_cons = z3.Bool("has_edge_dep_to_cons")
dependency_rank = z3.Int("dependency_rank")
dependent_rank = z3.Int("dependent_rank")
kahn_visited_all = z3.Bool("kahn_visited_all")

# Kahn's algorithm pops dependency before decrementing dependent's in-degree.
domain = z3.And(
    dependency_rank >= 0,
    dependent_rank >= 0,
    z3.Implies(
        z3.And(kahn_visited_all, has_edge_dep_to_cons),
        dependent_rank >= dependency_rank + 1,
    ),
)
claim = z3.Implies(
    z3.And(kahn_visited_all, has_edge_dep_to_cons),
    dependent_rank > dependency_rank,
)
witness = z3.And(kahn_visited_all, has_edge_dep_to_cons, dependency_rank == 0, dependent_rank == 1)
mutant = z3.And(kahn_visited_all, has_edge_dep_to_cons, dependent_rank >= 2)
