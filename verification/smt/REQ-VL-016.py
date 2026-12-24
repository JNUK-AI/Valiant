"""REQ-VL-016: Contained artefacts and distinct object paths stay under buildDir."""

import z3

stem_id = z3.Int("stem_id")
ext_a = z3.Int("ext_a")
ext_b = z3.Int("ext_b")
obj_a = z3.Int("obj_a")
obj_b = z3.Int("obj_b")
tok_a = z3.Int("tok_a")
tok_b = z3.Int("tok_b")
enc_a = z3.Int("enc_a")
enc_b = z3.Int("enc_b")
source_is_relative = z3.Bool("source_is_relative")
build_prefix_added = z3.Bool("build_prefix_added")
is_abs_artefact = z3.Bool("is_abs_artefact")
has_parent_escape = z3.Bool("has_parent_escape")
has_unsafe_make_char = z3.Bool("has_unsafe_make_char")
artefact_contained = z3.Bool("artefact_contained")
accepted = z3.Bool("accepted")


def encode_token(tok):
    """Map target-name character class to prefix-free macro encoder tag."""
    return z3.If(
        tok == 0,
        10,
        z3.If(tok == 1, 21, z3.If(tok == 2, 22, z3.If(tok == 3, 23, 24))),
    )


domain = z3.And(
    stem_id >= 0,
    ext_a >= 0,
    ext_a <= 3,
    ext_b >= 0,
    ext_b <= 3,
    obj_a == stem_id * 8 + ext_a,
    obj_b == stem_id * 8 + ext_b,
    tok_a >= 0,
    tok_a <= 4,
    tok_b >= 0,
    tok_b <= 4,
    enc_a == encode_token(tok_a),
    enc_b == encode_token(tok_b),
    build_prefix_added,
    artefact_contained == z3.And(z3.Not(is_abs_artefact), z3.Not(has_parent_escape), z3.Not(has_unsafe_make_char)),
    accepted == artefact_contained,
)
claim = z3.Implies(
    accepted,
    z3.And(
        z3.Implies(source_is_relative, build_prefix_added),
        z3.Not(is_abs_artefact),
        z3.Not(has_parent_escape),
        z3.Not(has_unsafe_make_char),
        z3.Implies(ext_a != ext_b, obj_a != obj_b),
        z3.Implies(tok_a != tok_b, enc_a != enc_b),
    ),
)
witness = z3.And(accepted, source_is_relative, stem_id == 3, ext_a == 0, ext_b == 1, tok_a == 1, tok_b == 2)
mutant = z3.Or(
    is_abs_artefact,
    has_parent_escape,
    has_unsafe_make_char,
    z3.And(ext_a != ext_b, obj_a == obj_b),
    z3.And(tok_a != tok_b, enc_a == enc_b),
)
