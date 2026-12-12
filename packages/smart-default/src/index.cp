// Source: crates.io/smart-default@0.7.1 (https://github.com/idanarye/rust-smart-default, MIT) | Upstream LOC: 341 -> CP LOC: 348 (102.1%)
// `#[derive(SmartDefault)]` attribute parser and `impl Default` codegen for structs and enums.

const std = @import("std");

pub const SmartDefaultError = error{
    MultipleDefaultAttributes,
    VariantDefaultHasValue,
    NoDefaultVariant,
    MultipleDefaultVariants,
    FieldDefaultMissingValue,
    UnionNotSupported,
    InvalidCodeHack,
    OutOfMemory,
};

/// Conversion strategy applied to a `#[default = ...]` expression.
pub enum ConversionStrategy {
    NoConversion,
    Into,
}

/// Kind of `#[default]` attribute syntax.
pub enum DefaultAttrKind {
    /// `#[default]` (marker only, valid on enum variants)
    Path,
    /// `#[default = expr]`
    NameValue,
    /// `#[default(expr)]`
    List,
    /// `#[default(_code = "...")]`
    CodeHack,
}

/// Parsed `#[default ...]` attribute on a field or enum variant.
pub struct DefaultAttr {
    pub kind: DefaultAttrKind,
    pub code: ([]const u8)?,
    pub explicit_strategy: ConversionStrategy?,

    pub static fn marker(): DefaultAttr {
        return .{
            .kind = .Path,
            .code = null,
            .explicit_strategy = null,
        };
    }

    pub static fn nameValue(expr: []const u8): DefaultAttr {
        return .{
            .kind = .NameValue,
            .code = expr,
            .explicit_strategy = null,
        };
    }

    pub static fn list(expr: []const u8): DefaultAttr {
        return .{
            .kind = .List,
            .code = expr,
            .explicit_strategy = null,
        };
    }

    pub static fn codeHack(raw_code: []const u8): DefaultAttr {
        return .{
            .kind = .CodeHack,
            .code = raw_code,
            .explicit_strategy = .NoConversion,
        };
    }

    /// Determine whether the default expression should be wrapped in `.into()`.
    /// Mirrors upstream: string literals (`"..."`) and byte string literals (`b"..."`)
    /// use `ConversionStrategy.Into` unless `_code = "..."` explicitly disabled conversion.
    pub fn conversionStrategy(): ConversionStrategy {
        if (s := _.explicit_strategy) {
            return s;
        }
        const raw = _.code orelse return .NoConversion;
        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (isStrOrByteStrLiteral(trimmed)) {
            return .Into;
        }
        return .NoConversion;
    }
}

/// Return true if `s` is a Rust string literal (`"..."`, `r"..."`, `r#"..."#`)
/// or byte string literal (`b"..."`, `br"..."`, `br#"..."#`).
pub fn isStrOrByteStrLiteral(s: []const u8): bool {
    if (s.len < 2) return false;
    if (s[0] == '"' and s[s.len - 1] == '"') return true;
    if (s.len >= 3 and s[0] == 'b' and s[1] == '"' and s[s.len - 1] == '"') return true;
    if (s.len >= 3 and s[0] == 'r' and (s[1] == '"' or s[1] == '#')) return true;
    if (s.len >= 4 and s[0] == 'b' and s[1] == 'r' and (s[2] == '"' or s[2] == '#')) return true;
    return false;
}

/// Parse a `#[default(...)]` token body, detecting `_code = "..."` hack syntax.
pub fn parseDefaultList(inner: []const u8): !DefaultAttr {
    const trimmed = std.mem.trim(u8, inner, " \t\r\n");
    if (std.mem.startsWith(u8, trimmed, "_code")) {
        const rest = std.mem.trimStart(u8, trimmed[5..], " \t\r\n");
        if (rest.len == 0 or rest[0] != '=') return SmartDefaultError.InvalidCodeHack;
        const val = std.mem.trim(u8, rest[1..], " \t\r\n");
        if (val.len < 2 or val[0] != '"' or val[val.len - 1] != '"') {
            return SmartDefaultError.InvalidCodeHack;
        }
        return DefaultAttr.codeHack(val[1 .. val.len - 1]);
    }
    return DefaultAttr.list(trimmed);
}

/// Parse a raw attribute string like `default`, `default = 12`, `default(Some(0))`,
/// or `default(_code = "vec![1, 2, 3]")`. Returns `null` if not a `default` attribute.
pub fn parseAttribute(raw_attr: []const u8): !(DefaultAttr?) {
    const trimmed = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (!std.mem.startsWith(u8, trimmed, "default")) return null;
    const after = trimmed[7..];
    if (after.len == 0) return DefaultAttr.marker();
    if (after[0] == '(') {
        if (after[after.len - 1] != ')') return SmartDefaultError.InvalidCodeHack;
        return try parseDefaultList(after[1 .. after.len - 1]);
    }
    const ws = std.mem.trimStart(u8, after, " \t\r\n");
    if (ws.len == 0) return DefaultAttr.marker();
    if (ws[0] == '=') {
        const expr = std.mem.trim(u8, ws[1..], " \t\r\n");
        if (expr.len == 0) return SmartDefaultError.FieldDefaultMissingValue;
        return DefaultAttr.nameValue(expr);
    }
    if (ws[0] == '(' and ws[ws.len - 1] == ')') {
        return try parseDefaultList(ws[1 .. ws.len - 1]);
    }
    return null;
}

/// Find at most one `#[default ...]` attribute from a slice of raw attribute strings.
pub fn findOnlyDefaultAttr(attrs: []const []const u8): !(DefaultAttr?) {
    let found: DefaultAttr? = null;
    let i: usize = 0;
    while (i < attrs.len) {
        const parsed_opt = try parseAttribute(attrs[i]);
        if (parsed := parsed_opt) {
            if (found != null) return SmartDefaultError.MultipleDefaultAttributes;
            found = parsed;
        }
        i += 1;
    }
    return found;
}

/// Field layout kind matching `syn::Fields`.
pub enum FieldsKind {
    Named,
    Unnamed,
    Unit,
}

/// Single field in a struct or enum variant.
pub struct FieldDef {
    pub name: ([]const u8)?,
    pub attrs: []const []const u8,

    pub static fn named(name: []const u8, attrs: []const []const u8): FieldDef {
        return .{ .name = name, .attrs = attrs };
    }

    pub static fn unnamed(attrs: []const []const u8): FieldDef {
        return .{ .name = null, .attrs = attrs };
    }
}

/// Enum variant definition.
pub struct VariantDef {
    pub ident: []const u8,
    pub attrs: []const []const u8,
    pub fields_kind: FieldsKind,
    pub fields: []const FieldDef,
}

/// Top-level data kind for `DeriveInput`.
pub enum DataKind {
    Struct,
    Enum,
    Union,
}

/// Input specification for `#[derive(SmartDefault)]`.
pub struct DeriveInput {
    pub ident: []const u8,
    pub impl_generics: []const u8,
    pub ty_generics: []const u8,
    pub where_clause: []const u8,
    pub data_kind: DataKind,
    pub struct_fields_kind: FieldsKind,
    pub struct_fields: []const FieldDef,
    pub variants: []const VariantDef,
}

/// Rendered expression and doc string for a single field's default value.
pub struct FieldDefault {
    pub expr: []u8,
    pub doc: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.expr);
        allocator.free(_.doc);
    }
}

/// Compute the default expression and doc text for one field.
pub fn fieldDefaultExprAndDoc(allocator: std.mem.Allocator, field: FieldDef): !FieldDefault {
    const attr_opt = try findOnlyDefaultAttr(field.attrs);
    if (default_attr := attr_opt) {
        const raw_code = default_attr.code orelse return SmartDefaultError.FieldDefaultMissingValue;
        const strategy = default_attr.conversionStrategy();
        const expr = switch (strategy) {
            .NoConversion => try allocator.dupe(u8, raw_code),
            .Into => try std.fmt.allocPrint(allocator, "({s}).into()", .{raw_code}),
        };
        errdefer allocator.free(expr);
        const doc = try allocator.dupe(u8, expr);
        return .{ .expr = expr, .doc = doc };
    }
    const expr = try allocator.dupe(u8, "Default::default()");
    errdefer allocator.free(expr);
    const doc = try allocator.dupe(u8, "Default::default()");
    return .{ .expr = expr, .doc = doc };
}

/// Rendered body tokens and doc string for a struct or enum variant.
pub struct BodyTokens {
    pub body: []u8,
    pub doc: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.body);
        allocator.free(_.doc);
    }
}

/// Build the `{ ... }`, `(...)`, or empty unit body and its documentation string.
pub fn defaultBody(allocator: std.mem.Allocator, kind: FieldsKind, fields: []const FieldDef): !BodyTokens {
    let body: std.ArrayListUnmanaged(u8) = .empty;
    errdefer body.deinit(allocator);
    let doc: std.ArrayListUnmanaged(u8) = .empty;
    errdefer doc.deinit(allocator);

    switch (kind) {
        .Named => {
            try body.appendSlice(allocator, " {\n");
            try doc.appendSlice(allocator, " {");
            let i: usize = 0;
            while (i < fields.len) {
                const fname = fields[i].name orelse "_";
                let fd = try fieldDefaultExprAndDoc(allocator, fields[i]);
                defer fd.deinit(allocator);
                try body.appendSlice(allocator, "    ");
                try body.appendSlice(allocator, fname);
                try body.appendSlice(allocator, ": ");
                try body.appendSlice(allocator, fd.expr);
                if (i + 1 < fields.len) try body.append(allocator, ',');
                try body.append(allocator, '\n');

                try doc.appendSlice(allocator, "\n    ");
                try doc.appendSlice(allocator, fname);
                try doc.appendSlice(allocator, ": ");
                try doc.appendSlice(allocator, fd.doc);
                if (i + 1 < fields.len) try doc.append(allocator, ',');
                i += 1;
            }
            if (fields.len > 0) try doc.append(allocator, '\n');
            try body.append(allocator, '}');
            try doc.append(allocator, '}');
        },
        .Unnamed => {
            try body.append(allocator, '(');
            try doc.append(allocator, '(');
            let i: usize = 0;
            while (i < fields.len) {
                let fd = try fieldDefaultExprAndDoc(allocator, fields[i]);
                defer fd.deinit(allocator);
                if (i > 0) {
                    try body.appendSlice(allocator, ", ");
                    try doc.appendSlice(allocator, ", ");
                }
                try body.appendSlice(allocator, fd.expr);
                try doc.appendSlice(allocator, fd.doc);
                i += 1;
            }
            try body.append(allocator, ')');
            try doc.append(allocator, ')');
        },
        .Unit => {},
    }

    const body_slice = try body.toOwnedSlice(allocator);
    errdefer allocator.free(body_slice);
    const doc_slice = try doc.toOwnedSlice(allocator);
    return .{ .body = body_slice, .doc = doc_slice };
}

/// Generate the complete `#[automatically_derived] impl Default for ...` output.
pub fn deriveSmartDefault(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    let default_expr: []u8 = undefined;
    let doc_text: []u8 = undefined;

    switch (input.data_kind) {
        .Struct => {
            let bt = try defaultBody(allocator, input.struct_fields_kind, input.struct_fields);
            defer bt.deinit(allocator);
            default_expr = try std.fmt.allocPrint(allocator, "{s}{s}", .{ input.ident, bt.body });
            errdefer allocator.free(default_expr);
            doc_text = try std.fmt.allocPrint(allocator, "Return `{s}{s}`", .{ input.ident, bt.doc });
        },
        .Enum => {
            let chosen: usize? = null;
            let i: usize = 0;
            while (i < input.variants.len) {
                const meta_opt = try findOnlyDefaultAttr(input.variants[i].attrs);
                if (def_meta := meta_opt) {
                    if (def_meta.code != null) return SmartDefaultError.VariantDefaultHasValue;
                    if (chosen != null) return SmartDefaultError.MultipleDefaultVariants;
                    chosen = i;
                }
                i += 1;
            }
            const idx = chosen orelse return SmartDefaultError.NoDefaultVariant;
            const v = input.variants[idx];
            let bt = try defaultBody(allocator, v.fields_kind, v.fields);
            defer bt.deinit(allocator);
            default_expr = try std.fmt.allocPrint(allocator, "{s}::{s}{s}", .{ input.ident, v.ident, bt.body });
            errdefer allocator.free(default_expr);
            doc_text = try std.fmt.allocPrint(allocator, "Return `{s}::{s}{s}`", .{ input.ident, v.ident, bt.doc });
        },
        .Union => return SmartDefaultError.UnionNotSupported,
    }
    defer allocator.free(default_expr);
    defer allocator.free(doc_text);

    return std.fmt.allocPrint(
        allocator,
        "#[automatically_derived]\nimpl{s} Default for {s}{s}{s} {{\n    #[doc = \"{s}\"]\n    fn default() -> Self {{\n        {s}\n    }}\n}}",
        .{ input.impl_generics, input.ident, input.ty_generics, input.where_clause, doc_text, default_expr },
    );
}
