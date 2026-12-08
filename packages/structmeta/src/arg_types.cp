// Attribute argument wrapper types (`Flag`, `NameValue`, `NameArgs`, `Name`, `Span`)
// mirroring upstream `src/arg_types.rs` from `crates.io/structmeta@0.4.0`.

const std = @import("std");

/// Byte span of a parsed token or attribute argument.
pub struct Span {
    pub start: usize,
    pub end: usize,

    pub static fn init(start: usize, end: usize): Span {
        return Span{ .start = start, .end = end };
    }

    pub static fn callSite(): Span {
        return Span{ .start = 0, .end = 0 };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn eql(other: Span): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// Boolean attribute flag (`#[attr(flag)]`) preserving the source span where it appeared (mirrors `structmeta::Flag`).
pub struct Flag {
    pub span: Span?,

    pub static fn none(): Flag {
        return Flag{ .span = null };
    }

    pub static fn set(sp: Span): Flag {
        return Flag{ .span = sp };
    }

    pub fn value(): bool {
        return _.span != null;
    }

    pub fn isSet(): bool {
        return _.span != null;
    }

    pub fn eql(other: Flag): bool {
        return _.value() == other.value();
    }
}

/// Named key-value attribute parameter (`#[attr(key = val)]`) preserving the key's span (mirrors `structmeta::NameValue<T>`).
pub fn NameValue(comptime T: type): type {
    return struct {
        pub name_span: Span,
        pub value: T,

        pub static fn init(name_span: Span, value: T): @This() {
            return @This(){ .name_span = name_span, .value = value };
        }

        pub fn unwrap(): T {
            return _.value;
        }
    };
}

/// Named parenthesized attribute parameter (`#[attr(key(args))]`) preserving the key's span (mirrors `structmeta::NameArgs<T>`).
pub fn NameArgs(comptime T: type): type {
    return struct {
        pub name_span: Span,
        pub args: T,

        pub static fn init(name_span: Span, args: T): @This() {
            return @This(){ .name_span = name_span, .args = args };
        }

        pub fn unwrap(): T {
            return _.args;
        }
    };
}

/// Named parameter that accepts either `key` (flag) or `key = value` or `key(args)` (mirrors `structmeta::Name<T>`).
pub fn Name(comptime T: type): type {
    return struct {
        pub name_span: Span,
        pub value: T?,

        pub static fn flagOnly(name_span: Span): @This() {
            return @This(){ .name_span = name_span, .value = null };
        }

        pub static fn withValue(name_span: Span, val: T): @This() {
            return @This(){ .name_span = name_span, .value = val };
        }

        pub fn hasValue(): bool {
            return _.value != null;
        }
    };
}

/// Delimiter kind for `#[to_tokens("[", "]", "(", ")", "{", "}")]` grouping.
pub enum Delimiter {
    None,
    Parenthesis,
    Bracket,
    Brace,

    pub fn openChar(): u8 {
        return switch (_) {
            .None => 0,
            .Parenthesis => '(',
            .Bracket => '[',
            .Brace => '{',
        };
    }

    pub fn closeChar(): u8 {
        return switch (_) {
            .None => 0,
            .Parenthesis => ')',
            .Bracket => ']',
            .Brace => '}',
        };
    }

    pub static fn fromOpenStr(s: []const u8): Delimiter? {
        if (std.mem.eql(u8, s, "(")) return Delimiter.Parenthesis;
        if (std.mem.eql(u8, s, "[")) return Delimiter.Bracket;
        if (std.mem.eql(u8, s, "{")) return Delimiter.Brace;
        return null;
    }

    pub static fn fromCloseStr(s: []const u8): Delimiter? {
        if (std.mem.eql(u8, s, ")")) return Delimiter.Parenthesis;
        if (std.mem.eql(u8, s, "]")) return Delimiter.Bracket;
        if (std.mem.eql(u8, s, "}")) return Delimiter.Brace;
        return null;
    }
}

/// Classification of a single parsed attribute argument entry.
pub enum ArgKind {
    Positional,
    Flag,
    NameValue,
    NameArgs,
}

/// One parsed attribute argument inside `#[my_attr(a, b, flag, key = "val", group(1, 2))]`.
pub struct ParsedArg {
    pub kind: ArgKind,
    pub name: []const u8,
    pub name_span: Span,
    pub value: []const u8,
    pub value_span: Span,

    pub static fn positional(val: []const u8, sp: Span): ParsedArg {
        return ParsedArg{
            .kind = ArgKind.Positional,
            .name = "",
            .name_span = sp,
            .value = val,
            .value_span = sp,
        };
    }

    pub static fn flag(name: []const u8, sp: Span): ParsedArg {
        return ParsedArg{
            .kind = ArgKind.Flag,
            .name = name,
            .name_span = sp,
            .value = "",
            .value_span = sp,
        };
    }

    pub static fn nameValue(name: []const u8, nsp: Span, val: []const u8, vsp: Span): ParsedArg {
        return ParsedArg{
            .kind = ArgKind.NameValue,
            .name = name,
            .name_span = nsp,
            .value = val,
            .value_span = vsp,
        };
    }

    pub static fn nameArgs(name: []const u8, nsp: Span, inner: []const u8, vsp: Span): ParsedArg {
        return ParsedArg{
            .kind = ArgKind.NameArgs,
            .name = name,
            .name_span = nsp,
            .value = inner,
            .value_span = vsp,
        };
    }

    pub fn isPositional(): bool {
        return _.kind == ArgKind.Positional;
    }

    pub fn isFlag(): bool {
        return _.kind == ArgKind.Flag;
    }

    pub fn isNameValue(): bool {
        return _.kind == ArgKind.NameValue;
    }

    pub fn isNameArgs(): bool {
        return _.kind == ArgKind.NameArgs;
    }
}

/// Literal kind detected for an attribute argument value.
pub enum LiteralKind {
    String,
    Int,
    Bool,
    Ident,
    Expr,
}

/// Classify a raw attribute value slice into `String`, `Int`, `Bool`, `Ident`, or `Expr`.
pub fn classifyValue(raw: []const u8): LiteralKind {
    const s = std.mem.trim(u8, raw, " \t\n\r");
    if (s.len >= 2 and s[0] == '"' and s[s.len - 1] == '"') return LiteralKind.String;
    if (std.mem.eql(u8, s, "true") or std.mem.eql(u8, s, "false")) return LiteralKind.Bool;
    if (isIntegerLiteral(s)) return LiteralKind.Int;
    if (isIdentifier(s)) return LiteralKind.Ident;
    return LiteralKind.Expr;
}

pub fn isIntegerLiteral(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = if (s[0] == '-' or s[0] == '+') 1 else 0;
    if (i >= s.len) return false;
    while (i < s.len) {
        const c = s[i];
        if (!((c >= '0' and c <= '9') or c == '_')) return false;
        i += 1;
    }
    return true;
}

pub fn isIdentifier(s: []const u8): bool {
    if (s.len == 0) return false;
    const c0 = s[0];
    if (!((c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z') or c0 == '_')) return false;
    let i: usize = 1;
    while (i < s.len) {
        const c = s[i];
        if (!((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_')) return false;
        i += 1;
    }
    return true;
}
