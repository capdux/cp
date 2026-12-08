// Source: crates.io/structmeta@0.4.0 (https://github.com/frozenlib/structmeta, MIT OR Apache-2.0) | Upstream LOC: 1486 -> CP LOC: 1206 (81.2%)
// Struct-based attribute argument parser (`StructMeta`, `Flag`, `NameValue`, `NameArgs`, `Name`) and `ToTokens` renderer.

const std = @import("std");
import * as at from "./arg_types.cp";
import * as parser_mod from "./parser.cp";

pub const Span = at.Span;
pub const Flag = at.Flag;
pub const NameValue = at.NameValue;
pub const NameArgs = at.NameArgs;
pub const Name = at.Name;
pub const Delimiter = at.Delimiter;
pub const ArgKind = at.ArgKind;
pub const ParsedArg = at.ParsedArg;
pub const LiteralKind = at.LiteralKind;
pub const classifyValue = at.classifyValue;
pub const isIntegerLiteral = at.isIntegerLiteral;
pub const isIdentifier = at.isIdentifier;

pub const StructMetaError = parser_mod.StructMetaError;
pub const MetaArgs = parser_mod.MetaArgs;
pub const parseMetaArgs = parser_mod.parseMetaArgs;
pub const stripQuotes = parser_mod.stripQuotes;

// ============================================================================
// `#[derive(ToTokens)]` Token-Stream Builder & Delimiter Grouping
// ============================================================================

/// One field token contribution inside a `ToTokensBuilder`, supporting `#[to_tokens("[", "]", "(", ")", "{", "}")]`.
pub struct TokenField {
    pub tokens: []const u8,
    pub open_delim: Delimiter,
    pub close_delim: Delimiter,

    pub static fn plain(tokens: []const u8): TokenField {
        return TokenField{
            .tokens = tokens,
            .open_delim = Delimiter.None,
            .close_delim = Delimiter.None,
        };
    }

    pub static fn withOpen(tokens: []const u8, delim: Delimiter): TokenField {
        return TokenField{
            .tokens = tokens,
            .open_delim = delim,
            .close_delim = Delimiter.None,
        };
    }

    pub static fn withClose(tokens: []const u8, delim: Delimiter): TokenField {
        return TokenField{
            .tokens = tokens,
            .open_delim = Delimiter.None,
            .close_delim = delim,
        };
    }

    pub static fn wrapped(tokens: []const u8, delim: Delimiter): TokenField {
        return TokenField{
            .tokens = tokens,
            .open_delim = delim,
            .close_delim = delim,
        };
    }
}

/// Renders a sequence of `TokenField` entries into a token stream respecting nested `()`, `[]`, `{}` groups.
pub fn renderToTokens(allocator: std.mem.Allocator, fields: []const TokenField): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let open_stack: std.ArrayListUnmanaged(Delimiter) = .empty;
    defer open_stack.deinit(allocator);

    let i: usize = 0;
    while (i < fields.len) {
        const f = fields[i];
        if (f.close_delim != Delimiter.None and f.open_delim == Delimiter.None) {
            if (open_stack.items.len > 0) {
                const top = open_stack.items[open_stack.items.len - 1];
                open_stack.items.len -= 1;
                try out.append(allocator, top.closeChar());
            }
        }
        if (f.open_delim != Delimiter.None) {
            if (out.items.len > 0 and needsSpaceBefore(out.items[out.items.len - 1])) {
                try out.append(allocator, ' ');
            }
            try out.append(allocator, f.open_delim.openChar());
            try open_stack.append(allocator, f.open_delim);
        }
        if (f.tokens.len > 0) {
            if (out.items.len > 0 and needsSpaceBetween(out.items[out.items.len - 1], f.tokens[0])) {
                try out.append(allocator, ' ');
            }
            try out.appendSlice(allocator, f.tokens);
        }
        if (f.open_delim != Delimiter.None and f.close_delim == f.open_delim) {
            if (open_stack.items.len > 0) {
                const top = open_stack.items[open_stack.items.len - 1];
                open_stack.items.len -= 1;
                try out.append(allocator, top.closeChar());
            }
        }
        i += 1;
    }

    // Close any remaining unclosed delimiters at the end of the struct (matching `structmeta::ToTokens` default).
    while (open_stack.items.len > 0) {
        const top = open_stack.items[open_stack.items.len - 1];
        open_stack.items.len -= 1;
        try out.append(allocator, top.closeChar());
    }
    return out.toOwnedSlice(allocator);
}

fn needsSpaceBefore(prev: u8): bool {
    return prev != '(' and prev != '[' and prev != '{' and prev != ' ';
}

fn needsSpaceBetween(prev: u8, next: u8): bool {
    if (prev == '(' or prev == '[' or prev == '{' or prev == ' ') return false;
    if (next == ')' or next == ']' or next == '}' or next == ',' or next == ';') return false;
    return true;
}

// ============================================================================
// Declarative Schema Validation for `#[derive(StructMeta)]`
// ============================================================================

/// Schema rule describing one expected field on a `#[derive(StructMeta)]` struct.
pub struct FieldSchema {
    pub name: []const u8,
    pub kind: ArgKind,
    pub required: bool,
    pub default_value: ([]const u8)?,

    pub static fn requiredPositional(name: []const u8): FieldSchema {
        return FieldSchema{ .name = name, .kind = ArgKind.Positional, .required = true, .default_value = null };
    }

    pub static fn optionalFlag(name: []const u8): FieldSchema {
        return FieldSchema{ .name = name, .kind = ArgKind.Flag, .required = false, .default_value = null };
    }

    pub static fn requiredNameValue(name: []const u8): FieldSchema {
        return FieldSchema{ .name = name, .kind = ArgKind.NameValue, .required = true, .default_value = null };
    }

    pub static fn optionalNameValue(name: []const u8, default_val: ([]const u8)?): FieldSchema {
        return FieldSchema{ .name = name, .kind = ArgKind.NameValue, .required = false, .default_value = default_val };
    }

    pub static fn optionalNameArgs(name: []const u8): FieldSchema {
        return FieldSchema{ .name = name, .kind = ArgKind.NameArgs, .required = false, .default_value = null };
    }
}

/// Schema validator mirroring generated `syn::parse::Parse` for `#[derive(StructMeta)]`.
pub struct StructMetaSchema {
    pub struct_name: []const u8,
    pub fields: []const FieldSchema,
    pub allow_unknown: bool,

    pub static fn init(struct_name: []const u8, fields: []const FieldSchema): StructMetaSchema {
        return StructMetaSchema{
            .struct_name = struct_name,
            .fields = fields,
            .allow_unknown = false,
        };
    }

    pub fn withAllowUnknown(flag: bool): StructMetaSchema {
        return StructMetaSchema{
            .struct_name = _.struct_name,
            .fields = _.fields,
            .allow_unknown = flag,
        };
    }

    /// Validate `args` against this schema (duplicates, required positional/named fields, unknown keys).
    pub fn validate(args: MetaArgs): !void {
        try args.checkNoDuplicates();

        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < _.fields.len) {
            const f = _.fields[i];
            if (f.kind == ArgKind.Positional) {
                if (f.required and args.getPositional(pos_idx) == null) {
                    return StructMetaError.MissingRequiredParameter;
                }
                pos_idx += 1;
            } else if (f.required) {
                const found = args.getNamed(f.name) orelse return StructMetaError.MissingRequiredParameter;
                if (found.kind != f.kind) {
                    return switch (f.kind) {
                        .NameValue => StructMetaError.ExpectedNameValue,
                        .NameArgs => StructMetaError.ExpectedNameArgs,
                        else => StructMetaError.UnknownParameter,
                    };
                }
            }
            i += 1;
        }

        if (!_.allow_unknown) {
            let j: usize = 0;
            while (j < args.items.items.len) {
                const it = args.items.items[j];
                if (!it.isPositional()) {
                    let ok = false;
                    let k: usize = 0;
                    while (k < _.fields.len) {
                        if (_.fields[k].kind != ArgKind.Positional and std.mem.eql(u8, _.fields[k].name, it.name)) {
                            ok = true;
                            break;
                        }
                        k += 1;
                    }
                    if (!ok) return StructMetaError.UnknownParameter;
                }
                j += 1;
            }
        }
    }

    /// Resolve a named field's value, falling back to its schema `default_value` when omitted.
    pub fn resolveOrDefault(args: MetaArgs, field_name: []const u8): ([]const u8)? {
        if (found := args.getNamed(field_name)) {
            return found.value;
        }
        let i: usize = 0;
        while (i < _.fields.len) {
            if (std.mem.eql(u8, _.fields[i].name, field_name)) {
                return _.fields[i].default_value;
            }
            i += 1;
        }
        return null;
    }
}

/// Parse an attribute invocation `#[attr_name(args...)]` and return the inner argument slice.
pub fn extractAttributeInner(attr_src: []const u8): ![]const u8 {
    const s = std.mem.trim(u8, attr_src, " \t\n\r");
    if (!std.mem.startsWith(u8, s, "#[") or s[s.len - 1] != ']') return StructMetaError.UnexpectedEndOfInput;
    const inner = std.mem.trim(u8, s[2 .. s.len - 1], " \t\n\r");
    const lp = std.mem.indexOfScalar(u8, inner, '(') orelse return "";
    if (inner[inner.len - 1] != ')') return StructMetaError.UnclosedDelimiter;
    return std.mem.trim(u8, inner[lp + 1 .. inner.len - 1], " \t\n\r");
}

/// Format a `MetaArgs` back into canonical attribute argument syntax (`"a", flag, key = "val", grp(1, 2)`).
pub fn formatMetaArgs(allocator: std.mem.Allocator, args: MetaArgs): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        const it = args.items.items[i];
        switch (it.kind) {
            .Positional => try out.appendSlice(allocator, it.value),
            .Flag => try out.appendSlice(allocator, it.name),
            .NameValue => {
                const s = try std.fmt.allocPrint(allocator, "{s} = {s}", .{ it.name, it.value });
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            },
            .NameArgs => {
                const s = try std.fmt.allocPrint(allocator, "{s}({s})", .{ it.name, it.value });
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            },
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Count how many `Flag` arguments are present in `args`.
pub fn countFlags(args: MetaArgs): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (args.items.items[i].isFlag()) n += 1;
        i += 1;
    }
    return n;
}

/// Count how many `NameValue` arguments are present in `args`.
pub fn countNameValues(args: MetaArgs): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (args.items.items[i].isNameValue()) n += 1;
        i += 1;
    }
    return n;
}

/// Count how many `NameArgs` arguments are present in `args`.
pub fn countNameArgs(args: MetaArgs): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (args.items.items[i].isNameArgs()) n += 1;
        i += 1;
    }
    return n;
}

/// Parse a `#[attr(...)]` string directly into `MetaArgs`.
pub fn parseAttribute(allocator: std.mem.Allocator, attr_src: []const u8): !MetaArgs {
    const inner = try extractAttributeInner(attr_src);
    return parseMetaArgs(allocator, inner);
}

/// Generate a `#[derive(ToTokens)]` implementation string for a struct with the given field names.
pub fn generateToTokensImpl(
    allocator: std.mem.Allocator,
    struct_name: []const u8,
    field_names: []const []const u8,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    const hdr = try std.fmt.allocPrint(
        allocator,
        "impl quote::ToTokens for {s} {{\n    fn to_tokens(&self, tokens: &mut proc_macro2::TokenStream) {{\n",
        .{struct_name},
    );
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);
    let i: usize = 0;
    while (i < field_names.len) {
        const line = try std.fmt.allocPrint(allocator, "        self.{s}.to_tokens(tokens);\n", .{field_names[i]});
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }
    try out.appendSlice(allocator, "    }\n}");
    return out.toOwnedSlice(allocator);
}

/// Generate a `syn::parse::Parse` trait skeleton for a `#[derive(StructMeta)]` struct.
pub fn generateParseSkeleton(allocator: std.mem.Allocator, struct_name: []const u8): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "impl syn::parse::Parse for {s} {{\n    fn parse(input: syn::parse::ParseStream) -> syn::Result<Self> {{\n        structmeta::helpers::parse_struct_meta(input)\n    }}\n}}",
        .{struct_name},
    );
}

/// Parse nested `NameArgs` inner string as a fresh `MetaArgs` list.
pub fn parseNestedArgs(allocator: std.mem.Allocator, args: MetaArgs, key: []const u8): !(MetaArgs?) {
    const na = (try args.getNameArgs(key)) orelse return null;
    return try parseMetaArgs(allocator, na.args);
}

/// Extract a required positional string literal at `index`.
pub fn getRequiredPositionalString(args: MetaArgs, index: usize): ![]const u8 {
    const p = args.getPositional(index) orelse return StructMetaError.MissingRequiredParameter;
    return stripQuotes(p.value);
}

/// Extract a required positional integer at `index`.
pub fn getRequiredPositionalInt(args: MetaArgs, index: usize): !i64 {
    const p = args.getPositional(index) orelse return StructMetaError.MissingRequiredParameter;
    return std.fmt.parseInt(i64, p.value, 10) catch return StructMetaError.InvalidIntValue;
}

/// Check if a named key exists in `args` regardless of whether it was passed as `Flag`, `NameValue`, or `NameArgs`.
pub fn hasParameter(args: MetaArgs, key: []const u8): bool {
    return args.getNamed(key) != null;
}

/// Check if `args` is completely empty.
pub fn isEmptyArgs(args: MetaArgs): bool {
    return args.len() == 0;
}

/// Format an error message for a `StructMetaError` code.
pub fn formatError(err_code: StructMetaError): []const u8 {
    return switch (err_code) {
        StructMetaError.UnexpectedEndOfInput => "unexpected end of attribute input",
        StructMetaError.UnclosedDelimiter => "unclosed delimiter in attribute arguments",
        StructMetaError.UnterminatedString => "unterminated string literal in attribute arguments",
        StructMetaError.DuplicateParameter => "duplicate named parameter in attribute",
        StructMetaError.MissingRequiredParameter => "missing required attribute parameter",
        StructMetaError.UnknownParameter => "unknown attribute parameter",
        StructMetaError.InvalidIntValue => "expected integer literal value",
        StructMetaError.InvalidBoolValue => "expected boolean literal (`true` or `false`)",
        StructMetaError.ExpectedStringLiteral => "expected double-quoted string literal",
        StructMetaError.ExpectedNameArgs => "expected parenthesized arguments `key(...)`",
        StructMetaError.ExpectedNameValue => "expected key-value pair `key = value`",
        StructMetaError.OutOfMemory => "out of memory while parsing StructMeta attributes",
    };
}

/// Extract the attribute path name from `#[path::to::attr(...)]`.
pub fn extractAttributeName(attr_src: []const u8): ![]const u8 {
    const s = std.mem.trim(u8, attr_src, " \t\n\r");
    if (!std.mem.startsWith(u8, s, "#[") or s[s.len - 1] != ']') return StructMetaError.UnexpectedEndOfInput;
    const inner = std.mem.trim(u8, s[2 .. s.len - 1], " \t\n\r");
    if (lp := std.mem.indexOfScalar(u8, inner, '(')) {
        return std.mem.trim(u8, inner[0..lp], " \t");
    }
    if (eq := std.mem.indexOfScalar(u8, inner, '=')) {
        return std.mem.trim(u8, inner[0..eq], " \t");
    }
    return inner;
}

/// Parse a `Name([]const u8)` argument that may be either a bare flag `key` or `key = "val"`.
pub fn getNameOrValue(args: MetaArgs, key: []const u8): !(Name([]const u8)?) {
    const arg = args.getNamed(key) orelse return null;
    if (arg.isFlag()) return Name([]const u8).flagOnly(arg.name_span);
    if (arg.isNameValue()) {
        const unq = stripQuotes(arg.value) catch arg.value;
        return Name([]const u8).withValue(arg.name_span, unq);
    }
    return Name([]const u8).withValue(arg.name_span, arg.value);
}

/// Build a `#[<attr_name>(<args>)]` attribute string from `attr_name` and `MetaArgs`.
pub fn formatFullAttribute(allocator: std.mem.Allocator, attr_name: []const u8, args: MetaArgs): ![]u8 {
    if (args.len() == 0) {
        return std.fmt.allocPrint(allocator, "#[{s}]", .{attr_name});
    }
    const inner = try formatMetaArgs(allocator, args);
    defer allocator.free(inner);
    return std.fmt.allocPrint(allocator, "#[{s}({s})]", .{ attr_name, inner });
}

/// Validate a sequence of `TokenField` entries for balanced explicit delimiter markers.
pub fn validateTokenFields(fields: []const TokenField): bool {
    let depth: usize = 0;
    let i: usize = 0;
    while (i < fields.len) {
        const f = fields[i];
        if (f.close_delim != Delimiter.None and f.open_delim == Delimiter.None) {
            if (depth == 0) return false;
            depth -= 1;
        }
        if (f.open_delim != Delimiter.None and f.close_delim != f.open_delim) {
            depth += 1;
        }
        i += 1;
    }
    return true;
}

/// Collect all positional arguments into a newly allocated list.
pub fn collectPositionals(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg) {
    let out: std.ArrayListUnmanaged(ParsedArg) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (args.items.items[i].isPositional()) {
            try out.append(allocator, args.items.items[i]);
        }
        i += 1;
    }
    return out;
}

/// Collect all named arguments (`Flag`, `NameValue`, `NameArgs`) into a newly allocated list.
pub fn collectNamed(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg) {
    let out: std.ArrayListUnmanaged(ParsedArg) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (!args.items.items[i].isPositional()) {
            try out.append(allocator, args.items.items[i]);
        }
        i += 1;
    }
    return out;
}

/// Return true if a `Flag` or boolean `NameValue` parameter is enabled (`key` or `key = true`).
pub fn isEnabled(args: MetaArgs, key: []const u8): bool {
    const arg = args.getNamed(key) orelse return false;
    if (arg.isFlag()) return true;
    if (arg.isNameValue()) return std.mem.eql(u8, arg.value, "true");
    return false;
}

/// Check if a `StructMetaSchema` has a field matching `field_name`.
pub fn schemaHasField(schema: StructMetaSchema, field_name: []const u8): bool {
    let i: usize = 0;
    while (i < schema.fields.len) {
        if (std.mem.eql(u8, schema.fields[i].name, field_name)) return true;
        i += 1;
    }
    return false;
}

/// Count required fields in a `StructMetaSchema`.
pub fn schemaRequiredCount(schema: StructMetaSchema): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < schema.fields.len) {
        if (schema.fields[i].required) n += 1;
        i += 1;
    }
    return n;
}

/// Return the default value configured in `schema` for `field_name`, if any.
pub fn schemaDefaultFor(schema: StructMetaSchema, field_name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < schema.fields.len) {
        if (std.mem.eql(u8, schema.fields[i].name, field_name)) return schema.fields[i].default_value;
        i += 1;
    }
    return null;
}

/// Extract a comma-separated list of raw tokens from a `NameArgs` parameter (e.g. `bounds(Send, Sync)`).
pub fn parseNameArgsList(allocator: std.mem.Allocator, args: MetaArgs, key: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);
    const na = (try args.getNameArgs(key)) orelse return out;
    let pos: usize = 0;
    while (pos < na.args.len) {
        const next_c = std.mem.indexOfScalarPos(u8, na.args, pos, ',') orelse na.args.len;
        const item = std.mem.trim(u8, na.args[pos..next_c], " \t\n\r");
        if (item.len > 0) try out.append(allocator, item);
        pos = if (next_c < na.args.len) next_c + 1 else na.args.len;
    }
    return out;
}

/// Format a `Span` as `<start>..<end>` for diagnostics.
pub fn formatSpan(allocator: std.mem.Allocator, sp: Span): ![]u8 {
    return std.fmt.allocPrint(allocator, "{d}..{d}", .{ sp.start, sp.end });
}

/// Check if a `MetaArgs` contains any positional arguments.
pub fn hasPositionals(args: MetaArgs): bool {
    return args.positionalCount() > 0;
}

/// Return the total count of named arguments in `args`.
pub fn namedCount(args: MetaArgs): usize {
    return args.len() - args.positionalCount();
}

/// Extract a string value from `args` or return `fallback` when absent.
pub fn getStringOr(args: MetaArgs, key: []const u8, fallback: []const u8): ![]const u8 {
    if (nv := try args.getStringValue(key)) return nv.value;
    return fallback;
}

/// Extract an `i64` value from `args` or return `fallback` when absent.
pub fn getIntOr(args: MetaArgs, key: []const u8, fallback: i64): !i64 {
    if (nv := try args.getIntValue(key)) return nv.value;
    return fallback;
}

/// Extract a `bool` value from `args` or return `fallback` when absent.
pub fn getBoolOr(args: MetaArgs, key: []const u8, fallback: bool): !bool {
    if (nv := try args.getBoolValue(key)) return nv.value;
    return fallback;
}

/// Return true if two `ParsedArg` entries refer to the same named key.
pub fn sameArgKey(a: ParsedArg, b: ParsedArg): bool {
    if (a.isPositional() or b.isPositional()) return false;
    return std.mem.eql(u8, a.name, b.name);
}

/// Count how many times a given named key appears in `args`.
pub fn countKeyOccurrences(args: MetaArgs, key: []const u8): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < args.items.items.len) {
        if (!args.items.items[i].isPositional() and std.mem.eql(u8, args.items.items[i].name, key)) {
            n += 1;
        }
        i += 1;
    }
    return n;
}

/// Check whether `attr_src` has empty parentheses `#[foo()]` or no arguments `#[foo]`.
pub fn isMarkerAttribute(attr_src: []const u8): bool {
    const inner = extractAttributeInner(attr_src) catch return false;
    return inner.len == 0;
}

/// Wrap an inner argument list in a `#[<name>(<inner>)]` attribute string.
pub fn wrapAttribute(allocator: std.mem.Allocator, name: []const u8, inner: []const u8): ![]u8 {
    if (inner.len == 0) return std.fmt.allocPrint(allocator, "#[{s}]", .{name});
    return std.fmt.allocPrint(allocator, "#[{s}({s})]", .{ name, inner });
}

/// Parse a `NameValue` string and verify it is a valid Rust identifier.
pub fn getIdentValue(args: MetaArgs, key: []const u8): !(([]const u8)?) {
    const arg = args.getNamed(key) orelse return null;
    if (!arg.isNameValue()) return StructMetaError.ExpectedNameValue;
    if (!isIdentifier(arg.value)) return StructMetaError.UnknownParameter;
    return arg.value;
}

/// Check whether `fields` contains any delimiter-opening annotations.
pub fn hasDelimiterGroups(fields: []const TokenField): bool {
    let i: usize = 0;
    while (i < fields.len) {
        if (fields[i].open_delim != Delimiter.None) return true;
        i += 1;
    }
    return false;
}

/// Check whether `args` contains a `NameArgs` parameter with key `key`.
pub fn hasNameArgs(args: MetaArgs, key: []const u8): bool {
    if (arg := args.getNamed(key)) return arg.isNameArgs();
    return false;
}

/// Check whether `args` contains a `NameValue` parameter with key `key`.
pub fn hasNameValue(args: MetaArgs, key: []const u8): bool {
    if (arg := args.getNamed(key)) return arg.isNameValue();
    return false;
}

/// Append all parsed entries from `other` into `dst` (useful for merging repeated `#[attr(...)]` attributes).
pub fn mergeMetaArgs(allocator: std.mem.Allocator, dst: *MetaArgs, other: MetaArgs): !void {
    let i: usize = 0;
    while (i < other.items.items.len) {
        try dst.items.append(allocator, other.items.items[i]);
        i += 1;
    }
}

/// Count how many `TokenField` entries carry non-empty token text.
pub fn nonEmptyTokenFieldCount(fields: []const TokenField): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < fields.len) {
        if (fields[i].tokens.len > 0) n += 1;
        i += 1;
    }
    return n;
}
