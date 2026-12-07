// Common AST types (Value, Type, Directive, Number) and shared parsers matching `graphql_parser::common`.

const std = @import("std");
import { Pos } from "./position.cp";
import { Token, Kind, TokenStream, TokenError } from "./tokenizer.cp";

/// Parse error set returned by both query and schema parsers.
pub enum ParseError {
    UnexpectedEof,
    UnexpectedToken,
    UnterminatedString,
    InvalidNumber,
    InvalidEscape,
    RecursionLimitExceeded,
    InvalidDirectiveLocation,
    OutOfMemory,
}

/// Maps a tokenizer error into `ParseError`.
pub fn mapTokenErr(err: TokenError): ParseError {
    return switch (err) {
        .UnexpectedEof => ParseError.UnexpectedEof,
        .UnexpectedToken => ParseError.UnexpectedToken,
        .UnterminatedString => ParseError.UnterminatedString,
        .InvalidNumber => ParseError.InvalidNumber,
        .InvalidEscape => ParseError.InvalidEscape,
        .RecursionLimitExceeded => ParseError.RecursionLimitExceeded,
    };
}

/// GraphQL integer literal wrapper (`Number`).
pub struct Number {
    val: i64;

    pub static fn fromI64(v: i64): Number {
        return .{ .val = v };
    }

    pub fn asI64(): i64? {
        return _.val;
    }

    pub fn eql(other: Number): bool {
        return _.val == other.val;
    }
}

/// A named key-value argument pair `(name, value)`.
pub struct Argument {
    name: []const u8;
    value: Value;
}

/// A field entry in a GraphQL input object value literal.
pub struct ObjectField {
    name: []const u8;
    value: Value;
}

/// GraphQL value literal or variable reference.
pub union(enum) Value {
    Variable: []const u8,
    Int: Number,
    Float: f64,
    String: []const u8,
    Boolean: bool,
    Null: void,
    Enum: []const u8,
    List: []Value,
    Object: []ObjectField,
}

/// GraphQL directive invocation (`@name(arg: val)`).
pub struct Directive {
    position: Pos;
    name: []const u8;
    arguments: []Argument;
}

/// GraphQL type reference (`NamedType`, `[ListType]`, `NonNullType!`).
pub union(enum) Type {
    NamedType: []const u8,
    ListType: []const Type,
    NonNullType: []const Type,
}

/// Unescapes a quoted GraphQL string literal (including surrounding quotes).
pub fn unquoteString(allocator: std.mem.Allocator, raw: []const u8): ParseError![]u8 {
    if (raw.len < 2 or raw[0] != '"' or raw[raw.len - 1] != '"') {
        return ParseError.UnterminatedString;
    }
    const inner = raw[1 .. raw.len - 1];
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < inner.len) {
        const c = inner[i];
        if (c != '\\') {
            out.append(allocator, c) catch return ParseError.OutOfMemory;
            i += 1;
            continue;
        }
        i += 1;
        if (i >= inner.len) return ParseError.InvalidEscape;
        const esc = inner[i];
        switch (esc) {
            '"' => out.append(allocator, '"') catch return ParseError.OutOfMemory,
            '\\' => out.append(allocator, '\\') catch return ParseError.OutOfMemory,
            '/' => out.append(allocator, '/') catch return ParseError.OutOfMemory,
            'b' => out.append(allocator, 0x08) catch return ParseError.OutOfMemory,
            'f' => out.append(allocator, 0x0C) catch return ParseError.OutOfMemory,
            'n' => out.append(allocator, '\n') catch return ParseError.OutOfMemory,
            'r' => out.append(allocator, '\r') catch return ParseError.OutOfMemory,
            't' => out.append(allocator, '\t') catch return ParseError.OutOfMemory,
            'u' => {
                if (i + 4 >= inner.len) return ParseError.InvalidEscape;
                const hex_slice = inner[i + 1 .. i + 5];
                const cp = std.fmt.parseInt(u21, hex_slice, 16) catch return ParseError.InvalidEscape;
                let utf8_buf: [4]u8 = undefined;
                const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return ParseError.InvalidEscape;
                out.appendSlice(allocator, utf8_buf[0..n]) catch return ParseError.OutOfMemory;
                i += 4;
            },
            else => return ParseError.InvalidEscape,
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
}

/// Unquotes and dedents a GraphQL triple-quoted block string (`"""..."""`) per GraphQL spec.
pub fn unquoteBlockString(allocator: std.mem.Allocator, raw: []const u8): ParseError![]u8 {
    if (raw.len < 6) return ParseError.UnterminatedString;
    const inner = raw[3 .. raw.len - 3];

    // First unescape `\"""` -> `"""` and normalize CRLF -> LF
    let norm = std.ArrayList(u8).empty;
    defer norm.deinit(allocator);
    let idx: usize = 0;
    while (idx < inner.len) {
        if (inner[idx] == '\\' and idx + 4 <= inner.len and std.mem.eql(u8, inner[idx .. idx + 4], "\\\"\"\"")) {
            norm.appendSlice(allocator, "\"\"\"") catch return ParseError.OutOfMemory;
            idx += 4;
        } else if (inner[idx] == '\r') {
            norm.append(allocator, '\n') catch return ParseError.OutOfMemory;
            idx += 1;
            if (idx < inner.len and inner[idx] == '\n') idx += 1;
        } else {
            norm.append(allocator, inner[idx]) catch return ParseError.OutOfMemory;
            idx += 1;
        }
    }

    // Split into lines
    let lines = std.ArrayList([]const u8).empty;
    defer lines.deinit(allocator);
    let it = std.mem.splitScalar(u8, norm.items, '\n');
    while (line := it.next()) {
        lines.append(allocator, line) catch return ParseError.OutOfMemory;
    }

    // Compute common indentation across lines[1..] ignoring whitespace-only lines
    let common_indent: usize? = null;
    if (lines.items.len > 1) {
        for (li of 1..lines.items.len) {
            const ln = lines.items[li];
            const indent = leadingWhitespace(ln);
            if (indent < ln.len) {
                if (ci := common_indent) {
                    if (indent < ci) common_indent = indent;
                } else {
                    common_indent = indent;
                }
            }
        }
    }

    // Determine non-empty start and end line range
    let start_line: usize = 0;
    let end_line: usize = lines.items.len;
    while (start_line < end_line and isBlankLine(lines.items[start_line])) {
        start_line += 1;
    }
    while (end_line > start_line and isBlankLine(lines.items[end_line - 1])) {
        end_line -= 1;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const ci_val = common_indent orelse 0;
    for (li of start_line..end_line) {
        if (li > start_line) {
            out.append(allocator, '\n') catch return ParseError.OutOfMemory;
        }
        const ln = lines.items[li];
        if (li == 0) {
            out.appendSlice(allocator, ln) catch return ParseError.OutOfMemory;
        } else if (ln.len > ci_val) {
            out.appendSlice(allocator, ln[ci_val..]) catch return ParseError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
}

fn leadingWhitespace(s: []const u8): usize {
    let i: usize = 0;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t')) : (i += 1) {}
    return i;
}

fn isBlankLine(s: []const u8): bool {
    return leadingWhitespace(s) == s.len;
}

/// Parses a GraphQL string or block string token into an unquoted string slice.
pub fn parseStringToken(allocator: std.mem.Allocator, tok: Token): ParseError![]const u8 {
    if (tok.kind == .StringValue) {
        return unquoteString(allocator, tok.value);
    }
    if (tok.kind == .BlockString) {
        return unquoteBlockString(allocator, tok.value);
    }
    return ParseError.UnexpectedToken;
}

/// Parses a GraphQL `Value` (or constant value if `const_only == true`).
pub fn parseValue(allocator: std.mem.Allocator, ts: *TokenStream, const_only: bool): ParseError!Value {
    ts.enterRecursion() catch |e| return mapTokenErr(e);
    defer ts.leaveRecursion();

    const tok = ts.nextToken() catch |e| return mapTokenErr(e);
    switch (tok.kind) {
        .Punctuator => {
            if (std.mem.eql(u8, tok.value, "$")) {
                if (const_only) return ParseError.UnexpectedToken;
                const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
                return Value{ .Variable = name_tok.value };
            }
            if (std.mem.eql(u8, tok.value, "[")) {
                let items = std.ArrayList(Value).empty;
                errdefer items.deinit(allocator);
                while (!ts.eatPunct("]")) {
                    const elem = try parseValue(allocator, ts, const_only);
                    items.append(allocator, elem) catch return ParseError.OutOfMemory;
                }
                const slice = items.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
                return Value{ .List = slice };
            }
            if (std.mem.eql(u8, tok.value, "{")) {
                let fields = std.ArrayList(ObjectField).empty;
                errdefer fields.deinit(allocator);
                while (!ts.eatPunct("}")) {
                    const fname = ts.expectName() catch |e| return mapTokenErr(e);
                    * = ts.expectPunct(":") catch |e| return mapTokenErr(e);
                    const fval = try parseValue(allocator, ts, const_only);
                    fields.append(allocator, .{ .name = fname.value, .value = fval }) catch return ParseError.OutOfMemory;
                }
                const slice = fields.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
                return Value{ .Object = slice };
            }
            return ParseError.UnexpectedToken;
        },
        .IntValue => {
            const n = std.fmt.parseInt(i64, tok.value, 10) catch return ParseError.InvalidNumber;
            return Value{ .Int = Number.fromI64(n) };
        },
        .FloatValue => {
            const f = std.fmt.parseFloat(f64, tok.value) catch return ParseError.InvalidNumber;
            return Value{ .Float = f };
        },
        .StringValue => {
            const s = try unquoteString(allocator, tok.value);
            return Value{ .String = s };
        },
        .BlockString => {
            const s = try unquoteBlockString(allocator, tok.value);
            return Value{ .String = s };
        },
        .Name => {
            if (std.mem.eql(u8, tok.value, "true")) return Value{ .Boolean = true };
            if (std.mem.eql(u8, tok.value, "false")) return Value{ .Boolean = false };
            if (std.mem.eql(u8, tok.value, "null")) return Value{ .Null = {} };
            return Value{ .Enum = tok.value };
        },
    }
}

/// Parses optional `(arg: value, ...)` arguments list.
pub fn parseArguments(allocator: std.mem.Allocator, ts: *TokenStream, const_only: bool): ParseError![]Argument {
    if (!ts.eatPunct("(")) return allocator.alloc(Argument, 0) catch return ParseError.OutOfMemory;
    let args = std.ArrayList(Argument).empty;
    errdefer args.deinit(allocator);
    while (!ts.eatPunct(")")) {
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        * = ts.expectPunct(":") catch |e| return mapTokenErr(e);
        const val = try parseValue(allocator, ts, const_only);
        args.append(allocator, .{ .name = name_tok.value, .value = val }) catch return ParseError.OutOfMemory;
    }
    return args.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
}

/// Parses zero or more `@directive(args...)` directives.
pub fn parseDirectives(allocator: std.mem.Allocator, ts: *TokenStream, const_only: bool): ParseError![]Directive {
    let dirs = std.ArrayList(Directive).empty;
    errdefer dirs.deinit(allocator);
    while (true) {
        const next_opt = ts.peek() catch |e| return mapTokenErr(e);
        const tok = next_opt orelse break;
        if (!tok.isPunct("@")) break;
        const at_tok = ts.nextToken() catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        const args = try parseArguments(allocator, ts, const_only);
        dirs.append(allocator, .{
            .position = at_tok.pos,
            .name = name_tok.value,
            .arguments = args,
        }) catch return ParseError.OutOfMemory;
    }
    return dirs.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
}

fn boxType(allocator: std.mem.Allocator, ty: Type): ParseError![]const Type {
    let list = std.ArrayList(Type).empty;
    list.append(allocator, ty) catch return ParseError.OutOfMemory;
    return list.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
}

/// Parses a GraphQL type reference (`Name`, `[Type]`, `Type!`).
pub fn parseType(allocator: std.mem.Allocator, ts: *TokenStream): ParseError!Type {
    ts.enterRecursion() catch |e| return mapTokenErr(e);
    defer ts.leaveRecursion();

    if (ts.eatPunct("[")) {
        const inner = try parseType(allocator, ts);
        * = ts.expectPunct("]") catch |e| return mapTokenErr(e);
        const list_ty = Type{ .ListType = try boxType(allocator, inner) };
        if (ts.eatPunct("!")) {
            return Type{ .NonNullType = try boxType(allocator, list_ty) };
        }
        return list_ty;
    }

    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    const named_ty = Type{ .NamedType = name_tok.value };
    if (ts.eatPunct("!")) {
        return Type{ .NonNullType = try boxType(allocator, named_ty) };
    }
    return named_ty;
}

/// Parses an optional `= DefaultValue` clause.
pub fn parseDefaultValue(allocator: std.mem.Allocator, ts: *TokenStream): ParseError!Value? {
    if (!ts.eatPunct("=")) return null;
    return try parseValue(allocator, ts, true);
}

/// Parses an optional leading description string (quoted or block string).
pub fn parseOptionalDescription(allocator: std.mem.Allocator, ts: *TokenStream): ParseError!([]const u8)? {
    const next_opt = ts.peek() catch |e| return mapTokenErr(e);
    const tok = next_opt orelse return null;
    if (tok.kind == .StringValue or tok.kind == .BlockString) {
        const consumed = ts.nextToken() catch |e| return mapTokenErr(e);
        return try parseStringToken(allocator, consumed);
    }
    return null;
}
