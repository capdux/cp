// Shared AST input descriptors, error set, and attribute inspectors for `ast_node`.

const std = @import("std");

pub const AstNodeError = error{
    UnionUnsupported,
    EmptyEnum,
    AstSerdeEnumAcceptsNoArgs,
    UnknownAstNodeOption,
    UnexpectedAstNodeArgs,
    MissingSpanField,
    MissingSpanLoOrHi,
    UnknownSpanAttr,
    NonEnumForDeserializeEnum,
    EnumVariantMustBeSingleUnnamed,
    EnumVariantMissingTag,
    InvalidTagAttribute,
    MoreThanOneUnnamedField,
    InconsistentEnumMemberTypes,
    UnknownVariantMustBeFirst,
    UnknownVariantHasDiscriminant,
    UnknownVariantHasWith,
    UnknownVariantNotAllowedInStructEnum,
    InvalidUnknownVariantFields,
    UnitVariantHasWith,
    BothWithAndIgnoreOnField,
    OutOfMemory,
};

pub enum FieldsKind {
    Named,
    Unnamed,
    Unit,
}

pub struct FieldDef {
    pub ident: ([]const u8)?,
    pub ty: []const u8,
    pub attrs: []const []const u8,

    pub static fn named(ident: []const u8, ty: []const u8, attrs: []const []const u8): FieldDef {
        return .{ .ident = ident, .ty = ty, .attrs = attrs };
    }

    pub static fn unnamed(ty: []const u8, attrs: []const []const u8): FieldDef {
        return .{ .ident = null, .ty = ty, .attrs = attrs };
    }
}

pub struct VariantDef {
    pub ident: []const u8,
    pub attrs: []const []const u8,
    pub fields_kind: FieldsKind,
    pub fields: []const FieldDef,
    pub discriminant: u32?,
}

pub enum DataKind {
    Struct,
    Enum,
    Union,
}

pub struct DeriveInput {
    pub ident: []const u8,
    pub impl_generics: []const u8,
    pub ty_generics: []const u8,
    pub where_clause: []const u8,
    pub attrs: []const []const u8,
    pub data_kind: DataKind,
    pub struct_fields_kind: FieldsKind,
    pub struct_fields: []const FieldDef,
    pub variants: []const VariantDef,
}

pub enum EnumEncodingKind {
    Unit,
    One,
    Struct,
}

/// Extract inner `(...)` text for an attribute named `attr_name`, or `null` if not matching.
pub fn extractAttrParen(raw_attr: []const u8, attr_name: []const u8): ([]const u8)? {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (!std.mem.startsWith(u8, t, attr_name)) return null;
    const after = std.mem.trimStart(u8, t[attr_name.len..], " \t\r\n");
    if (after.len < 2 or after[0] != '(' or after[after.len - 1] != ')') return null;
    return std.mem.trim(u8, after[1 .. after.len - 1], " \t\r\n");
}

/// Return true if `raw_attr` is an attribute with path `attr_name` (either `name` or `name(...)`).
pub fn isAttrName(raw_attr: []const u8, attr_name: []const u8): bool {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (!std.mem.startsWith(u8, t, attr_name)) return false;
    if (t.len == attr_name.len) return true;
    const next = t[attr_name.len];
    return next == '(' or next == ' ' or next == '\t' or next == '=';
}

/// Check for `#[encoding(unknown)]`.
pub fn isEncodingUnknown(attrs: []const []const u8): bool {
    let i: usize = 0;
    while (i < attrs.len) {
        if (inner := extractAttrParen(attrs[i], "encoding")) {
            if (std.mem.indexOf(u8, inner, "unknown") != null) return true;
        }
        i += 1;
    }
    return false;
}

/// Check for `#[encoding(ignore)]`.
pub fn isEncodingIgnore(attrs: []const []const u8): bool {
    let i: usize = 0;
    while (i < attrs.len) {
        if (inner := extractAttrParen(attrs[i], "encoding")) {
            if (std.mem.indexOf(u8, inner, "ignore") != null) return true;
        }
        i += 1;
    }
    return false;
}

/// Extract `Path` from `#[encoding(with = "Path")]`, or `null` if absent.
pub fn encodingWith(attrs: []const []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < attrs.len) {
        if (inner := extractAttrParen(attrs[i], "encoding")) {
            if (pos := std.mem.indexOf(u8, inner, "with")) {
                const after = std.mem.trimStart(u8, inner[pos + 4 ..], " \t\r\n");
                if (after.len > 0 and after[0] == '=') {
                    const val = std.mem.trim(u8, after[1..], " \t\r\n");
                    if (val.len >= 2 and val[0] == '"') {
                        if (end_q := std.mem.indexOfScalarPos(u8, val, 1, '"')) {
                            return val[1..end_q];
                        }
                    }
                }
            }
        }
        i += 1;
    }
    return null;
}

/// Check for `#[span(unknown)]`.
pub fn isSpanUnknown(attrs: []const []const u8): bool {
    let i: usize = 0;
    while (i < attrs.len) {
        if (inner := extractAttrParen(attrs[i], "span")) {
            if (std.mem.indexOf(u8, inner, "unknown") != null) return true;
        }
        i += 1;
    }
    return false;
}

/// Check for bare `#[span]` or `#[span()]`.
pub fn hasEmptySpanAttr(attrs: []const []const u8): bool {
    let i: usize = 0;
    while (i < attrs.len) {
        const t = std.mem.trim(u8, attrs[i], " \t\r\n");
        if (std.mem.eql(u8, t, "span")) return true;
        if (inner := extractAttrParen(t, "span")) {
            if (inner.len == 0) return true;
        }
        i += 1;
    }
    return false;
}

/// Classify non-unknown enum variants into `Unit`, `One`, or `Struct` encoding strategy.
pub fn classifyEnumEncoding(variants: []const VariantDef): !EnumEncodingKind {
    let sum: EnumEncodingKind? = null;
    let i: usize = 0;
    while (i < variants.len) {
        const v = variants[i];
        if (isEncodingUnknown(v.attrs)) {
            i += 1;
            continue;
        }
        let ty: EnumEncodingKind = .Unit;
        switch (v.fields_kind) {
            .Named => ty = .Struct,
            .Unit => ty = .Unit,
            .Unnamed => {
                if (v.fields.len == 1) {
                    ty = .One;
                } else {
                    return AstNodeError.MoreThanOneUnnamedField;
                }
            },
        }
        if (cur := sum) {
            if ((cur == .Unit and ty == .One) or (cur == .One and ty == .Unit) or ty == .Struct) {
                sum = .Struct;
            }
        } else {
            sum = ty;
        }
        i += 1;
    }
    return sum orelse AstNodeError.EmptyEnum;
}
