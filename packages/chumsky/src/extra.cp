// packages/chumsky/src/extra.cp — ParserExtra configuration, Emit/Check modes, and ParseValue AST
// Faithful port of chumsky@0.14.2 src/extra.rs and src/private.rs mode abstractions.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { SimpleSpan } from "./span.cp";
import { CowStr } from "./either.cp";

/// Execution mode for parsers (mirrors `chumsky::private::Mode`: `Emit` vs `Check`).
/// In `Check` mode, parsers validate syntax without constructing intermediate output values.
pub enum ParseMode {
    Emit,
    Check,

    fn isEmit(): bool {
        return _ == .Emit;
    }

    fn isCheck(): bool {
        return _ == .Check;
    }
}

/// Error detail level configured in `ParserExtra`.
pub enum ErrorDetail {
    /// Zero-cost empty error (`EmptyErr`).
    Empty,
    /// Span-only lightweight error (`Cheap`).
    Cheap,
    /// Found token + span (`Simple`).
    Simple,
    /// Full expected set, contexts, custom reasons, and merging (`Rich`).
    Rich,
}

/// Parser extra configuration bundling error detail, context value, and state policy.
/// Mirrors `chumsky::extra::{Default, Err, State, Context, Full}`.
pub struct ParserExtra {
    error_detail: ErrorDetail = .Rich,
    context_id: usize = 0,
    context_tag: string = "",
    enable_recovery: bool = true,
    enable_memo: bool = false,
    enable_trace: bool = false,
    max_recursion_depth: usize = 512,
    max_errors: usize = 128,

    /// Default extra configuration (`extra::Default`).
    static fn defaultExtra(): ParserExtra {
        return ParserExtra{};
    }

    /// Extra with a specific error detail mode (`extra::Err<E>`).
    static fn withErrorDetail(detail: ErrorDetail): ParserExtra {
        return ParserExtra{ error_detail: detail };
    }

    /// Extra with an explicit context identifier (`extra::Context<C>`).
    static fn withContext(ctx_id: usize, tag: string): ParserExtra {
        return ParserExtra{
            context_id: ctx_id,
            context_tag: tag,
        };
    }

    /// Extra configured for fast check-only / zero-allocation parsing (`EmptyErr`).
    static fn fast(): ParserExtra {
        return ParserExtra{
            error_detail: .Empty,
            enable_recovery: false,
            enable_memo: false,
            enable_trace: false,
        };
    }

    /// Extra configured with Packrat memoization enabled.
    static fn memoised(): ParserExtra {
        return ParserExtra{
            error_detail: .Rich,
            enable_memo: true,
        };
    }

    /// Extra configured with debug tracing enabled.
    static fn traced(): ParserExtra {
        return ParserExtra{
            error_detail: .Rich,
            enable_trace: true,
        };
    }

    fn withMaxRecursion(depth: usize): ParserExtra {
        let copy = _.*;
        copy.max_recursion_depth = depth;
        return copy;
    }

    fn withMaxErrors(limit: usize): ParserExtra {
        let copy = _.*;
        copy.max_errors = limit;
        return copy;
    }

    fn withRecovery(enabled: bool): ParserExtra {
        let copy = _.*;
        copy.enable_recovery = enabled;
        return copy;
    }
}

/// Tag identifying the variant stored in a `ParseValue`.
pub enum ParseValueKind {
    Unit,
    Bool,
    Int,
    UInt,
    Float,
    Byte,
    Char,
    Str,
    OwnedStr,
    Bytes,
    Span,
    Spanned,
    Pair,
    List,
    KeyValue,
    Map,
    Optional,
    EitherLeft,
    EitherRight,
    Tagged,
    ErrorPlaceholder,
}

/// Key-value pair stored inside a `ParseValue` map.
pub struct ParseEntry {
    key: string,
    value: ParseValue,
}

/// Tagged node for user ASTs (e.g. Pratt expressions, recursive AST nodes).
pub struct TaggedValue {
    tag: string,
    children: []ParseValue,
}

/// Pair of two `ParseValue` items (output of `then`).
pub struct ParsePair {
    first: *ParseValue!,
    second: *ParseValue!,
}

/// Spanned wrapper around a `ParseValue` (output of `spanned`).
pub struct SpannedValue {
    inner: *ParseValue!,
    span: SimpleSpan,
}

/// Dynamic, composable output value produced by the CP chumsky combinator engine.
/// Supports zero-copy string/byte slices, scalars, pairs, lists, maps, spans, and tagged ASTs.
pub enum ParseValue {
    Unit,
    Bool: bool,
    Int: i64,
    UInt: u64,
    Float: f64,
    Byte: u8,
    Char: u32,
    Str: string,
    OwnedStr: []u8,
    Bytes: []const u8,
    Span: SimpleSpan,
    Spanned: SpannedValue,
    Pair: ParsePair,
    List: []ParseValue,
    Map: []ParseEntry,
    Optional: *ParseValue!?,
    EitherLeft: *ParseValue!,
    EitherRight: *ParseValue!,
    Tagged: TaggedValue,
    ErrorPlaceholder: string,

    static fn unit(): ParseValue {
        return .Unit;
    }

    static fn fromBool(v: bool): ParseValue {
        return .Bool(v);
    }

    static fn fromInt(v: i64): ParseValue {
        return .Int(v);
    }

    static fn fromUInt(v: u64): ParseValue {
        return .UInt(v);
    }

    static fn fromFloat(v: f64): ParseValue {
        return .Float(v);
    }

    static fn fromByte(v: u8): ParseValue {
        return .Byte(v);
    }

    static fn fromChar(v: u32): ParseValue {
        return .Char(v);
    }

    static fn fromStr(s: string): ParseValue {
        return .Str(s);
    }

    static fn fromBytes(b: []const u8): ParseValue {
        return .Bytes(b);
    }

    static fn fromSpan(sp: SimpleSpan): ParseValue {
        return .Span(sp);
    }

    static fn makePair(alloc: std.mem.Allocator, a: ParseValue, b: ParseValue): ParseValue! {
        let pa = try unsafe { alloc.create(ParseValue) };
        errdefer { unsafe { alloc.destroy(pa); } }
        let pb = try unsafe { alloc.create(ParseValue) };
        pa.* = a;
        pb.* = b;
        return .Pair(ParsePair{ first: pa, second: pb });
    }

    static fn makeSpanned(alloc: std.mem.Allocator, inner: ParseValue, sp: SimpleSpan): ParseValue! {
        let p = try unsafe { alloc.create(ParseValue) };
        p.* = inner;
        return .Spanned(SpannedValue{ inner: p, span: sp });
    }

    static fn makeOptional(alloc: std.mem.Allocator, val: ParseValue?): ParseValue! {
        if (v := val) {
            let p = try unsafe { alloc.create(ParseValue) };
            p.* = v;
            return .Optional(p);
        }
        return .Optional(null);
    }

    static fn makeLeft(alloc: std.mem.Allocator, val: ParseValue): ParseValue! {
        let p = try unsafe { alloc.create(ParseValue) };
        p.* = val;
        return .EitherLeft(p);
    }

    static fn makeRight(alloc: std.mem.Allocator, val: ParseValue): ParseValue! {
        let p = try unsafe { alloc.create(ParseValue) };
        p.* = val;
        return .EitherRight(p);
    }

    static fn makeTagged(alloc: std.mem.Allocator, tag: string, children: []const ParseValue): ParseValue! {
        const buf = try unsafe { alloc.dupe(ParseValue, children) };
        return .Tagged(TaggedValue{ tag: tag, children: buf });
    }

    static fn makeList(alloc: std.mem.Allocator, items: []const ParseValue): ParseValue! {
        const buf = try unsafe { alloc.dupe(ParseValue, items) };
        return .List(buf);
    }

    fn kind(): ParseValueKind {
        return switch (_) {
            .Unit => .Unit,
            .Bool => .Bool,
            .Int => .Int,
            .UInt => .UInt,
            .Float => .Float,
            .Byte => .Byte,
            .Char => .Char,
            .Str => .Str,
            .OwnedStr => .OwnedStr,
            .Bytes => .Bytes,
            .Span => .Span,
            .Spanned => .Spanned,
            .Pair => .Pair,
            .List => .List,
            .Map => .Map,
            .Optional => .Optional,
            .EitherLeft => .EitherLeft,
            .EitherRight => .EitherRight,
            .Tagged => .Tagged,
            .ErrorPlaceholder => .ErrorPlaceholder,
        };
    }

    fn isUnit(): bool {
        return switch (_) {
            .Unit => true,
            else => false,
        };
    }

    fn asBool(): bool? {
        return switch (_) {
            .Bool v => v,
            else => null,
        };
    }

    fn asInt(): i64? {
        return switch (_) {
            .Int v => v,
            .UInt v => v as i64,
            .Byte v => i64(v),
            .Char v => i64(v),
            else => null,
        };
    }

    fn asUInt(): u64? {
        return switch (_) {
            .UInt v => v,
            .Int v => if (v >= 0) v as u64 else null,
            .Byte v => u64(v),
            .Char v => u64(v),
            else => null,
        };
    }

    fn asFloat(): f64? {
        return switch (_) {
            .Float v => v,
            .Int v => @floatFromInt(v),
            .UInt v => @floatFromInt(v),
            else => null,
        };
    }

    fn asByte(): u8? {
        return switch (_) {
            .Byte v => v,
            .Char v => if (v <= 0xFF) v as u8 else null,
            else => null,
        };
    }

    fn asChar(): u32? {
        return switch (_) {
            .Char v => v,
            .Byte v => u32(v),
            else => null,
        };
    }

    fn asStr(): string? {
        return switch (_) {
            .Str s => s,
            .OwnedStr s => s,
            .Bytes b => b,
            else => null,
        };
    }

    fn asBytes(): ([]const u8)? {
        return switch (_) {
            .Bytes b => b,
            .Str s => s,
            .OwnedStr s => s,
            else => null,
        };
    }

    fn asSpan(): SimpleSpan? {
        return switch (_) {
            .Span sp => sp,
            .Spanned sv => sv.span,
            else => null,
        };
    }

    fn asList(): ([]const ParseValue)? {
        return switch (_) {
            .List items => items,
            else => null,
        };
    }

    fn asPair(): ParsePair? {
        return switch (_) {
            .Pair pr => pr,
            else => null,
        };
    }

    fn asTagged(): TaggedValue? {
        return switch (_) {
            .Tagged tv => tv,
            else => null,
        };
    }

    fn pairFirst(): ParseValue? {
        return switch (_) {
            .Pair pr => unsafe { pr.first.* },
            else => null,
        };
    }

    fn pairSecond(): ParseValue? {
        return switch (_) {
            .Pair pr => unsafe { pr.second.* },
            else => null,
        };
    }

    fn unwrapOptional(): ParseValue? {
        switch (_) {
            .Optional opt => {
                if (p := opt) {
                    return unsafe { p.* };
                }
                return null;
            },
            else => return null,
        }
    }

    fn isPresentOptional(): bool {
        return switch (_) {
            .Optional opt => opt != null,
            else => false,
        };
    }

    /// Structural equality check between two `ParseValue` instances.
    fn eq(other: ParseValue): bool {
        if (_.kind() != other.kind()) return false;
        return switch (_) {
            .Unit => true,
            .Bool a => a == other.asBool().?,
            .Int a => a == other.asInt().?,
            .UInt a => a == other.asUInt().?,
            .Float a => a == other.asFloat().?,
            .Byte a => a == other.asByte().?,
            .Char a => a == other.asChar().?,
            .Str a => std.mem.eql(u8, a, other.asStr().?),
            .OwnedStr a => std.mem.eql(u8, a, other.asStr().?),
            .Bytes a => std.mem.eql(u8, a, other.asBytes().?),
            .Span a => a.eq(other.asSpan().?),
            .Spanned a => {
                const b = switch (other) {
                    .Spanned sv => sv,
                    else => return false,
                };
                return a.span.eq(b.span) && unsafe { a.inner.*.eq(b.inner.*) };
            },
            .Pair a => {
                const b = other.asPair().?;
                return unsafe { a.first.*.eq(b.first.*) && a.second.*.eq(b.second.*) };
            },
            .List a => {
                const b = other.asList().?;
                if (a.len != b.len) return false;
                let i: usize = 0;
                while (i < a.len) : (i += 1) {
                    if (!a[i].eq(b[i])) return false;
                }
                return true;
            },
            .Map a => {
                const b = switch (other) {
                    .Map m => m,
                    else => return false,
                };
                if (a.len != b.len) return false;
                let i: usize = 0;
                while (i < a.len) : (i += 1) {
                    if (!std.mem.eql(u8, a[i].key, b[i].key)) return false;
                    if (!a[i].value.eq(b[i].value)) return false;
                }
                return true;
            },
            .Optional a => {
                const b = switch (other) {
                    .Optional opt => opt,
                    else => return false,
                };
                if (a == null && b == null) return true;
                if (a == null || b == null) return false;
                return unsafe { a.?.*.eq(b.?.*) };
            },
            .EitherLeft a => {
                const b = switch (other) {
                    .EitherLeft p => p,
                    else => return false,
                };
                return unsafe { a.*.eq(b.*) };
            },
            .EitherRight a => {
                const b = switch (other) {
                    .EitherRight p => p,
                    else => return false,
                };
                return unsafe { a.*.eq(b.*) };
            },
            .Tagged a => {
                const b = other.asTagged().?;
                if (!std.mem.eql(u8, a.tag, b.tag)) return false;
                if (a.children.len != b.children.len) return false;
                let i: usize = 0;
                while (i < a.children.len) : (i += 1) {
                    if (!a.children[i].eq(b.children[i])) return false;
                }
                return true;
            },
            .ErrorPlaceholder a => {
                const b = switch (other) {
                    .ErrorPlaceholder s => s,
                    else => return false,
                };
                return std.mem.eql(u8, a, b);
            },
        };
    }

    /// Deep-free heap allocations inside a `ParseValue`.
    fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .OwnedStr s => unsafe { alloc.free(s) },
            .Spanned sv => {
                unsafe {
                    sv.inner.deinit(alloc);
                    unsafe { alloc.destroy(sv.inner); }
                }
            },
            .Pair pr => {
                unsafe {
                    pr.first.deinit(alloc);
                    unsafe { alloc.destroy(pr.first); }
                    pr.second.deinit(alloc);
                    unsafe { alloc.destroy(pr.second); }
                }
            },
            .List items => {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    items[i].deinit(alloc);
                }
                unsafe { alloc.free(items); }
            },
            .Map entries => {
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    entries[i].value.deinit(alloc);
                }
                unsafe { alloc.free(entries); }
            },
            .Optional opt => {
                if (p := opt) {
                    unsafe {
                        p.deinit(alloc);
                        unsafe { alloc.destroy(p); }
                    }
                }
            },
            .EitherLeft p => {
                unsafe {
                    p.deinit(alloc);
                    unsafe { alloc.destroy(p); }
                }
            },
            .EitherRight p => {
                unsafe {
                    p.deinit(alloc);
                    unsafe { alloc.destroy(p); }
                }
            },
            .Tagged tv => {
                let i: usize = 0;
                while (i < tv.children.len) : (i += 1) {
                    tv.children[i].deinit(alloc);
                }
                unsafe { alloc.free(tv.children); }
            },
            else => {},
        }
        _.* = .Unit;
    }

    /// Deep-clone a `ParseValue` using `alloc`.
    fn clone(alloc: std.mem.Allocator): ParseValue! {
        return switch (_) {
            .Unit => .Unit,
            .Bool v => .Bool(v),
            .Int v => .Int(v),
            .UInt v => .UInt(v),
            .Float v => .Float(v),
            .Byte v => .Byte(v),
            .Char v => .Char(v),
            .Str s => .Str(s),
            .OwnedStr s => .OwnedStr(try unsafe { alloc.dupe(u8, s) }),
            .Bytes b => .Bytes(b),
            .Span sp => .Span(sp),
            .Spanned sv => {
                const cloned = try unsafe { sv.inner.clone(alloc) };
                return ParseValue.makeSpanned(alloc, cloned, sv.span);
            },
            .Pair pr => {
                const c1 = try unsafe { pr.first.clone(alloc) };
                const c2 = try unsafe { pr.second.clone(alloc) };
                return ParseValue.makePair(alloc, c1, c2);
            },
            .List items => {
                let buf = try unsafe { alloc.alloc(ParseValue, items.len) };
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    buf[i] = try items[i].clone(alloc);
                }
                return .List(buf);
            },
            .Map entries => {
                let buf = try unsafe { alloc.alloc(ParseEntry, entries.len) };
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    buf[i] = ParseEntry{
                        key: entries[i].key,
                        value: try entries[i].value.clone(alloc),
                    };
                }
                return .Map(buf);
            },
            .Optional opt => {
                if (p := opt) {
                    const c = try unsafe { p.clone(alloc) };
                    return ParseValue.makeOptional(alloc, c);
                }
                return .Optional(null);
            },
            .EitherLeft p => {
                const c = try unsafe { p.clone(alloc) };
                return ParseValue.makeLeft(alloc, c);
            },
            .EitherRight p => {
                const c = try unsafe { p.clone(alloc) };
                return ParseValue.makeRight(alloc, c);
            },
            .Tagged tv => {
                let buf = try unsafe { alloc.alloc(ParseValue, tv.children.len) };
                let i: usize = 0;
                while (i < tv.children.len) : (i += 1) {
                    buf[i] = try tv.children[i].clone(alloc);
                }
                return .Tagged(TaggedValue{ tag: tv.tag, children: buf });
            },
            .ErrorPlaceholder s => .ErrorPlaceholder(s),
        };
    }

    /// Format a human-readable debug representation of this `ParseValue`.
    fn formatDebug(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        try _.writeDebug(alloc, *out);
        return out.toOwnedSlice();
    }

    fn writeDebug(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8))! {
        switch (_) {
            .Unit => try out.appendSlice(alloc, "()"),
            .Bool v => try out.print(alloc, "{any}", .{v}),
            .Int v => try out.print(alloc, "{d}", .{v}),
            .UInt v => try out.print(alloc, "{d}", .{v}),
            .Float v => try out.print(alloc, "{d}", .{v}),
            .Byte v => try out.print(alloc, "0x{x:0>2}", .{v}),
            .Char v => try out.print(alloc, "U+{x:0>4}", .{v}),
            .Str s => try out.print(alloc, "\"{s}\"", .{s}),
            .OwnedStr s => try out.print(alloc, "\"{s}\"", .{s}),
            .Bytes b => try out.print(alloc, "bytes[{d}]", .{b.len}),
            .Span sp => try out.print(alloc, "{d}..{d}", .{ sp.start, sp.end }),
            .Spanned sv => {
                try unsafe { sv.inner.writeDebug(alloc, out) };
                try out.print(alloc, "@{d}..{d}", .{ sv.span.start, sv.span.end });
            },
            .Pair pr => {
                try out.append(alloc, '(');
                try unsafe { pr.first.writeDebug(alloc, out) };
                try out.appendSlice(alloc, ", ");
                try unsafe { pr.second.writeDebug(alloc, out) };
                try out.append(alloc, ')');
            },
            .List items => {
                try out.append(alloc, '[');
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try items[i].writeDebug(alloc, out);
                }
                try out.append(alloc, ']');
            },
            .Map entries => {
                try out.append(alloc, '{');
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try out.print(alloc, "{s}: ", .{entries[i].key});
                    try entries[i].value.writeDebug(alloc, out);
                }
                try out.append(alloc, '}');
            },
            .Optional opt => {
                if (p := opt) {
                    try out.appendSlice(alloc, "Some(");
                    try unsafe { p.writeDebug(alloc, out) };
                    try out.append(alloc, ')');
                } else {
                    try out.appendSlice(alloc, "None");
                }
            },
            .EitherLeft p => {
                try out.appendSlice(alloc, "Left(");
                try unsafe { p.writeDebug(alloc, out) };
                try out.append(alloc, ')');
            },
            .EitherRight p => {
                try out.appendSlice(alloc, "Right(");
                try unsafe { p.writeDebug(alloc, out) };
                try out.append(alloc, ')');
            },
            .Tagged tv => {
                try out.print(alloc, "{s}(", .{tv.tag});
                let i: usize = 0;
                while (i < tv.children.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try tv.children[i].writeDebug(alloc, out);
                }
                try out.append(alloc, ')');
            },
            .ErrorPlaceholder msg => try out.print(alloc, "<err:{s}>", .{msg}),
        }
    }
}
