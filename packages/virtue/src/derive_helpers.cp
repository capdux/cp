// virtue/src/derive_helpers.cp — FieldBuilder, AttributeAccess helpers, Repr/Derive parsing, and Generics manipulation.
// Ported from crates.io/virtue@0.0.19 (`src/generate/mod.rs`, `src/parse/attributes.rs`, `src/parse/generics.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult, strEq, strStartsWith } from "./error.cp";
import { Delimiter, TokenArena, TokenCursor } from "./token.cp";
import {
    identEq,
    consumeIdent,
    consumePunctIf,
    ParsedAttribute,
    ParsedAttrList,
    parseTaggedAttribute,
} from "./parse_utils.cp";
import { Visibility, VisibilityKind, Attribute } from "./parse_visibility.cp";
import { Generics, Generic, GenericKind, GenericConstraints } from "./parse_generics.cp";
import { Parse, Fields, FieldsKind, NamedField, UnnamedField, EnumVariant } from "./parse_body.cp";
import { StreamBuilder } from "./stream_builder.cp";
import { Field, writeGenericsDecl, writeGenericsArgs, writeWhereClause } from "./gen_item.cp";

pub enum ReprKind {
    Rust,
    C,
    Transparent,
    U8,
    U16,
    U32,
    U64,
    Usize,
    I8,
    I16,
    I32,
    I64,
    Isize,
    Packed,
    Align,
}

pub struct ReprInfo {
    kinds: CpVec<ReprKind> = CpVec<ReprKind>.new();
    align_val: usize? = null;
    packed_val: usize? = null;

    pub static fn empty(): ReprInfo {
        return ReprInfo{
            kinds: CpVec<ReprKind>.new(),
            align_val: null,
            packed_val: null,
        };
    }

    pub fn hasC(): bool {
        return _.contains(ReprKind.C);
    }

    pub fn hasTransparent(): bool {
        return _.contains(ReprKind.Transparent);
    }

    pub fn hasPacked(): bool {
        return _.contains(ReprKind.Packed);
    }

    pub fn hasIntRepr(): bool {
        return _.contains(ReprKind.U8) || _.contains(ReprKind.U16) ||
            _.contains(ReprKind.U32) || _.contains(ReprKind.U64) ||
            _.contains(ReprKind.Usize) || _.contains(ReprKind.I8) ||
            _.contains(ReprKind.I16) || _.contains(ReprKind.I32) ||
            _.contains(ReprKind.I64) || _.contains(ReprKind.Isize);
    }

    pub fn contains(k: ReprKind): bool {
        let i: usize = 0;
        while (i < _.kinds.len) {
            if (_.kinds.at(i) == k) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.kinds.len;
    }
}

pub fn parseReprAttributes(arena: TokenArena, attrs: []const Attribute): ReprInfo {
    let info = ReprInfo.empty();
    let i: usize = 0;
    while (i < attrs.len) {
        const res = attrs[i].parseTagged(arena, "repr");
        if (res.ok) {
            let j: usize = 0;
            while (j < res.value.len) {
                const pa = res.value.at(j);
                if (pa.isTag()) {
                    const txt = arena.tokenText(pa.tag_id);
                    if (strEq(txt, "C")) {
                        info.kinds.push(ReprKind.C);
                    } else if (strEq(txt, "transparent")) {
                        info.kinds.push(ReprKind.Transparent);
                    } else if (strEq(txt, "Rust")) {
                        info.kinds.push(ReprKind.Rust);
                    } else if (strEq(txt, "u8")) {
                        info.kinds.push(ReprKind.U8);
                    } else if (strEq(txt, "u16")) {
                        info.kinds.push(ReprKind.U16);
                    } else if (strEq(txt, "u32")) {
                        info.kinds.push(ReprKind.U32);
                    } else if (strEq(txt, "u64")) {
                        info.kinds.push(ReprKind.U64);
                    } else if (strEq(txt, "usize")) {
                        info.kinds.push(ReprKind.Usize);
                    } else if (strEq(txt, "i8")) {
                        info.kinds.push(ReprKind.I8);
                    } else if (strEq(txt, "i16")) {
                        info.kinds.push(ReprKind.I16);
                    } else if (strEq(txt, "i32")) {
                        info.kinds.push(ReprKind.I32);
                    } else if (strEq(txt, "i64")) {
                        info.kinds.push(ReprKind.I64);
                    } else if (strEq(txt, "isize")) {
                        info.kinds.push(ReprKind.Isize);
                    } else if (strEq(txt, "packed")) {
                        info.kinds.push(ReprKind.Packed);
                    } else if (strEq(txt, "align")) {
                        info.kinds.push(ReprKind.Align);
                    }
                }
                j += 1;
            }
        }
        i += 1;
    }
    return info;
}

pub fn hasAttributeNamed(arena: TokenArena, attrs: []const Attribute, target: []const u8): bool {
    let i: usize = 0;
    while (i < attrs.len) {
        if (strEq(attrs[i].name(arena), target)) {
            return true;
        }
        i += 1;
    }
    return false;
}

pub fn countAttributesNamed(arena: TokenArena, attrs: []const Attribute, target: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < attrs.len) {
        if (strEq(attrs[i].name(arena), target)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

pub fn collectDeriveNames(arena: TokenArena, attrs: []const Attribute): CpVec<[]const u8> {
    let out = CpVec<[]const u8>.new();
    let i: usize = 0;
    while (i < attrs.len) {
        const res = attrs[i].parseTagged(arena, "derive");
        if (res.ok) {
            let j: usize = 0;
            while (j < res.value.len) {
                const pa = res.value.at(j);
                if (pa.isTag()) {
                    out.push(arena.tokenText(pa.tag_id));
                }
                j += 1;
            }
        }
        i += 1;
    }
    return out;
}

pub fn hasDerive(arena: TokenArena, attrs: []const Attribute, derive_name: []const u8): bool {
    const names = collectDeriveNames(arena, attrs);
    let i: usize = 0;
    while (i < names.len) {
        if (strEq(names.at(i), derive_name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

pub fn collectDocComments(arena: TokenArena, attrs: []const Attribute): CpVec<[]const u8> {
    let docs = CpVec<[]const u8>.new();
    let i: usize = 0;
    while (i < attrs.len) {
        const kids = arena.groupChildren(attrs[i].group_id);
        if (kids.len >= 3 && identEq(arena, kids[0], "doc") && arena.getToken(kids[1]).isPunctChar('=')) {
            docs.push(arena.tokenText(kids[2]));
        }
        i += 1;
    }
    return docs;
}

pub fn getAttributeProperty(
    arena: TokenArena,
    attrs: []const Attribute,
    prefix: []const u8,
    key: []const u8,
): ([]const u8)? {
    let i: usize = 0;
    while (i < attrs.len) {
        const res = attrs[i].parseTagged(arena, prefix);
        if (res.ok) {
            let j: usize = 0;
            while (j < res.value.len) {
                const pa = res.value.at(j);
                if (pa.isProperty() && strEq(arena.tokenText(pa.key_id), key)) {
                    return arena.tokenText(pa.val_id);
                }
                j += 1;
            }
        }
        i += 1;
    }
    return null;
}

pub fn hasAttributeTag(
    arena: TokenArena,
    attrs: []const Attribute,
    prefix: []const u8,
    tag: []const u8,
): bool {
    let i: usize = 0;
    while (i < attrs.len) {
        const res = attrs[i].parseTagged(arena, prefix);
        if (res.ok) {
            let j: usize = 0;
            while (j < res.value.len) {
                const pa = res.value.at(j);
                if (pa.isTag() && strEq(arena.tokenText(pa.tag_id), tag)) {
                    return true;
                }
                j += 1;
            }
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// FieldBuilder — Fluent builder for struct/enum fields (mirrors virtue::FieldBuilder)
// ============================================================================

pub struct FieldBuilder {
    fields: CpVec<Field> = CpVec<Field>.new();

    pub static fn new(): FieldBuilder {
        return FieldBuilder{ fields: CpVec<Field>.new() };
    }

    pub fn addNamed(*_, name: []const u8, ty: []const u8) {
        _.fields.push(Field.named(name, ty));
    }

    pub fn addPubNamed(*_, name: []const u8, ty: []const u8) {
        let f = Field.named(name, ty);
        f.makePub();
        _.fields.push(f);
    }

    pub fn addPubCrateNamed(*_, name: []const u8, ty: []const u8) {
        let f = Field.named(name, ty);
        f.makePubCrate();
        _.fields.push(f);
    }

    pub fn addUnnamed(*_, ty: []const u8) {
        _.fields.push(Field.unnamed(ty));
    }

    pub fn addPubUnnamed(*_, ty: []const u8) {
        let f = Field.unnamed(ty);
        f.makePub();
        _.fields.push(f);
    }

    pub fn addWithAttr(*_, name: []const u8, ty: []const u8, attr_src: []const u8, is_pub: bool) {
        let f = Field.named(name, ty);
        if (is_pub) {
            f.makePub();
        }
        f.withAttribute(attr_src);
        _.fields.push(f);
    }

    pub fn len(): usize {
        return _.fields.len;
    }

    pub fn isEmpty(): bool {
        return _.fields.len == 0;
    }

    pub fn get(idx: usize): Field {
        return _.fields.at(idx);
    }

    pub fn writeStructFields(arena: *TokenArena, out: *StreamBuilder): VirtueResult<bool> {
        let i: usize = 0;
        while (i < _.fields.len) {
            const r = _.fields.at(i).writeTo(arena, out);
            if (!r.ok) {
                return r;
            }
            out.punct(arena, ',');
            i += 1;
        }
        return VirtueResult<bool>.success(true);
    }

    pub fn writeTupleFields(arena: *TokenArena, out: *StreamBuilder): VirtueResult<bool> {
        let i: usize = 0;
        while (i < _.fields.len) {
            if (i > 0) {
                out.punct(arena, ',');
            }
            const r = _.fields.at(i).writeTo(arena, out);
            if (!r.ok) {
                return r;
            }
            i += 1;
        }
        return VirtueResult<bool>.success(true);
    }
}

// ============================================================================
// Generics Helpers & Introspection
// ============================================================================

pub fn hasLifetimeParam(arena: TokenArena, generics: Generics, name: []const u8): bool {
    let i: usize = 0;
    while (i < generics.len()) {
        const g = generics.get(i);
        if (g.isLifetime() && strEq(g.name(arena), name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

pub fn hasTypeParam(arena: TokenArena, generics: Generics, name: []const u8): bool {
    let i: usize = 0;
    while (i < generics.len()) {
        const g = generics.get(i);
        if (g.isSimple() && strEq(g.name(arena), name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

pub fn hasConstParam(arena: TokenArena, generics: Generics, name: []const u8): bool {
    let i: usize = 0;
    while (i < generics.len()) {
        const g = generics.get(i);
        if (g.isConst() && strEq(g.name(arena), name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

pub fn collectTypeParamNames(arena: TokenArena, generics: Generics): CpVec<[]const u8> {
    let out = CpVec<[]const u8>.new();
    let i: usize = 0;
    while (i < generics.len()) {
        const g = generics.get(i);
        if (g.isSimple()) {
            out.push(g.name(arena));
        }
        i += 1;
    }
    return out;
}

pub fn collectLifetimeNames(arena: TokenArena, generics: Generics): CpVec<[]const u8> {
    let out = CpVec<[]const u8>.new();
    let i: usize = 0;
    while (i < generics.len()) {
        const g = generics.get(i);
        if (g.isLifetime()) {
            out.push(g.name(arena));
        }
        i += 1;
    }
    return out;
}

pub fn buildImplGenericsStream(arena: *TokenArena, generics: Generics): StreamBuilder {
    let sb = StreamBuilder.new();
    writeGenericsDecl(arena, *sb, generics);
    return sb;
}

pub fn buildTypeGenericsStream(arena: *TokenArena, generics: Generics): StreamBuilder {
    let sb = StreamBuilder.new();
    writeGenericsArgs(arena, *sb, generics);
    return sb;
}

pub fn buildWhereClauseStream(arena: *TokenArena, constraints: GenericConstraints): StreamBuilder {
    let sb = StreamBuilder.new();
    writeWhereClause(arena, *sb, constraints);
    return sb;
}

pub fn pushBoundForAllTypeParams(
    arena: *TokenArena,
    generics: Generics,
    constraints: *GenericConstraints,
    bound_src: []const u8,
): VirtueResult<bool> {
    let i: usize = 0;
    while (i < generics.len()) {
        const g = generics.get(i);
        if (g.isSimple()) {
            let subj = CpVec<usize>.new();
            subj.push(g.simple.ident_id);
            let bnd_sb = StreamBuilder.new();
            const r = bnd_sb.pushParsed(arena, bound_src);
            if (!r.ok) {
                return r;
            }
            let bnd = CpVec<usize>.new();
            const toks = bnd_sb.asTokens();
            let k: usize = 0;
            while (k < toks.len) {
                bnd.push(toks[k]);
                k += 1;
            }
            constraints.pushConstraint(subj, bnd);
        }
        i += 1;
    }
    return VirtueResult<bool>.success(true);
}
