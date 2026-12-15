"""Post-projection collision detection (design section 7).

After tokenizing, recasing, renames, and reserved-word/validity mangling, two
distinct wire names can collapse to one identifier. The IR's "no element-name
collisions" invariant guarantees nothing here, because these collisions are
induced by the projection. Each scope is checked in the convention the target
actually uses (the identifiers were already produced in it); every report
names the scope, the colliding wire names, and the shared identifier --
enough to write a targeted rename to resolve it.
"""

from __future__ import annotations

from gen.plates.model import ComplexPlate, EnumPlate, Plates, UnionPlate


# The most optional attributes an attribute set can hold.
_ATTRIBUTE_SET_MAX = 32


def run_checks(plates: Plates) -> list[str]:
    errors: list[str] = []
    if plates.target.variant_scope == "composed":
        _check_flat_namespace(plates, errors)
    else:
        _check_type_idents(plates, errors)
        _check_variants_per_type(plates, errors)
    _check_members(plates, errors)
    _check_template_reserved(plates, errors)
    _check_union_member_order(plates, errors)
    _check_attribute_sets(plates, errors)
    return errors


def _check_attribute_sets(plates: Plates, errors: list[str]) -> None:
    """A type marked attribute_set must fit the set, which records the
    attributes that are present in one 32-bit word."""
    for p in plates.complex_types:
        count = p.optional_attribute_count()
        if p.attribute_set and count > _ATTRIBUTE_SET_MAX:
            errors.append(
                f"attribute set too large: '{p.name.wire}' has {count} optional "
                f"attributes, and a set holds at most {_ATTRIBUTE_SET_MAX}"
            )


def _check_union_member_order(plates: Plates, errors: list[str]) -> None:
    """An open string member matches ANY input, so every union parser that
    tries members in schema order can never reach the members after it. A
    fact about union semantics, not about any language, so it gates here
    rather than in each target's templates."""
    for p in plates.value_types:
        if not isinstance(p, UnionPlate):
            continue
        for i, m in enumerate(p.members):
            open_member = m.ref is not None and m.ref.kind in (
                "primitive-string", "string"
            )
            if open_member and i != len(p.members) - 1:
                errors.append(
                    f"union '{p.name.wire}': member '{m.ref.wire}' matches any "
                    f"string, so the members after it are unreachable; it must "
                    f"be last"
                )


def _check_template_reserved(plates: Plates, errors: list[str]) -> None:
    """Names the target's TEMPLATES synthesize cannot be gated structurally,
    so the target declares them: [reserved] members (member identifiers its
    templates claim on every struct) and [reserved] type-suffixes
    (compositions appended to type identifiers, like a Child struct). A
    schema name landing on either must fail here, not as a confusing compile
    error in committed output."""
    reserved_members = set(plates.target.reserved_members)
    if reserved_members:
        for p in plates.complex_types:
            field_idents = [f.ident for f in p.fields]
            for member_list in (
                [m.ident for m in p.members],
                [m.ident for m in (p.all_members or [])],
                field_idents,
            ):
                for ident in member_list:
                    if ident in reserved_members:
                        errors.append(
                            f"member identifier '{ident}' in '{p.name.wire}' is "
                            f"reserved by the target's templates ([reserved] members); "
                            f"rename it"
                        )
    suffixes = plates.target.reserved_type_suffixes
    if suffixes:
        idents = {
            p.ident: p.name.wire
            for p in list(plates.value_types)
            + list(plates.complex_types)
            + list(plates.groups)
        }
        for ident, wire in idents.items():
            for suffix in suffixes:
                composed = ident + suffix
                if composed in idents:
                    errors.append(
                        f"type identifier collision: '{idents[composed]}' is named "
                        f"'{composed}', which the target's templates compose from "
                        f"'{wire}' + reserved suffix '{suffix}'"
                    )


def _variant_pairs(plate) -> list[tuple[str, str]]:
    """(ident, claimant description) for every constant a value plate emits:
    enum variants, union literal variants, and union member tags (the
    discriminator constants) alike."""
    if isinstance(plate, EnumPlate):
        return [(v.ident, f"{plate.name.wire}.{v.wire!r}") for v in plate.variants]
    if isinstance(plate, UnionPlate):
        pairs = [
            (v.ident, f"{plate.name.wire}.{v.wire!r}")
            for m in plate.members
            if m.literals
            for v in m.literals
        ]
        pairs += [
            (m.tag.ident, f"{plate.name.wire} member {m.ref.wire!r}")
            for m in plate.members
            if m.tag is not None
        ]
        return pairs
    return []


def _check_flat_namespace(plates: Plates, errors: list[str]) -> None:
    """For a composed variant scope, the target has one identifier namespace:
    type identifiers and every (already composed) enum/literal constant must
    be mutually unique -- this is the namespace the compiler actually sees."""
    pairs = [
        (p.ident, f"type {p.name.wire!r}")
        for p in list(plates.value_types)
        + list(plates.complex_types)
        + list(plates.groups)
    ]
    for p in plates.value_types:
        pairs.extend(_variant_pairs(p))
    for ident, claimants in _collisions(pairs):
        errors.append(
            f"identifier collision: {sorted(set(claimants))} all project to '{ident}'"
        )


def _collisions(pairs: list[tuple[str, str]]) -> list[tuple[str, list[str]]]:
    """Group (identifier, wire) pairs; return identifiers claimed by more
    than one distinct wire name, with their claimants."""
    by_ident: dict[str, list[str]] = {}
    for ident, wire in pairs:
        by_ident.setdefault(ident, []).append(wire)
    return [
        (ident, wires)
        for ident, wires in by_ident.items()
        if len(set(wires)) > 1
    ]


def _check_type_idents(plates: Plates, errors: list[str]) -> None:
    pairs = [
        (p.ident, p.name.wire)
        for p in list(plates.value_types)
        + list(plates.complex_types)
        + list(plates.groups)
    ]
    for ident, wires in _collisions(pairs):
        errors.append(
            f"type identifier collision: {sorted(set(wires))} all project to '{ident}'"
        )


def _check_variants_per_type(plates: Plates, errors: list[str]) -> None:
    """For a bare variant scope, constants live inside their type: uniqueness
    is per enum (or per union's literal set)."""
    for p in plates.value_types:
        pairs = _variant_pairs(p)
        for ident, wires in _collisions(pairs):
            errors.append(
                f"variant identifier collision in '{p.name.wire}': "
                f"{sorted(set(wires))} all project to '{ident}'"
            )


def _check_members(plates: Plates, errors: list[str]) -> None:
    for p in plates.complex_types:
        for label, members in (("members", p.members), ("all_members", p.all_members)):
            if not members:
                continue
            pairs = [(m.ident, f"{m.kind} {m.name.wire!r}") for m in members]
            for ident, wires in _collisions(pairs):
                errors.append(
                    f"member identifier collision in '{p.name.wire}' ({label}): "
                    f"{sorted(set(wires))} all project to '{ident}'"
                )
    _check_fields(plates, errors)


def _check_fields(plates: Plates, errors: list[str]) -> None:
    """The grammar-preserving projection's identifier scopes: a
    structural target's class holds the attribute members AND the content
    fields, so the two lists must be mutually unique; a choice type's
    alternative accessors share one scope likewise."""
    for p in plates.complex_types:
        if not p.fields:
            continue
        pairs = [
            (m.ident, f"attribute {m.name.wire!r}")
            for m in p.members
            if m.kind == "attribute"
        ]
        pairs += [(f.ident, f"{f.kind} field {f.name.wire!r}") for f in p.fields]
        for ident, wires in _collisions(pairs):
            errors.append(
                f"field identifier collision in '{p.name.wire}': "
                f"{sorted(set(wires))} all project to '{ident}'"
            )
    for g in plates.groups:
        if g.kind == "group":
            pairs = [(f.ident, f"{f.kind} field {f.name.wire!r}") for f in g.fields]
        else:
            pairs = [
                (a.ident, f"{a.kind} alternative {a.name.wire!r}")
                for a in g.alternatives
            ]
        for ident, wires in _collisions(pairs):
            errors.append(
                f"field identifier collision in '{g.name.wire}': "
                f"{sorted(set(wires))} all project to '{ident}'"
            )

