"""REQ-VL-002: Every AST node keeps one-based line and column and bounded offset."""

import z3

n_newlines = z3.Int("n_newlines")
col_after_nl = z3.Int("col_after_nl")
input_length = z3.Int("input_length")
node_line = z3.Int("node_line")
node_column = z3.Int("node_column")
node_offset = z3.Int("node_offset")

domain = z3.And(
    n_newlines >= 0,
    col_after_nl >= 0,
    node_offset >= 0,
    input_length >= node_offset,
    node_line == 1 + n_newlines,
    node_column == 1 + col_after_nl,
)
claim = z3.And(node_line >= 1, node_column >= 1, node_offset <= input_length)
witness = z3.And(n_newlines == 2, col_after_nl == 4, node_offset == 12, input_length == 20)
mutant = z3.And(node_line >= 2, node_column >= 1, node_offset <= input_length)
