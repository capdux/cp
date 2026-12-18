// packages/derive-where/src/attr.cp — Attribute data models and parser for #[derive_where(...)]
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/attr.rs & src/attr/*.rs: crate_, default, field, incomparable, item, skip, variant, zeroize_fqs)

import { CpVec } from "cap:collections";
import {
    TraitKind,
    SkipGroup,
    DeriveTraitSpec,
    parseTraitKind,
    parseSkipGroup,
} from "./trait_spec.cp";
import { DeriveErrorKind, ErrorBag } from "./error.cp";

/// Custom bound predicate for a generic parameter (e.g., `T`, `T: CustomTrait`, `T::Assoc`).
pub struct CustomBound {
    /// Target type expression (e.g., `"T"`, `"T::Item"`).
    pub target: string;
    /// Optional explicit trait bound overriding the derived trait (empty = use derived trait).
    pub explicit_bound: string;

    pub static fn forType(target: string): CustomBound {
        return CustomBound {
            target: target,
            explicit_bound: "",
        };
    }

    pub static fn withBound(target: string, bound: string): CustomBound {
        return CustomBound {
            target: target,
            explicit_bound: bound,
        };
    }

    pub fn hasExplicitBound(): bool {
        return _.explicit_bound.len > 0;
    }
}

/// Represents `#[derive_where(skip)]` or `#[derive_where(skip(Debug, EqHashOrd, Zeroize))]`.
/// Mirrors `src/attr/skip.rs`.
pub struct SkipAttr {
    pub skip_debug: bool;
    pub skip_eq_hash_ord: bool;
    pub skip_zeroize: bool;
    pub any_set: bool;

    pub static fn none(): SkipAttr {
        return SkipAttr {
            skip_debug: false,
            skip_eq_hash_ord: false,
            skip_zeroize: false,
            any_set: false,
        };
    }

    pub static fn all(): SkipAttr {
        return SkipAttr {
            skip_debug: true,
            skip_eq_hash_ord: true,
            skip_zeroize: true,
            any_set: true,
        };
    }

    pub fn addGroup(*_, group: SkipGroup): bool {
        _.any_set = true;
        match (group) {
            SkipGroup.Debug => {
                if (_.skip_debug) return false;
                _.skip_debug = true;
                return true;
            },
            SkipGroup.EqHashOrd => {
                if (_.skip_eq_hash_ord) return false;
                _.skip_eq_hash_ord = true;
                return true;
            },
            SkipGroup.Zeroize => {
                if (_.skip_zeroize) return false;
                _.skip_zeroize = true;
                return true;
            },
        }
    }

    pub fn skipsGroup(group: SkipGroup): bool {
        match (group) {
            SkipGroup.Debug => return _.skip_debug,
            SkipGroup.EqHashOrd => return _.skip_eq_hash_ord,
            SkipGroup.Zeroize => return _.skip_zeroize,
        }
    }

    pub fn skipsTrait(kind: TraitKind): bool {
        match (kind) {
            TraitKind.Debug => return _.skip_debug,
            TraitKind.Eq => return _.skip_eq_hash_ord,
            TraitKind.PartialEq => return _.skip_eq_hash_ord,
            TraitKind.Ord => return _.skip_eq_hash_ord,
            TraitKind.PartialOrd => return _.skip_eq_hash_ord,
            TraitKind.Hash => return _.skip_eq_hash_ord,
            TraitKind.Zeroize => return _.skip_zeroize,
            TraitKind.ZeroizeOnDrop => return _.skip_zeroize,
            _ => return false,
        }
    }

    pub fn merge(*_, other: SkipAttr) {
        if (other.skip_debug) {
            _.skip_debug = true;
            _.any_set = true;
        }
        if (other.skip_eq_hash_ord) {
            _.skip_eq_hash_ord = true;
            _.any_set = true;
        }
        if (other.skip_zeroize) {
            _.skip_zeroize = true;
            _.any_set = true;
        }
    }

    pub fn isEmpty(): bool {
        return !_.any_set;
    }
}

/// Represents `#[derive_where(Zeroize(fqs))]` on an item or field (mirrors `src/attr/zeroize_fqs.rs`).
pub struct ZeroizeFqsAttr {
    pub enabled: bool;

    pub static fn off(): ZeroizeFqsAttr {
        return ZeroizeFqsAttr { enabled: false };
    }

    pub static fn on(): ZeroizeFqsAttr {
        return ZeroizeFqsAttr { enabled: true };
    }
}

/// Represents `#[derive_where(crate = ...)]` (mirrors `src/attr/crate_.rs`).
pub struct CrateAttr {
    pub path: string;

    pub static fn none(): CrateAttr {
        return CrateAttr { path: "" };
    }

    pub static fn custom(path: string): CrateAttr {
        return CrateAttr { path: path };
    }

    pub fn isSet(): bool {
        return _.path.len > 0;
    }
}

/// Represents `#[derive_where(default)]` on an enum variant (mirrors `src/attr/default.rs`).
pub struct DefaultAttr {
    pub is_default: bool;

    pub static fn off(): DefaultAttr {
        return DefaultAttr { is_default: false };
    }

    pub static fn on(): DefaultAttr {
        return DefaultAttr { is_default: true };
    }
}

/// Represents `#[derive_where(incomparable)]` on an enum or variant (mirrors `src/attr/incomparable.rs`).
pub struct IncomparableAttr {
    pub incomparable: bool;

    pub static fn off(): IncomparableAttr {
        return IncomparableAttr { incomparable: false };
    }

    pub static fn on(): IncomparableAttr {
        return IncomparableAttr { incomparable: true };
    }
}

/// Field-level attributes collected from `#[derive_where(...)]` on a struct/variant field (mirrors `src/attr/field.rs`).
pub struct FieldAttr {
    pub skip: SkipAttr;
    pub zeroize_fqs: ZeroizeFqsAttr;

    pub static fn empty(): FieldAttr {
        return FieldAttr {
            skip: SkipAttr.none(),
            zeroize_fqs: ZeroizeFqsAttr.off(),
        };
    }

    pub fn skipsTrait(kind: TraitKind): bool {
        return _.skip.skipsTrait(kind);
    }

    pub fn useZeroizeFqs(): bool {
        return _.zeroize_fqs.enabled;
    }
}

/// Variant-level attributes collected from `#[derive_where(...)]` on an enum variant (mirrors `src/attr/variant.rs`).
pub struct VariantAttr {
    pub default_attr: DefaultAttr;
    pub incomparable: IncomparableAttr;
    pub skip_inner: SkipAttr;

    pub static fn empty(): VariantAttr {
        return VariantAttr {
            default_attr: DefaultAttr.off(),
            incomparable: IncomparableAttr.off(),
            skip_inner: SkipAttr.none(),
        };
    }

    pub fn isDefault(): bool {
        return _.default_attr.is_default;
    }

    pub fn isIncomparable(): bool {
        return _.incomparable.incomparable;
    }
}

/// A single `#[derive_where(Trait1, Trait2; Bound1, Bound2)]` clause on an item.
pub struct DeriveWhereClause {
    pub traits: CpVec<DeriveTraitSpec>;
    pub bounds: CpVec<CustomBound>;

    pub static fn new(): DeriveWhereClause {
        return DeriveWhereClause {
            traits: CpVec<DeriveTraitSpec>.new(),
            bounds: CpVec<CustomBound>.new(),
        };
    }

    pub fn deinit(*_) {
        _.traits.deinit();
        _.bounds.deinit();
    }

    pub fn addTrait(*_, spec: DeriveTraitSpec) {
        _.traits.push(spec);
    }

    pub fn addBound(*_, bound: CustomBound) {
        _.bounds.push(bound);
    }
}

/// Item-level attributes aggregated from all `#[derive_where(...)]` attributes on a struct/enum/union.
/// Mirrors `src/attr/item.rs`.
pub struct ItemAttr {
    pub clauses: CpVec<DeriveWhereClause>;
    pub crate_attr: CrateAttr;
    pub skip_inner: SkipAttr;
    pub incomparable: IncomparableAttr;
    pub zeroize_fqs: ZeroizeFqsAttr;

    pub static fn new(): ItemAttr {
        return ItemAttr {
            clauses: CpVec<DeriveWhereClause>.new(),
            crate_attr: CrateAttr.none(),
            skip_inner: SkipAttr.none(),
            incomparable: IncomparableAttr.off(),
            zeroize_fqs: ZeroizeFqsAttr.off(),
        };
    }

    pub fn deinit(*_) {
        while (_.clauses.len > 0) {
            const last = _.clauses.len - 1;
            if (c := _.clauses.getMut(last)) {
                c.deinit();
            }
            * = _.clauses.pop();
        }
        _.clauses.deinit();
    }

    pub fn addClause(*_, clause: DeriveWhereClause) {
        _.clauses.push(clause);
    }

    pub fn clauseCount(): usize {
        return _.clauses.len;
    }
}

/// Trims leading and trailing ASCII whitespace from a string slice.
pub fn trimAscii(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end) {
        const b = s[start];
        if (b == 32 || b == 9 || b == 10 || b == 13) {
            start += 1;
        } else {
            break;
        }
    }
    while (end > start) {
        const b = s[end - 1];
        if (b == 32 || b == 9 || b == 10 || b == 13) {
            end -= 1;
        } else {
            break;
        }
    }
    return s[start..end];
}

/// Finds the first top-level occurrence of `delim` outside `(...)`, `<...>`, `[...]`.
pub fn findTopLevelByte(s: string, delim: u8): usize? {
    let paren: usize = 0;
    let angle: usize = 0;
    let bracket: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == 40) { paren += 1; }
        else if (b == 41 && paren > 0) { paren -= 1; }
        else if (b == 60) { angle += 1; }
        else if (b == 62 && angle > 0) { angle -= 1; }
        else if (b == 91) { bracket += 1; }
        else if (b == 93 && bracket > 0) { bracket -= 1; }
        else if (b == delim && paren == 0 && angle == 0 && bracket == 0) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Splits a string by top-level `delim` (respecting nested parentheses/angles/brackets).
pub fn splitTopLevel(s: string, delim: u8): CpVec<string> {
    let parts = CpVec<string>.new();
    let start: usize = 0;
    let paren: usize = 0;
    let angle: usize = 0;
    let bracket: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == 40) { paren += 1; }
        else if (b == 41 && paren > 0) { paren -= 1; }
        else if (b == 60) { angle += 1; }
        else if (b == 62 && angle > 0) { angle -= 1; }
        else if (b == 91) { bracket += 1; }
        else if (b == 93 && bracket > 0) { bracket -= 1; }
        else if (b == delim && paren == 0 && angle == 0 && bracket == 0) {
            const seg = trimAscii(s[start..i]);
            if (seg.len > 0) {
                parts.push(seg);
            }
            start = i + 1;
        }
        i += 1;
    }
    const tail = trimAscii(s[start..s.len]);
    if (tail.len > 0) {
        parts.push(tail);
    }
    return parts;
}

/// Returns true if `s` starts with `prefix`.
pub fn startsWith(s: string, prefix: string): bool {
    if (s.len < prefix.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (s[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Parses a single `skip` or `skip(Debug, EqHashOrd)` token into `SkipAttr`.
pub fn parseSkipToken(token: string, out_skip: *SkipAttr, errors: *ErrorBag): bool {
    const t = trimAscii(token);
    if (t == "skip" || t == "skip_inner") {
        out_skip.merge(SkipAttr.all());
        return true;
    }
    let inner: string = "";
    if (startsWith(t, "skip(") && t[t.len - 1] == 41) {
        inner = trimAscii(t[5..t.len - 1]);
    } else if (startsWith(t, "skip_inner(") && t[t.len - 1] == 41) {
        inner = trimAscii(t[11..t.len - 1]);
    } else {
        return false;
    }
    if (inner.len == 0) {
        errors.pushKind(DeriveErrorKind.InvalidSkipGroup, t);
        return true;
    }
    let groups = splitTopLevel(inner, 44); // ','
    defer groups.deinit();
    let i: usize = 0;
    while (i < groups.len) {
        if (gname := groups.get(i)) {
            if (grp := parseSkipGroup(gname)) {
                if (!out_skip.addGroup(grp)) {
                    errors.pushKind(DeriveErrorKind.DuplicateSkipGroup, gname);
                }
            } else {
                errors.pushKind(DeriveErrorKind.InvalidSkipGroup, gname);
            }
        }
        i += 1;
    }
    return true;
}

/// Parses a single trait specification token such as `Clone`, `Zeroize(crate = my_zeroize)`, `ZeroizeOnDrop(no_drop)`.
pub fn parseTraitSpecToken(token: string, errors: *ErrorBag): DeriveTraitSpec? {
    const t = trimAscii(token);
    if (t.len == 0) {
        return null;
    }
    if (lparen := findTopLevelByte(t, 40)) {
        if (t[t.len - 1] != 41) {
            errors.pushKind(DeriveErrorKind.ParseError, t);
            return null;
        }
        const name = trimAscii(t[0..lparen]);
        const args = trimAscii(t[lparen + 1..t.len - 1]);
        if (name == "Zeroize") {
            if (startsWith(args, "crate")) {
                if (eq := findTopLevelByte(args, 61)) {
                    const cpath = trimAscii(args[eq + 1..args.len]);
                    if (cpath.len == 0) {
                        errors.pushKind(DeriveErrorKind.InvalidZeroizeCrate, args);
                        return null;
                    }
                    return DeriveTraitSpec.zeroizeWithCrate(cpath);
                }
            }
            if (args == "fqs") {
                return DeriveTraitSpec.simple(TraitKind.Zeroize);
            }
            errors.pushKind(DeriveErrorKind.UnknownOption, t);
            return null;
        }
        if (name == "ZeroizeOnDrop") {
            if (args == "no_drop") {
                return DeriveTraitSpec.zeroizeOnDrop(true, "");
            }
            if (startsWith(args, "crate")) {
                if (eq := findTopLevelByte(args, 61)) {
                    const cpath = trimAscii(args[eq + 1..args.len]);
                    return DeriveTraitSpec.zeroizeOnDrop(false, cpath);
                }
            }
            errors.pushKind(DeriveErrorKind.UnknownOption, t);
            return null;
        }
        if (name == "Serialize" || name == "Deserialize") {
            const k = if (name == "Serialize") { TraitKind.Serialize } else { TraitKind.Deserialize };
            if (startsWith(args, "crate")) {
                if (eq := findTopLevelByte(args, 61)) {
                    const cpath = trimAscii(args[eq + 1..args.len]);
                    return DeriveTraitSpec {
                        kind: k,
                        custom_crate: cpath,
                        zeroize_no_drop: false,
                        custom_bound: "",
                    };
                }
            }
            errors.pushKind(DeriveErrorKind.UnknownOption, t);
            return null;
        }
        errors.pushKind(DeriveErrorKind.UnknownTrait, t);
        return null;
    }

    if (kind := parseTraitKind(t)) {
        return DeriveTraitSpec.simple(kind);
    }
    errors.pushKind(DeriveErrorKind.UnknownTrait, t);
    return null;
}

/// Parses a single `#[derive_where(...)]` attribute body on an item (struct/enum/union).
pub fn parseItemAttribute(raw_body: string, item_attr: *ItemAttr, errors: *ErrorBag) {
    const body = trimAscii(raw_body);
    if (body.len == 0) {
        errors.pushKind(DeriveErrorKind.EmptyAttribute, raw_body);
        return;
    }

    // Special item-level options without `;`
    if (startsWith(body, "crate")) {
        if (eq := findTopLevelByte(body, 61)) {
            const lhs = trimAscii(body[0..eq]);
            const rhs = trimAscii(body[eq + 1..body.len]);
            if (lhs == "crate") {
                if (item_attr.crate_attr.isSet()) {
                    errors.pushKind(DeriveErrorKind.DuplicateCratePath, rhs);
                } else if (rhs.len == 0) {
                    errors.pushKind(DeriveErrorKind.InvalidCratePath, body);
                } else {
                    item_attr.crate_attr = CrateAttr.custom(rhs);
                }
                return;
            }
        }
    }
    if (body == "incomparable") {
        item_attr.incomparable = IncomparableAttr.on();
        return;
    }
    if (body == "Zeroize(fqs)") {
        item_attr.zeroize_fqs = ZeroizeFqsAttr.on();
        return;
    }
    if (startsWith(body, "skip_inner")) {
        * = parseSkipToken(body, *item_attr.skip_inner, errors);
        return;
    }
    if (startsWith(body, "skip")) {
        errors.pushKind(DeriveErrorKind.SkipOnItem, body);
        return;
    }

    // Standard `Trait1, Trait2; Bound1, Bound2` syntax
    let traits_part: string = body;
    let bounds_part: string = "";
    if (semi := findTopLevelByte(body, 59)) { // ';'
        traits_part = trimAscii(body[0..semi]);
        bounds_part = trimAscii(body[semi + 1..body.len]);
    }

    let clause = DeriveWhereClause.new();
    let trait_tokens = splitTopLevel(traits_part, 44);
    defer trait_tokens.deinit();
    let i: usize = 0;
    while (i < trait_tokens.len) {
        if (tok := trait_tokens.get(i)) {
            if (spec := parseTraitSpecToken(tok, errors)) {
                clause.addTrait(spec);
            }
        }
        i += 1;
    }

    if (bounds_part.len > 0) {
        let bound_tokens = splitTopLevel(bounds_part, 44);
        defer bound_tokens.deinit();
        let j: usize = 0;
        while (j < bound_tokens.len) {
            if (btok := bound_tokens.get(j)) {
                if (colon := findTopLevelByte(btok, 58)) {
                    const target = trimAscii(btok[0..colon]);
                    const bound_expr = trimAscii(btok[colon + 1..btok.len]);
                    if (target.len == 0 || bound_expr.len == 0) {
                        errors.pushKind(DeriveErrorKind.InvalidCustomBound, btok);
                    } else {
                        clause.addBound(CustomBound.withBound(target, bound_expr));
                    }
                } else {
                    clause.addBound(CustomBound.forType(btok));
                }
            }
            j += 1;
        }
    }

    item_attr.addClause(clause);
}

/// Parses a field-level `#[derive_where(...)]` attribute body into `FieldAttr`.
pub fn parseFieldAttribute(raw_body: string, field_attr: *FieldAttr, errors: *ErrorBag) {
    const body = trimAscii(raw_body);
    if (body.len == 0) {
        errors.pushKind(DeriveErrorKind.EmptyAttribute, raw_body);
        return;
    }
    let tokens = splitTopLevel(body, 44);
    defer tokens.deinit();
    let i: usize = 0;
    while (i < tokens.len) {
        if (tok := tokens.get(i)) {
            if (tok == "Zeroize(fqs)") {
                field_attr.zeroize_fqs = ZeroizeFqsAttr.on();
            } else if (startsWith(tok, "skip")) {
                * = parseSkipToken(tok, *field_attr.skip, errors);
            } else {
                errors.pushKind(DeriveErrorKind.UnknownOption, tok);
            }
        }
        i += 1;
    }
}

/// Parses a variant-level `#[derive_where(...)]` attribute body into `VariantAttr`.
pub fn parseVariantAttribute(raw_body: string, variant_attr: *VariantAttr, errors: *ErrorBag) {
    const body = trimAscii(raw_body);
    if (body.len == 0) {
        errors.pushKind(DeriveErrorKind.EmptyAttribute, raw_body);
        return;
    }
    let tokens = splitTopLevel(body, 44);
    defer tokens.deinit();
    let i: usize = 0;
    while (i < tokens.len) {
        if (tok := tokens.get(i)) {
            if (tok == "default") {
                variant_attr.default_attr = DefaultAttr.on();
            } else if (tok == "incomparable") {
                variant_attr.incomparable = IncomparableAttr.on();
            } else if (startsWith(tok, "skip_inner")) {
                * = parseSkipToken(tok, *variant_attr.skip_inner, errors);
            } else {
                errors.pushKind(DeriveErrorKind.UnknownOption, tok);
            }
        }
        i += 1;
    }
}
