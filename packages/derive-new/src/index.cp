// Source: crates.io/derive-new@0.7.0 (https://github.com/nrc/derive-new, MIT) | Upstream LOC: 622 -> CP LOC: 531 (85.4%)
// `#[derive(new)]` constructor generator for structs and enums with `#[new(...)]` attributes.

const std = @import("std");

pub const DeriveNewError = error{
    UnionNotSupported,
    EmptyEnum,
    EnumDiscriminantNotSupported,
    InvalidNewAttribute,
    DuplicateNewAttribute,
    NonStringValueInNewAttr,
    UnsupportedOption,
    InvalidVisibility,
    MissingFieldIdent,
    OutOfMemory,
};

/// Field-level `#[new(...)]` attribute behavior.
pub enum FieldAttrKind {
    None,
    Default,
    Into,
    IntoIter,
    Value,
}

/// Parsed `#[new(...)]` attribute for a single struct or enum variant field.
pub struct FieldAttr {
    pub kind: FieldAttrKind,
    /// Expression string for `Value` or item type string for `IntoIter`.
    pub payload: []const u8,

    pub static fn none(): FieldAttr {
        return .{ .kind = .None, .payload = "" };
    }

    pub static fn defaultAttr(): FieldAttr {
        return .{ .kind = .Default, .payload = "" };
    }

    pub static fn intoAttr(): FieldAttr {
        return .{ .kind = .Into, .payload = "" };
    }

    pub static fn intoIterAttr(item_ty: []const u8): FieldAttr {
        return .{ .kind = .IntoIter, .payload = item_ty };
    }

    pub static fn valueAttr(expr: []const u8): FieldAttr {
        return .{ .kind = .Value, .payload = expr };
    }

    /// Format the field initializer expression for the generated constructor body.
    pub fn asTokens(allocator: std.mem.Allocator, name: []const u8): ![]u8 {
        return switch (_.kind) {
            .None => allocator.dupe(u8, name),
            .Default => allocator.dupe(u8, "::core::default::Default::default()"),
            .Into => std.fmt.allocPrint(allocator, "::core::convert::Into::into({s})", .{name}),
            .IntoIter => std.fmt.allocPrint(
                allocator,
                "::core::iter::Iterator::collect(::core::iter::IntoIterator::into_iter({s}))",
                .{name},
            ),
            .Value => allocator.dupe(u8, _.payload),
        };
    }
}

/// Container-level `#[new(visibility = "...")]` options.
pub struct NewOptions {
    pub visibility: []const u8,

    pub static fn defaultOptions(): NewOptions {
        return .{ .visibility = "pub" };
    }

    /// Validate a Rust visibility string (`""`, `"pub"`, `"pub(crate)"`, `"pub(super)"`, `"pub(in ...)"`).
    pub static fn isValidVisibility(vis: []const u8): bool {
        const trimmed = std.mem.trim(u8, vis, " \t\r\n");
        if (trimmed.len == 0) return true;
        if (std.mem.eql(u8, trimmed, "pub")) return true;
        if (std.mem.startsWith(u8, trimmed, "pub(") and trimmed[trimmed.len - 1] == ')') {
            return trimmed.len > 5;
        }
        return false;
    }

    /// Parse container-level `#[new(visibility = "...")]` attributes.
    pub static fn fromAttributes(attrs: []const []const u8): !NewOptions {
        let vis: []const u8 = "pub";
        let i: usize = 0;
        while (i < attrs.len) {
            const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
            if (inner := extractNewParenBody(raw)) {
                const body = std.mem.trim(u8, inner, " \t\r\n");
                if (std.mem.startsWith(u8, body, "visibility")) {
                    const rest = std.mem.trimStart(u8, body[10..], " \t\r\n");
                    if (rest.len == 0 or rest[0] != '=') return DeriveNewError.InvalidNewAttribute;
                    const val = std.mem.trim(u8, rest[1..], " \t\r\n");
                    const unquoted = unquoteStringLiteral(val) orelse return DeriveNewError.NonStringValueInNewAttr;
                    if (!NewOptions.isValidVisibility(unquoted)) return DeriveNewError.InvalidVisibility;
                    vis = unquoted;
                } else {
                    return DeriveNewError.UnsupportedOption;
                }
            }
            i += 1;
        }
        return .{ .visibility = vis };
    }
}

/// Extract the `...` inside `new(...)` or `path::new(...)`. Returns `null` if not a `new(...)` attr.
pub fn extractNewParenBody(raw_attr: []const u8): ([]const u8)? {
    const trimmed = std.mem.trim(u8, raw_attr, " \t\r\n");
    const open_idx = std.mem.indexOfScalar(u8, trimmed, '(') orelse return null;
    if (trimmed[trimmed.len - 1] != ')') return null;
    const head = std.mem.trim(u8, trimmed[0..open_idx], " \t\r\n");
    // Check last path segment is `new`
    let last_seg = head;
    if (sep := std.mem.lastIndexOf(u8, head, "::")) {
        last_seg = head[sep + 2 ..];
    }
    if (!std.mem.eql(u8, last_seg, "new")) return null;
    return trimmed[open_idx + 1 .. trimmed.len - 1];
}

/// Strip surrounding double quotes from a string literal, returning `null` if not quoted.
pub fn unquoteStringLiteral(s: []const u8): ([]const u8)? {
    const t = std.mem.trim(u8, s, " \t\r\n");
    if (t.len < 2 or t[0] != '"' or t[t.len - 1] != '"') return null;
    return t[1 .. t.len - 1];
}

/// Parse field-level `#[new(...)]` attributes.
pub fn parseFieldAttr(attrs: []const []const u8): !FieldAttr {
    let found = false;
    let result = FieldAttr.none();
    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        if (std.mem.eql(u8, raw, "new")) {
            return DeriveNewError.InvalidNewAttribute;
        }
        if (inner := extractNewParenBody(raw)) {
            if (found) return DeriveNewError.DuplicateNewAttribute;
            found = true;
            const body = std.mem.trim(u8, inner, " \t\r\n");
            if (std.mem.eql(u8, body, "default")) {
                result = FieldAttr.defaultAttr();
            } else if (std.mem.eql(u8, body, "into")) {
                result = FieldAttr.intoAttr();
            } else if (eq := std.mem.indexOfScalar(u8, body, '=')) {
                const key = std.mem.trim(u8, body[0..eq], " \t\r\n");
                const val = std.mem.trim(u8, body[eq + 1 ..], " \t\r\n");
                const unquoted = unquoteStringLiteral(val) orelse return DeriveNewError.NonStringValueInNewAttr;
                if (std.mem.eql(u8, key, "into_iter")) {
                    result = FieldAttr.intoIterAttr(unquoted);
                } else if (std.mem.eql(u8, key, "value")) {
                    result = FieldAttr.valueAttr(unquoted);
                } else {
                    return DeriveNewError.InvalidNewAttribute;
                }
            } else {
                return DeriveNewError.InvalidNewAttribute;
            }
        }
        i += 1;
    }
    return result;
}

/// Check whether a raw attribute string is a parent lint attribute (`allow`, `deny`, `forbid`, `warn`)
/// or a `cfg_attr(..., allow|deny|forbid|warn(...))` attribute.
pub fn isLintAttr(raw_attr: []const u8): bool {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (std.mem.startsWith(u8, t, "allow(") or
        std.mem.startsWith(u8, t, "deny(") or
        std.mem.startsWith(u8, t, "forbid(") or
        std.mem.startsWith(u8, t, "warn("))
    {
        return true;
    }
    if (std.mem.startsWith(u8, t, "cfg_attr(") and t[t.len - 1] == ')') {
        const inner = t[9 .. t.len - 1];
        if (comma := std.mem.indexOfScalar(u8, inner, ',')) {
            const second = std.mem.trim(u8, inner[comma + 1 ..], " \t\r\n");
            return std.mem.startsWith(u8, second, "allow(") or
                std.mem.startsWith(u8, second, "deny(") or
                std.mem.startsWith(u8, second, "forbid(") or
                std.mem.startsWith(u8, second, "warn(");
        }
    }
    return false;
}

/// Collect all parent lint attributes that should be forwarded onto generated constructors.
pub fn collectParentLintAttrs(allocator: std.mem.Allocator, attrs: []const []const u8): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < attrs.len) {
        if (isLintAttr(attrs[i])) {
            try out.append(allocator, attrs[i]);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Check whether a Rust type path ends in `PhantomData` (ignoring generic args like `PhantomData<T>`).
pub fn isPhantomDataType(ty: []const u8): bool {
    const trimmed = std.mem.trim(u8, ty, " \t\r\n");
    const base_end = std.mem.indexOfScalar(u8, trimmed, '<') orelse trimmed.len;
    const base = std.mem.trim(u8, trimmed[0..base_end], " \t\r\n");
    let last_seg = base;
    if (sep := std.mem.lastIndexOf(u8, base, "::")) {
        last_seg = base[sep + 2 ..];
    }
    return std.mem.eql(u8, last_seg, "PhantomData");
}

/// Convert a PascalCase / camelCase identifier to `snake_case`, matching upstream `to_snake_case`.
pub fn toSnakeCase(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let acc: std.ArrayListUnmanaged(u8) = .empty;
    errdefer acc.deinit(allocator);

    let prev: u8? = null;
    let ch: u8? = null;
    let i: usize = 0;
    while (i < s.len) {
        const next = s[i];
        if (c := ch) {
            if (p := prev) {
                const c_upper = c >= 'A' and c <= 'Z';
                const p_lower = p >= 'a' and p <= 'z';
                const p_num = p >= '0' and p <= '9';
                const p_upper = p >= 'A' and p <= 'Z';
                const n_lower = next >= 'a' and next <= 'z';
                if (c_upper and (p_lower or p_num or (p_upper and n_lower))) {
                    try acc.append(allocator, '_');
                }
            }
            try acc.append(allocator, std.ascii.toLower(c));
        }
        prev = ch;
        ch = next;
        i += 1;
    }
    if (last := ch) {
        if (p := prev) {
            const p_lower = p >= 'a' and p <= 'z';
            const p_num = p >= '0' and p <= '9';
            const l_upper = last >= 'A' and last <= 'Z';
            if ((p_lower or p_num) and l_upper) {
                try acc.append(allocator, '_');
            }
        }
        try acc.append(allocator, std.ascii.toLower(last));
    }
    return acc.toOwnedSlice(allocator);
}

/// Field layout kind (`Named`, `Unnamed`, `Unit`).
pub enum FieldsKind {
    Named,
    Unnamed,
    Unit,
}

/// Top-level data kind (`Struct`, `Enum`, `Union`).
pub enum DataKind {
    Struct,
    Enum,
    Union,
}

/// Field definition inside a struct or enum variant.
pub struct FieldDef {
    pub name: ([]const u8)?,
    pub ty: []const u8,
    pub attrs: []const []const u8,

    pub static fn named(name: []const u8, ty: []const u8, attrs: []const []const u8): FieldDef {
        return .{ .name = name, .ty = ty, .attrs = attrs };
    }

    pub static fn unnamed(ty: []const u8, attrs: []const []const u8): FieldDef {
        return .{ .name = null, .ty = ty, .attrs = attrs };
    }
}

/// Enum variant definition.
pub struct VariantDef {
    pub ident: []const u8,
    pub has_discriminant: bool,
    pub fields_kind: FieldsKind,
    pub fields: []const FieldDef,
}

/// Input specification for `#[derive(new)]`.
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

/// Processed field metadata used to emit constructor parameters and initializers.
pub struct FieldExt {
    pub ty: []const u8,
    pub attr: FieldAttr,
    pub ident: []u8,
    pub named: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.ident);
    }

    pub static fn fromField(allocator: std.mem.Allocator, field: FieldDef, idx: usize, named: bool): !FieldExt {
        const attr = try parseFieldAttr(field.attrs);
        const ident = if (named) blk: {
            const n = field.name orelse return DeriveNewError.MissingFieldIdent;
            break :blk try allocator.dupe(u8, n);
        } else try std.fmt.allocPrint(allocator, "f{d}", .{idx});
        return .{
            .ty = field.ty,
            .attr = attr,
            .ident = ident,
            .named = named,
        };
    }

    pub fn isPhantomData(): bool {
        return isPhantomDataType(_.ty);
    }

    /// Format constructor argument (`ident: Type`), or `null` if omitted from parameters.
    pub fn asArg(allocator: std.mem.Allocator): !(([]u8)?) {
        if (_.isPhantomData()) return null;
        return switch (_.attr.kind) {
            .Default => null,
            .Value => null,
            .Into => try std.fmt.allocPrint(allocator, "{s}: impl ::core::convert::Into<{s}>", .{ _.ident, _.ty }),
            .IntoIter => try std.fmt.allocPrint(
                allocator,
                "{s}: impl ::core::iter::IntoIterator<Item = {s}>",
                .{ _.ident, _.attr.payload },
            ),
            .None => try std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.ident, _.ty }),
        };
    }

    /// Format field initializer inside the struct/tuple constructor expression.
    pub fn asInit(allocator: std.mem.Allocator): ![]u8 {
        const init_expr = if (_.isPhantomData())
            try allocator.dupe(u8, "::core::marker::PhantomData")
        else
            try _.attr.asTokens(allocator, _.ident);
        defer allocator.free(init_expr);
        if (_.named) {
            return std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.ident, init_expr });
        }
        return allocator.dupe(u8, init_expr);
    }
}

/// Generate a single `impl ... { fn new[_variant](...) -> Self { ... } }` block.
pub fn generateConstructorImpl(
    allocator: std.mem.Allocator,
    input: DeriveInput,
    fields_kind: FieldsKind,
    fields: []const FieldDef,
    variant_name: ([]const u8)?,
    options: NewOptions,
): ![]u8 {
    const named = fields_kind == .Named;
    const unit = fields_kind == .Unit;

    let exts: std.ArrayListUnmanaged(FieldExt) = .empty;
    defer {
        let k: usize = 0;
        while (k < exts.items.len) {
            exts.items[k].deinit(allocator);
            k += 1;
        }
        exts.deinit(allocator);
    }

    if (!unit) {
        let i: usize = 0;
        while (i < fields.len) {
            try exts.append(allocator, try FieldExt.fromField(allocator, fields[i], i, named));
            i += 1;
        }
    }

    let args_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer args_buf.deinit(allocator);
    let inits_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer inits_buf.deinit(allocator);

    let arg_count: usize = 0;
    let i: usize = 0;
    while (i < exts.items.len) {
        const arg_opt = try exts.items[i].asArg(allocator);
        if (arg := arg_opt) {
            defer allocator.free(arg);
            if (arg_count > 0) try args_buf.appendSlice(allocator, ", ");
            try args_buf.appendSlice(allocator, arg);
            arg_count += 1;
        }
        const init_s = try exts.items[i].asInit(allocator);
        defer allocator.free(init_s);
        if (i > 0) try inits_buf.appendSlice(allocator, ", ");
        try inits_buf.appendSlice(allocator, init_s);
        i += 1;
    }

    const body_init = if (unit)
        try allocator.dupe(u8, "")
    else if (named)
        try std.fmt.allocPrint(allocator, " {{ {s} }}", .{inits_buf.items})
    else
        try std.fmt.allocPrint(allocator, "({s})", .{inits_buf.items});
    defer allocator.free(body_init);

    let fn_name: []u8 = undefined;
    let qual: []u8 = undefined;
    let doc: []u8 = undefined;
    if (v := variant_name) {
        const snake = try toSnakeCase(allocator, v);
        defer allocator.free(snake);
        fn_name = try std.fmt.allocPrint(allocator, "new_{s}", .{snake});
        errdefer allocator.free(fn_name);
        qual = try std.fmt.allocPrint(allocator, "::{s}", .{v});
        errdefer allocator.free(qual);
        doc = try std.fmt.allocPrint(allocator, "Constructs a new `{s}::{s}`.", .{ input.ident, v });
    } else {
        fn_name = try allocator.dupe(u8, "new");
        errdefer allocator.free(fn_name);
        qual = try allocator.dupe(u8, "");
        errdefer allocator.free(qual);
        doc = try std.fmt.allocPrint(allocator, "Constructs a new `{s}`.", .{input.ident});
    }
    defer allocator.free(fn_name);
    defer allocator.free(qual);
    defer allocator.free(doc);

    const lints = try collectParentLintAttrs(allocator, input.attrs);
    defer allocator.free(lints);
    let lint_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer lint_buf.deinit(allocator);
    let li: usize = 0;
    while (li < lints.len) {
        try lint_buf.appendSlice(allocator, "    #[");
        try lint_buf.appendSlice(allocator, lints[li]);
        try lint_buf.appendSlice(allocator, "]\n");
        li += 1;
    }

    const vis_prefix = if (options.visibility.len > 0)
        try std.fmt.allocPrint(allocator, "{s} ", .{options.visibility})
    else
        try allocator.dupe(u8, "");
    defer allocator.free(vis_prefix);

    return std.fmt.allocPrint(
        allocator,
        "impl{s} {s}{s}{s} {{\n    #[doc = \"{s}\"]\n{s}    {s}fn {s}({s}) -> Self {{\n        {s}{s}{s}\n    }}\n}}",
        .{
            input.impl_generics,
            input.ident,
            input.ty_generics,
            input.where_clause,
            doc,
            lint_buf.items,
            vis_prefix,
            fn_name,
            args_buf.items,
            input.ident,
            qual,
            body_init,
        },
    );
}

/// Top-level `#[derive(new)]` codegen entry point for structs and enums.
pub fn deriveNew(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    const options = try NewOptions.fromAttributes(input.attrs);
    switch (input.data_kind) {
        .Union => return DeriveNewError.UnionNotSupported,
        .Struct => return generateConstructorImpl(
            allocator,
            input,
            input.struct_fields_kind,
            input.struct_fields,
            null,
            options,
        ),
        .Enum => {
            if (input.variants.len == 0) return DeriveNewError.EmptyEnum;
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(allocator);
            let i: usize = 0;
            while (i < input.variants.len) {
                const v = input.variants[i];
                if (v.has_discriminant) return DeriveNewError.EnumDiscriminantNotSupported;
                const block = try generateConstructorImpl(
                    allocator,
                    input,
                    v.fields_kind,
                    v.fields,
                    v.ident,
                    options,
                );
                defer allocator.free(block);
                if (i > 0) try out.appendSlice(allocator, "\n\n");
                try out.appendSlice(allocator, block);
                i += 1;
            }
            return out.toOwnedSlice(allocator);
        },
    }
}
