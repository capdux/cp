// virtue/src/parse_body.cp — StructBody, EnumBody, EnumVariant, Fields, UnnamedField, DataType, and top-level Parse.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/parse/body.rs`, `src/parse/data_type.rs`, `src/parse/mod.rs`).

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult, strEq } from "./error.cp";
import {
    Delimiter,
    TokenArena,
    TokenStream,
    TokenCursor,
    parseTokenStream,
} from "./token.cp";
import {
    identEq,
    consumeIdent,
    consumeIdentIf,
    consumePunctIf,
    readTokensUntilPunct,
} from "./parse_utils.cp";
import {
    Visibility,
    Attribute,
    AttributeList,
} from "./parse_visibility.cp";
import {
    Generics,
    GenericConstraints,
} from "./parse_generics.cp";

pub enum DataType {
    Struct,
    Enum,
}

pub enum IdentOrIndexKind {
    Ident,
    Index,
}

pub struct IdentOrIndex {
    kind: IdentOrIndexKind = IdentOrIndexKind.Index;
    ident_id: usize = 0;
    index: usize = 0;

    pub static fn fromIdent(id: usize): IdentOrIndex {
        return IdentOrIndex{ kind: IdentOrIndexKind.Ident, ident_id: id };
    }

    pub static fn fromIndex(idx: usize): IdentOrIndex {
        return IdentOrIndex{ kind: IdentOrIndexKind.Index, index: idx };
    }

    pub fn isIdent(): bool {
        return _.kind == IdentOrIndexKind.Ident;
    }

    pub fn isIndex(): bool {
        return _.kind == IdentOrIndexKind.Index;
    }
}

pub struct UnnamedField {
    vis: Visibility = Visibility{};
    ty: CpVec<usize> = CpVec<usize>.new();
    attributes: CpVec<Attribute> = CpVec<Attribute>.new();

    pub fn typeString(arena: TokenArena): CpVec<u8> {
        return arena.renderToString(_.ty.asSlice());
    }
}

pub struct NamedField {
    name_id: usize = 0;
    field: UnnamedField = UnnamedField{};

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.name_id);
    }
}

pub enum FieldsKind {
    Unit,
    Tuple,
    Struct,
}

pub struct Fields {
    kind: FieldsKind = FieldsKind.Unit;
    tuple_fields: CpVec<UnnamedField> = CpVec<UnnamedField>.new();
    struct_fields: CpVec<NamedField> = CpVec<NamedField>.new();

    pub static fn unit(): Fields {
        return Fields{
            kind: FieldsKind.Unit,
            tuple_fields: CpVec<UnnamedField>.new(),
            struct_fields: CpVec<NamedField>.new(),
        };
    }

    pub fn isUnit(): bool {
        return _.kind == FieldsKind.Unit;
    }

    pub fn isTuple(): bool {
        return _.kind == FieldsKind.Tuple;
    }

    pub fn isStruct(): bool {
        return _.kind == FieldsKind.Struct;
    }

    pub fn len(): usize {
        if (_.kind == FieldsKind.Tuple) {
            return _.tuple_fields.len;
        }
        if (_.kind == FieldsKind.Struct) {
            return _.struct_fields.len;
        }
        return 0;
    }

    pub static fn parseParenGroup(arena: TokenArena, group_id: usize): VirtueResult<Fields> {
        let cursor = TokenCursor.new(arena.groupChildren(group_id));
        let list = CpVec<UnnamedField>.new();
        while (!cursor.isEof()) {
            const attr_res = Attribute.tryTake(arena, *cursor);
            if (!attr_res.ok) {
                return VirtueResult<Fields>.fail(attr_res.err);
            }
            const vis_res = Visibility.tryTake(arena, *cursor);
            if (!vis_res.ok) {
                return VirtueResult<Fields>.fail(vis_res.err);
            }
            const ty_res = readTokensUntilPunct(arena, *cursor, ",");
            if (!ty_res.ok) {
                return VirtueResult<Fields>.fail(ty_res.err);
            }
            list.push(UnnamedField{
                vis: vis_res.value,
                ty: ty_res.value,
                attributes: attr_res.value,
            });
            * = consumePunctIf(arena, *cursor, ',');
        }
        return VirtueResult<Fields>.success(Fields{
            kind: FieldsKind.Tuple,
            tuple_fields: list,
            struct_fields: CpVec<NamedField>.new(),
        });
    }

    pub static fn parseBraceGroup(arena: TokenArena, group_id: usize): VirtueResult<Fields> {
        let cursor = TokenCursor.new(arena.groupChildren(group_id));
        let list = CpVec<NamedField>.new();
        while (!cursor.isEof()) {
            const attr_res = Attribute.tryTake(arena, *cursor);
            if (!attr_res.ok) {
                return VirtueResult<Fields>.fail(attr_res.err);
            }
            const vis_res = Visibility.tryTake(arena, *cursor);
            if (!vis_res.ok) {
                return VirtueResult<Fields>.fail(vis_res.err);
            }
            const name_opt = consumeIdent(arena, *cursor);
            if (name_id := name_opt) {
                if (consumePunctIf(arena, *cursor, ':') == null) {
                    return VirtueResult<Fields>.fail(VirtueError.expectedPunct(":", "struct field"));
                }
                const ty_res = readTokensUntilPunct(arena, *cursor, ",");
                if (!ty_res.ok) {
                    return VirtueResult<Fields>.fail(ty_res.err);
                }
                list.push(NamedField{
                    name_id: name_id,
                    field: UnnamedField{
                        vis: vis_res.value,
                        ty: ty_res.value,
                        attributes: attr_res.value,
                    },
                });
                * = consumePunctIf(arena, *cursor, ',');
            } else {
                return VirtueResult<Fields>.fail(VirtueError.expectedIdent("struct field name"));
            }
        }
        return VirtueResult<Fields>.success(Fields{
            kind: FieldsKind.Struct,
            tuple_fields: CpVec<UnnamedField>.new(),
            struct_fields: list,
        });
    }
}

pub struct StructBody {
    fields: Fields = Fields.unit();

    pub fn isUnit(): bool {
        return _.fields.isUnit();
    }

    pub fn isTuple(): bool {
        return _.fields.isTuple();
    }

    pub fn isStruct(): bool {
        return _.fields.isStruct();
    }

    pub fn fieldCount(): usize {
        return _.fields.len();
    }

    pub static fn take(arena: TokenArena, cursor: *TokenCursor): VirtueResult<StructBody> {
        const peek_opt = cursor.peek();
        if (tok_id := peek_opt) {
            const tok = arena.getToken(tok_id);
            if (tok.isPunctChar(';')) {
                * = cursor.next();
                return VirtueResult<StructBody>.success(StructBody{ fields: Fields.unit() });
            }
            if (tok.isDelim(Delimiter.Parenthesis)) {
                * = cursor.next();
                const f_res = Fields.parseParenGroup(arena, tok_id);
                if (!f_res.ok) {
                    return VirtueResult<StructBody>.fail(f_res.err);
                }
                // Optional trailing where clause or semicolon handled by caller or consumed here
                * = consumePunctIf(arena, cursor, ';');
                return VirtueResult<StructBody>.success(StructBody{ fields: f_res.value });
            }
            if (tok.isDelim(Delimiter.Brace)) {
                * = cursor.next();
                const f_res = Fields.parseBraceGroup(arena, tok_id);
                if (!f_res.ok) {
                    return VirtueResult<StructBody>.fail(f_res.err);
                }
                return VirtueResult<StructBody>.success(StructBody{ fields: f_res.value });
            }
        }
        return VirtueResult<StructBody>.fail(VirtueError.invalidSyntax("struct body (;, (...), or {...})", "other"));
    }
}

pub struct EnumVariant {
    name_id: usize = 0;
    fields: Fields = Fields.unit();
    value: CpVec<usize> = CpVec<usize>.new();
    attributes: CpVec<Attribute> = CpVec<Attribute>.new();

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.name_id);
    }

    pub fn hasDiscriminant(): bool {
        return _.value.len > 0;
    }
}

pub struct EnumBody {
    variants: CpVec<EnumVariant> = CpVec<EnumVariant>.new();

    pub fn variantCount(): usize {
        return _.variants.len;
    }

    pub fn getVariant(idx: usize): EnumVariant {
        return _.variants.at(idx);
    }

    pub static fn take(arena: TokenArena, cursor: *TokenCursor): VirtueResult<EnumBody> {
        const grp_opt = cursor.next();
        if (grp_id := grp_opt) {
            const tok = arena.getToken(grp_id);
            if (!tok.isDelim(Delimiter.Brace)) {
                return VirtueResult<EnumBody>.fail(VirtueError.expectedGroup("{...}", "enum body"));
            }
            let inner = TokenCursor.new(arena.groupChildren(grp_id));
            let vars = CpVec<EnumVariant>.new();
            while (!inner.isEof()) {
                const attr_res = Attribute.tryTake(arena, *inner);
                if (!attr_res.ok) {
                    return VirtueResult<EnumBody>.fail(attr_res.err);
                }
                const name_opt = consumeIdent(arena, *inner);
                if (name_id := name_opt) {
                    let fields = Fields.unit();
                    if (next_id := inner.peek()) {
                        const ntok = arena.getToken(next_id);
                        if (ntok.isDelim(Delimiter.Parenthesis)) {
                            * = inner.next();
                            const f_res = Fields.parseParenGroup(arena, next_id);
                            if (!f_res.ok) {
                                return VirtueResult<EnumBody>.fail(f_res.err);
                            }
                            fields = f_res.value;
                        } else if (ntok.isDelim(Delimiter.Brace)) {
                            * = inner.next();
                            const f_res = Fields.parseBraceGroup(arena, next_id);
                            if (!f_res.ok) {
                                return VirtueResult<EnumBody>.fail(f_res.err);
                            }
                            fields = f_res.value;
                        }
                    }
                    let val = CpVec<usize>.new();
                    if (consumePunctIf(arena, *inner, '=') != null) {
                        const v_res = readTokensUntilPunct(arena, *inner, ",");
                        if (!v_res.ok) {
                            return VirtueResult<EnumBody>.fail(v_res.err);
                        }
                        val = v_res.value;
                    }
                    vars.push(EnumVariant{
                        name_id: name_id,
                        fields: fields,
                        value: val,
                        attributes: attr_res.value,
                    });
                    * = consumePunctIf(arena, *inner, ',');
                } else {
                    return VirtueResult<EnumBody>.fail(VirtueError.expectedIdent("enum variant name"));
                }
            }
            return VirtueResult<EnumBody>.success(EnumBody{ variants: vars });
        }
        return VirtueResult<EnumBody>.fail(VirtueError.unexpectedEof("enum body"));
    }
}

pub enum BodyKind {
    Struct,
    Enum,
}

pub struct Body {
    kind: BodyKind = BodyKind.Struct;
    struct_body: StructBody = StructBody{};
    enum_body: EnumBody = EnumBody{};

    pub fn isStruct(): bool {
        return _.kind == BodyKind.Struct;
    }

    pub fn isEnum(): bool {
        return _.kind == BodyKind.Enum;
    }
}

pub struct Parse {
    data_type: DataType = DataType.Struct;
    attributes: CpVec<Attribute> = CpVec<Attribute>.new();
    visibility: Visibility = Visibility{};
    name_id: usize = 0;
    generics: Generics = Generics.empty();
    generic_constraints: GenericConstraints = GenericConstraints.empty();
    body: Body = Body{};

    pub fn name(arena: TokenArena): []const u8 {
        return arena.tokenText(_.name_id);
    }

    pub fn isStruct(): bool {
        return _.data_type == DataType.Struct;
    }

    pub fn isEnum(): bool {
        return _.data_type == DataType.Enum;
    }

    pub static fn fromStr(arena: *TokenArena, src: []const u8): VirtueResult<Parse> {
        const ts_res = parseTokenStream(arena, src);
        if (!ts_res.ok) {
            return VirtueResult<Parse>.fail(ts_res.err);
        }
        return Parse.new(arena.*, ts_res.value);
    }

    pub static fn new(arena: TokenArena, stream: TokenStream): VirtueResult<Parse> {
        let cursor = TokenCursor.new(stream.asSlice());
        const attr_res = Attribute.tryTake(arena, *cursor);
        if (!attr_res.ok) {
            return VirtueResult<Parse>.fail(attr_res.err);
        }
        const vis_res = Visibility.tryTake(arena, *cursor);
        if (!vis_res.ok) {
            return VirtueResult<Parse>.fail(vis_res.err);
        }

        let dt = DataType.Struct;
        if (consumeIdentIf(arena, *cursor, "struct") != null) {
            dt = DataType.Struct;
        } else if (consumeIdentIf(arena, *cursor, "enum") != null) {
            dt = DataType.Enum;
        } else {
            return VirtueResult<Parse>.fail(VirtueError.invalidSyntax("struct or enum", "other"));
        }

        const name_opt = consumeIdent(arena, *cursor);
        if (name_id := name_opt) {
            const gen_res = Generics.tryTake(arena, *cursor);
            if (!gen_res.ok) {
                return VirtueResult<Parse>.fail(gen_res.err);
            }

            if (dt == DataType.Struct) {
                // Handle tuple struct where `where` comes AFTER `(...)`
                let is_tuple_first = false;
                if (peek_id := cursor.peek()) {
                    if (arena.getToken(peek_id).isDelim(Delimiter.Parenthesis)) {
                        is_tuple_first = true;
                    }
                }
                if (is_tuple_first) {
                    const grp_id = cursor.next() ?? 0;
                    const f_res = Fields.parseParenGroup(arena, grp_id);
                    if (!f_res.ok) {
                        return VirtueResult<Parse>.fail(f_res.err);
                    }
                    const wc_res = GenericConstraints.tryTake(arena, *cursor);
                    if (!wc_res.ok) {
                        return VirtueResult<Parse>.fail(wc_res.err);
                    }
                    * = consumePunctIf(arena, *cursor, ';');
                    return VirtueResult<Parse>.success(Parse{
                        data_type: dt,
                        attributes: attr_res.value,
                        visibility: vis_res.value,
                        name_id: name_id,
                        generics: gen_res.value,
                        generic_constraints: wc_res.value,
                        body: Body{
                            kind: BodyKind.Struct,
                            struct_body: StructBody{ fields: f_res.value },
                        },
                    });
                }

                const wc_res = GenericConstraints.tryTake(arena, *cursor);
                if (!wc_res.ok) {
                    return VirtueResult<Parse>.fail(wc_res.err);
                }
                const sb_res = StructBody.take(arena, *cursor);
                if (!sb_res.ok) {
                    return VirtueResult<Parse>.fail(sb_res.err);
                }
                return VirtueResult<Parse>.success(Parse{
                    data_type: dt,
                    attributes: attr_res.value,
                    visibility: vis_res.value,
                    name_id: name_id,
                    generics: gen_res.value,
                    generic_constraints: wc_res.value,
                    body: Body{
                        kind: BodyKind.Struct,
                        struct_body: sb_res.value,
                    },
                });
            }

            // Enum
            const wc_res = GenericConstraints.tryTake(arena, *cursor);
            if (!wc_res.ok) {
                return VirtueResult<Parse>.fail(wc_res.err);
            }
            const eb_res = EnumBody.take(arena, *cursor);
            if (!eb_res.ok) {
                return VirtueResult<Parse>.fail(eb_res.err);
            }
            return VirtueResult<Parse>.success(Parse{
                data_type: dt,
                attributes: attr_res.value,
                visibility: vis_res.value,
                name_id: name_id,
                generics: gen_res.value,
                generic_constraints: wc_res.value,
                body: Body{
                    kind: BodyKind.Enum,
                    enum_body: eb_res.value,
                },
            });
        }
        return VirtueResult<Parse>.fail(VirtueError.expectedIdent("struct or enum name"));
    }
}
