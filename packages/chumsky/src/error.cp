// packages/chumsky/src/error.cp — Parse error types, merging, and diagnostics (chumsky::error)
// Faithful port of chumsky@0.14.2 src/error.rs: EmptyErr, Cheap, Simple, RichPattern, RichReason, Rich.

const std = @import("std");
import { SimpleSpan, SourceMap } from "./span.cp";
import { CowStr } from "./either.cp";

/// Zero-sized, zero-allocation error type for maximum parsing throughput.
/// Mirrors `chumsky::error::EmptyErr`.
pub struct EmptyErr {
    _unused: u8 = 0,

    static fn defaultErr(): EmptyErr {
        return EmptyErr{};
    }

    fn merge(other: EmptyErr): EmptyErr {
        * = other;
        return EmptyErr{};
    }

    fn eq(other: EmptyErr): bool {
        * = other;
        return true;
    }

    fn formatInto(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "parse error", .{}) catch buf[0..0];
    }
}

/// Lightweight error type recording only the source span where failure occurred.
/// Mirrors `chumsky::error::Cheap<S>`.
pub struct Cheap {
    span: SimpleSpan = SimpleSpan{},

    static fn init(span: SimpleSpan): Cheap {
        return Cheap{ span: span };
    }

    fn getSpan(): SimpleSpan {
        return _.span;
    }

    /// Merge two `Cheap` errors, preferring the one further along in the input.
    fn merge(other: Cheap): Cheap {
        if (other.span.start > _.span.start) {
            return other;
        }
        if (other.span.start == _.span.start && other.span.end > _.span.end) {
            return other;
        }
        return _;
    }

    fn eq(other: Cheap): bool {
        return _.span.eq(other.span);
    }

    fn formatInto(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "error at {d}..{d}", .{ _.span.start, _.span.end }) catch buf[0..0];
    }
}

/// Simple error recording the span and the unexpected token (or EOF) found there.
/// Mirrors `chumsky::error::Simple<'a, T, S>`.
pub struct Simple {
    span: SimpleSpan = SimpleSpan{},
    found: string? = null,
    found_byte: u8? = null,

    static fn init(found: string?, span: SimpleSpan): Simple {
        return Simple{
            span: span,
            found: found,
            found_byte: if (f := found) (if (f.len > 0) f[0] else null) else null,
        };
    }

    static fn fromByte(found_b: u8?, span: SimpleSpan): Simple {
        return Simple{
            span: span,
            found: null,
            found_byte: found_b,
        };
    }

    fn getSpan(): SimpleSpan {
        return _.span;
    }

    fn getFound(): string? {
        return _.found;
    }

    fn getFoundByte(): u8? {
        return _.found_byte;
    }

    fn isEndOfInput(): bool {
        return _.found == null && _.found_byte == null;
    }

    fn merge(other: Simple): Simple {
        if (other.span.start > _.span.start) {
            return other;
        }
        if (other.span.start == _.span.start && other.span.end > _.span.end) {
            return other;
        }
        return _;
    }

    fn eq(other: Simple): bool {
        if (!_.span.eq(other.span)) return false;
        if (_.found_byte != other.found_byte) return false;
        if (_.found == null && other.found == null) return true;
        if (_.found == null || other.found == null) return false;
        return std.mem.eql(u8, _.found.?, other.found.?);
    }

    fn formatInto(buf: []u8): []const u8 {
        if (f := _.found) {
            return std.fmt.bufPrint(buf, "found '{s}' at {d}..{d}", .{ f, _.span.start, _.span.end }) catch buf[0..0];
        }
        if (b := _.found_byte) {
            return std.fmt.bufPrint(buf, "found byte 0x{x:0>2} at {d}..{d}", .{ b, _.span.start, _.span.end }) catch buf[0..0];
        }
        return std.fmt.bufPrint(buf, "found end of input at {d}..{d}", .{ _.span.start, _.span.end }) catch buf[0..0];
    }
}

/// Pattern describing what a parser expected at a failure site.
/// Mirrors `chumsky::error::RichPattern<'a, T>`.
pub enum RichPattern {
    /// A specific expected token or literal string.
    Token: string,
    /// A specific expected byte.
    Byte: u8,
    /// A specific expected Unicode scalar value.
    Char: u32,
    /// A human-readable grammar label (e.g. `"expression"`, `"digit"`).
    Label: string,
    /// An expected identifier (e.g. from `text::ident`).
    Identifier: string,
    /// Any token was expected.
    SomethingElse,
    /// End of input was expected.
    EndOfInput,

    static fn token(s: string): RichPattern {
        return .Token(s);
    }

    static fn byte(b: u8): RichPattern {
        return .Byte(b);
    }

    static fn char(cp: u32): RichPattern {
        return .Char(cp);
    }

    static fn label(s: string): RichPattern {
        return .Label(s);
    }

    static fn identifier(s: string): RichPattern {
        return .Identifier(s);
    }

    static fn somethingElse(): RichPattern {
        return .SomethingElse;
    }

    static fn endOfInput(): RichPattern {
        return .EndOfInput;
    }

    fn eq(other: RichPattern): bool {
        return switch (_) {
            .Token a => switch (other) {
                .Token b => std.mem.eql(u8, a, b),
                else => false,
            },
            .Byte a => switch (other) {
                .Byte b => a == b,
                else => false,
            },
            .Char a => switch (other) {
                .Char b => a == b,
                else => false,
            },
            .Label a => switch (other) {
                .Label b => std.mem.eql(u8, a, b),
                else => false,
            },
            .Identifier a => switch (other) {
                .Identifier b => std.mem.eql(u8, a, b),
                else => false,
            },
            .SomethingElse => switch (other) {
                .SomethingElse => true,
                else => false,
            },
            .EndOfInput => switch (other) {
                .EndOfInput => true,
                else => false,
            },
        };
    }

    fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8))! {
        switch (_) {
            .Token s => try out.print(alloc, "'{s}'", .{s}),
            .Byte b => {
                if (b >= 0x20 && b <= 0x7E) {
                    try out.print(alloc, "'{c}'", .{b});
                } else {
                    try out.print(alloc, "0x{x:0>2}", .{b});
                }
            },
            .Char cp => {
                if (cp >= 0x20 && cp <= 0x7E) {
                    try out.print(alloc, "'{c}'", .{cp as u8});
                } else {
                    try out.print(alloc, "U+{x:0>4}", .{cp});
                }
            },
            .Label s => try out.appendSlice(alloc, s),
            .Identifier s => try out.print(alloc, "identifier '{s}'", .{s}),
            .SomethingElse => try out.appendSlice(alloc, "something else"),
            .EndOfInput => try out.appendSlice(alloc, "end of input"),
        }
    }
}

/// Tag classifying a `RichReason`.
pub enum RichReasonKind {
    ExpectedFound,
    Custom,
}

/// Context frame attached to a `Rich` error as it unwinds through labelled parsers.
pub struct RichContext {
    label: RichPattern,
    span: SimpleSpan,

    static fn init(label: RichPattern, span: SimpleSpan): RichContext {
        return RichContext{ label: label, span: span };
    }

    fn eq(other: RichContext): bool {
        return _.span.eq(other.span) && _.label.eq(other.label);
    }
}

/// Reason why a `Rich` parse error occurred.
/// Mirrors `chumsky::error::RichReason<'a, T, C>`.
pub struct RichReason {
    kind: RichReasonKind = .ExpectedFound,
    expected: std.ArrayListUnmanaged(RichPattern) = .empty,
    found: RichPattern? = null,
    custom_msg: CowStr = CowStr{},

    static fn expectedFound(alloc: std.mem.Allocator, expected_slice: []const RichPattern, found: RichPattern?): RichReason! {
        let r = RichReason{
            kind: .ExpectedFound,
            expected: .empty,
            found: found,
            custom_msg: CowStr{},
        };
        let i: usize = 0;
        while (i < expected_slice.len) : (i += 1) {
            try r.addExpected(alloc, expected_slice[i]);
        }
        return r;
    }

    static fn expectedOne(alloc: std.mem.Allocator, pat: RichPattern, found: RichPattern?): RichReason! {
        let r = RichReason{
            kind: .ExpectedFound,
            expected: .empty,
            found: found,
            custom_msg: CowStr{},
        };
        try r.expected.append(alloc, pat);
        return r;
    }

    static fn custom(msg: string): RichReason {
        return RichReason{
            kind: .Custom,
            expected: .empty,
            found: null,
            custom_msg: CowStr.borrowed(msg),
        };
    }

    static fn customOwned(alloc: std.mem.Allocator, msg: string): RichReason! {
        return RichReason{
            kind: .Custom,
            expected: .empty,
            found: null,
            custom_msg: try CowStr.cloneInto(alloc, msg),
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.expected.deinit(alloc);
        _.custom_msg.deinit(alloc);
    }

    fn isCustom(): bool {
        return _.kind == .Custom;
    }

    fn isExpectedFound(): bool {
        return _.kind == .ExpectedFound;
    }

    fn getMessage(): string? {
        if (_.kind == .Custom) return _.custom_msg.asStr();
        return null;
    }

    /// Add an expected pattern if not already present (deduplicated).
    fn addExpected(*_, alloc: std.mem.Allocator, pat: RichPattern)! {
        let i: usize = 0;
        while (i < _.expected.items.len) : (i += 1) {
            if (_.expected.items[i].eq(pat)) return;
        }
        try _.expected.append(alloc, pat);
    }

    /// Replace all expected patterns with a single label pattern.
    fn replaceExpected(*_, alloc: std.mem.Allocator, pat: RichPattern)! {
        _.expected.clearRetainingCapacity();
        try _.expected.append(alloc, pat);
    }

    /// Merge another `RichReason` into this one (chumsky union semantics).
    fn mergeWith(*_, alloc: std.mem.Allocator, other: RichReason)! {
        if (_.kind == .Custom) {
            return;
        }
        if (other.kind == .Custom) {
            _.expected.clearRetainingCapacity();
            _.kind = .Custom;
            _.found = null;
            _.custom_msg.deinit(alloc);
            _.custom_msg = try other.custom_msg.clone(alloc);
            return;
        }
        let i: usize = 0;
        while (i < other.expected.items.len) : (i += 1) {
            try _.addExpected(alloc, other.expected.items[i]);
        }
        if (_.found == null && other.found != null) {
            _.found = other.found;
        }
    }

    fn clone(alloc: std.mem.Allocator): RichReason! {
        let out = RichReason{
            kind: _.kind,
            expected: .empty,
            found: _.found,
            custom_msg: try _.custom_msg.clone(alloc),
        };
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.expected.items.len) : (i += 1) {
            try out.expected.append(alloc, _.expected.items[i]);
        }
        return out;
    }

    fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8))! {
        if (_.kind == .Custom) {
            try out.appendSlice(alloc, _.custom_msg.asStr());
            return;
        }
        try out.appendSlice(alloc, "found ");
        if (f := _.found) {
            try f.writeTo(alloc, out);
        } else {
            try out.appendSlice(alloc, "end of input");
        }
        if (_.expected.items.len > 0) {
            try out.appendSlice(alloc, ", expected ");
            let i: usize = 0;
            while (i < _.expected.items.len) : (i += 1) {
                if (i > 0) {
                    if (i + 1 == _.expected.items.len) {
                        try out.appendSlice(alloc, " or ");
                    } else {
                        try out.appendSlice(alloc, ", ");
                    }
                }
                try _.expected.items[i].writeTo(alloc, out);
            }
        }
    }
}

/// Full-featured diagnostic error type with span, reason, expected set, and context stack.
/// Mirrors `chumsky::error::Rich<'a, T, S, C>`.
pub struct Rich {
    span: SimpleSpan = SimpleSpan{},
    reason: RichReason = RichReason{},
    contexts: std.ArrayListUnmanaged(RichContext) = .empty,

    static fn expectedFound(alloc: std.mem.Allocator, expected_slice: []const RichPattern, found: RichPattern?, span: SimpleSpan): Rich! {
        return Rich{
            span: span,
            reason: try RichReason.expectedFound(alloc, expected_slice, found),
            contexts: .empty,
        };
    }

    static fn expectedOne(alloc: std.mem.Allocator, pat: RichPattern, found: RichPattern?, span: SimpleSpan): Rich! {
        return Rich{
            span: span,
            reason: try RichReason.expectedOne(alloc, pat, found),
            contexts: .empty,
        };
    }

    static fn custom(span: SimpleSpan, msg: string): Rich {
        return Rich{
            span: span,
            reason: RichReason.custom(msg),
            contexts: .empty,
        };
    }

    static fn customOwned(alloc: std.mem.Allocator, span: SimpleSpan, msg: string): Rich! {
        return Rich{
            span: span,
            reason: try RichReason.customOwned(alloc, msg),
            contexts: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.reason.deinit(alloc);
        _.contexts.deinit(alloc);
    }

    fn getSpan(): SimpleSpan {
        return _.span;
    }

    fn getFound(): RichPattern? {
        return _.reason.found;
    }

    fn expectedItems(): []const RichPattern {
        return _.reason.expected.items;
    }

    fn contextItems(): []const RichContext {
        return _.contexts.items;
    }

    /// Push a labelled context frame onto this error (chumsky `LabelError::in_context`).
    fn pushContext(*_, alloc: std.mem.Allocator, label: RichPattern, ctx_span: SimpleSpan)! {
        let i: usize = 0;
        while (i < _.contexts.items.len) : (i += 1) {
            if (_.contexts.items[i].span.eq(ctx_span) && _.contexts.items[i].label.eq(label)) {
                return;
            }
        }
        try _.contexts.append(alloc, RichContext.init(label, ctx_span));
    }

    /// Replace expected patterns with a single label (chumsky `LabelError::label_with`).
    fn labelWith(*_, alloc: std.mem.Allocator, label: RichPattern)! {
        if (_.reason.kind == .ExpectedFound) {
            try _.reason.replaceExpected(alloc, label);
        }
    }

    /// Merge another `Rich` error into this one following chumsky's furthest-span priority rule:
    /// - If `other.span.start > self.span.start`, replace `self` with `other`.
    /// - If `other.span.start == self.span.start`, merge their expected sets & contexts.
    /// - If `other.span.start < self.span.start`, keep `self`.
    fn mergeWith(*_, alloc: std.mem.Allocator, other: Rich)! {
        if (other.span.start > _.span.start) {
            _.deinit(alloc);
            _.* = try other.clone(alloc);
            return;
        }
        if (other.span.start < _.span.start) {
            return;
        }
        if (other.span.end > _.span.end) {
            _.span.end = other.span.end;
        }
        try _.reason.mergeWith(alloc, other.reason);
        let i: usize = 0;
        while (i < other.contexts.items.len) : (i += 1) {
            try _.pushContext(alloc, other.contexts.items[i].label, other.contexts.items[i].span);
        }
    }

    fn clone(alloc: std.mem.Allocator): Rich! {
        let out = Rich{
            span: _.span,
            reason: try _.reason.clone(alloc),
            contexts: .empty,
        };
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.contexts.items.len) : (i += 1) {
            try out.contexts.append(alloc, _.contexts.items[i]);
        }
        return out;
    }

    /// Format this `Rich` error into a newly allocated human-readable string.
    fn format(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.reason.writeTo(alloc, *out);
        try out.print(alloc, " at {d}..{d}", .{ _.span.start, _.span.end });
        if (_.contexts.items.len > 0) {
            try out.appendSlice(alloc, " (while parsing ");
            let i: usize = 0;
            while (i < _.contexts.items.len) : (i += 1) {
                if (i > 0) try out.appendSlice(alloc, " -> ");
                try _.contexts.items[i].label.writeTo(alloc, *out);
            }
            try out.append(alloc, ')');
        }
        return out.toOwnedSlice(alloc);
    }

    /// Format this `Rich` error with a source snippet from `source_map`.
    fn formatWithSource(alloc: std.mem.Allocator, source_map: SourceMap): ([]u8)! {
        const msg = try _.format(alloc);
        defer alloc.free(msg);
        return source_map.formatSnippet(alloc, _.span, msg);
    }
}

/// Collection of parse errors accumulated during parsing and error recovery.
pub struct ErrorBag {
    items: std.ArrayListUnmanaged(Rich) = .empty,
    alt_error: Rich? = null,
    max_errors: usize = 128,

    static fn init(max_errors: usize): ErrorBag {
        return ErrorBag{
            items: .empty,
            alt_error: null,
            max_errors: max_errors,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
        if (*alt := _.alt_error) {
            alt.deinit(alloc);
            _.alt_error = null;
        }
    }

    fn len(): usize {
        return _.items.items.len;
    }

    fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    fn hasErrors(): bool {
        return _.items.items.len > 0;
    }

    /// Emit a recovered or primary error into the error bag (consumes `err_val`).
    fn emit(*_, alloc: std.mem.Allocator, err_val: *Rich)! {
        if (_.items.items.len >= _.max_errors) {
            err_val.deinit(alloc);
            return;
        }
        try _.items.append(alloc, err_val.*);
        err_val.* = Rich{};
    }

    /// Merge a candidate alternative error (furthest-offset tracking for `choice` / `or`).
    fn mergeAlt(*_, alloc: std.mem.Allocator, err_val: *Rich)! {
        if (*alt := _.alt_error) {
            try alt.mergeWith(alloc, err_val.*);
            err_val.deinit(alloc);
        } else {
            _.alt_error = err_val.*;
            err_val.* = Rich{};
        }
    }

    /// Take the accumulated alternative error, clearing it from the bag.
    fn takeAlt(*_): Rich? {
        const res = _.alt_error;
        _.alt_error = null;
        return res;
    }

    /// Truncate errors back to `saved_len` (used on backtracking).
    fn truncate(*_, alloc: std.mem.Allocator, saved_len: usize) {
        while (_.items.items.len > saved_len) {
            let popped = _.items.pop().?;
            popped.deinit(alloc);
        }
    }

    /// Format all errors in the bag into a multi-line diagnostic report.
    fn formatAll(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (i > 0) try out.append(alloc, '\n');
            const s = try _.items.items[i].format(alloc);
            defer alloc.free(s);
            try out.appendSlice(alloc, s);
        }
        return out.toOwnedSlice(alloc);
    }
}
