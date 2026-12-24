"""REQ-VL-016: Contained artefacts and distinct object paths stay under buildDir."""

import z3

is_abs_a = z3.Bool("is_abs_a")
is_abs_b = z3.Bool("is_abs_b")
seg_kind_a = z3.Int("seg_kind_a")  # 0=".."->"__up__", 1=normal, 2="__*"->"___*"
seg_kind_b = z3.Int("seg_kind_b")
stem_a = z3.Int("stem_a")
stem_b = z3.Int("stem_b")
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
has_interior_dotdot = z3.Bool("has_interior_dotdot")
has_unsafe_make_char = z3.Bool("has_unsafe_make_char")
artefact_contained = z3.Bool("artefact_contained")
duplicate_object_rejected = z3.Bool("duplicate_object_rejected")
accepted = z3.Bool("accepted")


def encode_token(tok):
    """Map target-name character class to prefix-free macro encoder tag."""
    return z3.If(
        tok == 0,
        10,
        z3.If(tok == 1, 21, z3.If(tok == 2, 22, z3.If(tok == 3, 23, 24))),
    )


def encode_object(is_abs, seg_kind, stem, ext):
    """Encode (root, escaped segment class, stem, ext) injectively."""
    root_tag = z3.If(is_abs, 1, 0)
    return ((root_tag * 4 + seg_kind) * 16 + stem) * 8 + ext


domain = z3.And(
    seg_kind_a >= 0,
    seg_kind_a <= 2,
    seg_kind_b >= 0,
    seg_kind_b <= 2,
    stem_a >= 0,
    stem_a <= 15,
    stem_b >= 0,
    stem_b <= 15,
    ext_a >= 0,
    ext_a <= 3,
    ext_b >= 0,
    ext_b <= 3,
    obj_a == encode_object(is_abs_a, seg_kind_a, stem_a, ext_a),
    obj_b == encode_object(is_abs_b, seg_kind_b, stem_b, ext_b),
    tok_a >= 0,
    tok_a <= 4,
    tok_b >= 0,
    tok_b <= 4,
    enc_a == encode_token(tok_a),
    enc_b == encode_token(tok_b),
    build_prefix_added,
    artefact_contained == z3.And(
        z3.Not(is_abs_artefact),
        z3.Not(has_parent_escape),
        z3.Not(has_interior_dotdot),
        z3.Not(has_unsafe_make_char),
    ),
    duplicate_object_rejected == (obj_a == obj_b),
    accepted == z3.And(artefact_contained, z3.Not(duplicate_object_rejected)),
)
claim = z3.Implies(
    accepted,
    z3.And(
        z3.Implies(source_is_relative, build_prefix_added),
        z3.Not(is_abs_artefact),
        z3.Not(has_parent_escape),
        z3.Not(has_interior_dotdot),
        z3.Not(has_unsafe_make_char),
        obj_a != obj_b,
        z3.Implies(tok_a != tok_b, enc_a != enc_b),
    ),
)
witness = z3.And(
    accepted,
    source_is_relative,
    is_abs_a,
    z3.Not(is_abs_b),
    seg_kind_a == 1,
    seg_kind_b == 1,
    stem_a == 3,
    stem_b == 3,
    ext_a == 0,
    ext_b == 0,
    tok_a == 1,
    tok_b == 2,
)
mutant = z3.Or(
    is_abs_artefact,
    has_parent_escape,
    has_interior_dotdot,
    has_unsafe_make_char,
    obj_a == obj_b,
    z3.And(tok_a != tok_b, enc_a == enc_b),
)
