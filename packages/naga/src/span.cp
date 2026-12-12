// Source code spans, locations, diagnostic formatting, and NonMaxU32.
// Ported from `naga-31.0.1/src/span.rs`, `src/error.rs`, and `src/non_max_u32.rs`.

const std = @import("std");

/// A `u32` guaranteed never to be `0xFFFF_FFFF` (`std.math.maxInt(u32)`).
/// Mirrors `naga::non_max_u32::NonMaxU32`.
pub struct NonMaxU32 {
    raw_value: u32,

    pub const MAX_VALUE: u32 = 0xFFFF_FFFE;
    pub const ZERO: NonMaxU32 = NonMaxU32{ raw_value: 0 };

    static fn new(value: u32): NonMaxU32? {
        if (value == std.math.maxInt(u32)) {
            return null;
        }
        return NonMaxU32{ raw_value: value };
    }

    static fn newUnchecked(value: u32): NonMaxU32 {
        return NonMaxU32{ raw_value: value };
    }

    static fn fromUsize(value: usize): NonMaxU32? {
        if (value >= std.math.maxInt(u32)) {
            return null;
        }
        return NonMaxU32{ raw_value: u32(value) };
    }

    fn get(): u32 {
        return _.raw_value;
    }

    fn asUsize(): usize {
        return usize(_.raw_value);
    }

    fn checkedAdd(rhs: u32): NonMaxU32? {
        const sum: u64 = u64(_.raw_value) + u64(rhs);
        if (sum >= u64(std.math.maxInt(u32))) {
            return null;
        }
        return NonMaxU32{ raw_value: u32(sum) };
    }

    fn checkedSub(rhs: u32): NonMaxU32? {
        if (rhs > _.raw_value) {
            return null;
        }
        return NonMaxU32{ raw_value: _.raw_value - rhs };
    }

    fn eql(other: NonMaxU32): bool {
        return _.raw_value == other.raw_value;
    }

    fn lessThan(other: NonMaxU32): bool {
        return _.raw_value < other.raw_value;
    }

    fn order(other: NonMaxU32): std.math.Order {
        return std.math.order(_.raw_value, other.raw_value);
    }
}

/// A half-open byte index range `[start, end)`.
pub struct ByteRange {
    start: usize,
    end: usize,

    static fn new(start: usize, end: usize): ByteRange {
        return ByteRange{ start: start, end: end };
    }

    fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    fn isEmpty(): bool {
        return _.end <= _.start;
    }

    fn contains(pos: usize): bool {
        return pos >= _.start && pos < _.end;
    }

    fn eql(other: ByteRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// A human-readable source location tailored for text source.
/// Mirrors `naga::SourceLocation`.
pub struct SourceLocation {
    /// 1-based line number.
    line_number: u32,
    /// 1-based column in bytes of the start of the span.
    line_position: u32,
    /// 0-based byte offset of the start of the span.
    offset: u32,
    /// Length in bytes of the span.
    length: u32,

    static fn zero(): SourceLocation {
        return SourceLocation{
            line_number: 1,
            line_position: 1,
            offset: 0,
            length: 0,
        };
    }

    fn eql(other: SourceLocation): bool {
        return _.line_number == other.line_number &&
            _.line_position == other.line_position &&
            _.offset == other.offset &&
            _.length == other.length;
    }

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(buf, "{d}:{d}", [_.line_number, _.line_position]) catch "0:0";
    }
}

/// A source code span `[start, end)` in bytes, used for error reporting.
/// Mirrors `naga::Span`.
pub struct Span {
    start: u32,
    end: u32,

    pub const UNDEFINED: Span = Span{ start: 0, end: 0 };

    /// Creates a new `Span` from a half-open range of byte indices.
    static fn new(start: u32, end: u32): Span {
        return Span{ start: start, end: end };
    }

    /// Creates a `Span` from `usize` byte indices.
    static fn fromRange(start: usize, end: usize): Span {
        return Span{
            start: u32(start),
            end: u32(end),
        };
    }

    /// Creates a `Span` from a `ByteRange`.
    static fn fromByteRange(r: ByteRange): Span {
        return Span{
            start: u32(r.start),
            end: u32(r.end),
        };
    }

    /// Returns a new `Span` starting at `_` and ending at `other`.
    fn until(other: Span): Span {
        return Span{
            start: _.start,
            end: other.end,
        };
    }

    /// Returns true if this span is defined (not `Span.UNDEFINED`).
    fn isDefined(): bool {
        return _.start != 0 || _.end != 0;
    }

    /// Returns byte length of the span.
    fn len(): u32 {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Modifies `_` to contain the smallest `Span` containing both `_` and `other`.
    fn subsume(*_, other: Span) {
        if (!_.isDefined()) {
            _.start = other.start;
            _.end = other.end;
        } else if (!other.isDefined()) {
            return;
        } else {
            if (other.start < _.start) {
                _.start = other.start;
            }
            if (other.end > _.end) {
                _.end = other.end;
            }
        }
    }

    /// Returns a new `Span` that subsumes both `_` and `other`.
    fn merged(other: Span): Span {
        let s = Span{ start: _.start, end: _.end };
        s.subsume(other);
        return s;
    }

    /// Returns the smallest `Span` containing all spans in `spans`.
    static fn totalSpan(spans: []const Span): Span {
        let total = Span.UNDEFINED;
        for (sp of spans) {
            total.subsume(sp);
        }
        return total;
    }

    /// Converts `_` to a `ByteRange` if defined.
    fn toRange(): ByteRange? {
        if (_.isDefined()) {
            return ByteRange{
                start: usize(_.start),
                end: usize(_.end),
            };
        }
        return null;
    }

    /// Extracts the substring of `source` covered by this span.
    fn slice(source: string): string {
        const s = usize(_.start);
        const e = usize(_.end);
        if (s > source.len || e > source.len || s > e) {
            return "";
        }
        return source[s..e];
    }

    /// Computes the `SourceLocation` for this span in `source`.
    fn location(source: string): SourceLocation {
        const clamped_start: usize = if (usize(_.start) <= source.len) usize(_.start) else source.len;
        const clamped_end: usize = if (usize(_.end) <= source.len) usize(_.end) else source.len;
        let line_number: u32 = 1;
        let line_start: usize = 0;
        let i: usize = 0;
        while (i < clamped_start) {
            if (source[i] == '\n') {
                line_number += 1;
                line_start = i + 1;
            }
            i += 1;
        }
        const line_position: u32 = u32(clamped_start - line_start) + 1;
        const length: u32 = if (clamped_end >= clamped_start) u32(clamped_end - clamped_start) else 0;
        return SourceLocation{
            line_number: line_number,
            line_position: line_position,
            offset: u32(clamped_start),
            length: length,
        };
    }

    fn eql(other: Span): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// A source code span together with a user-readable description.
/// Mirrors `naga::SpanContext`.
pub struct SpanContext {
    span: Span,
    description: string,

    static fn new(span: Span, description: string): SpanContext {
        return SpanContext{
            span: span,
            description: description,
        };
    }

    fn eql(other: SpanContext): bool {
        return _.span.eql(other.span) && std.mem.eql(u8, _.description, other.description);
    }
}

/// Wrapper for an error value `E`, augmenting it with a list of `SpanContext`s.
/// Mirrors `naga::WithSpan<E>`.
pub fn WithSpan(comptime E: type): type {
    return struct {
        inner: E,
        spans: std.ArrayListUnmanaged(SpanContext) = std.ArrayListUnmanaged(SpanContext).empty,

        const Self = @This();

        pub fn init(inner: E): Self {
            return Self{
                inner: inner,
                spans: std.ArrayListUnmanaged(SpanContext).empty,
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.spans.deinit(allocator);
        }

        pub fn intoInner(): E {
            return _.inner;
        }

        pub fn asInner(): *const E {
            return &_.inner;
        }

        pub fn getSpans(): []const SpanContext {
            return _.spans.items;
        }

        pub fn addSpan(*_, allocator: std.mem.Allocator, span: Span, description: string): void! {
            if (span.isDefined()) {
                try _.spans.append(allocator, SpanContext.new(span, description));
            }
        }

        pub fn addContext(*_, allocator: std.mem.Allocator, ctx: SpanContext): void! {
            try _.addSpan(allocator, ctx.span, ctx.description);
        }

        pub fn location(source: string): SourceLocation? {
            if (_.spans.items.len == 0 || source.len == 0) {
                return null;
            }
            return _.spans.items[0].span.location(source);
        }

        pub fn emitToString(allocator: std.mem.Allocator, source: string, message: string): ([]u8)! {
            return formatSpannedError(allocator, source, message, _.spans.items);
        }
    };
}

/// A shader error pairing source text, optional label, and inner error value.
/// Mirrors `naga::error::ShaderError<E>`.
pub fn ShaderError(comptime E: type): type {
    return struct {
        source: string,
        label: string? = null,
        inner: E,

        const Self = @This();

        pub fn init(source: string, label: string?, inner: E): Self {
            return Self{
                source: source,
                label: label,
                inner: inner,
            };
        }
    };
}

/// Replaces ASCII control characters (except `\n`, `\r`, `\t`) with the Unicode
/// replacement character `U+FFFD` to match `naga::error::replace_control_chars`.
pub fn replaceControlChars(allocator: std.mem.Allocator, input: string): ([]u8)! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (b of input) {
        if ((b < 0x20 && b != '\n' && b != '\r' && b != '\t') || b == 0x7F) {
            try out.appendSlice(allocator, "\xEF\xBF\xBD");
        } else {
            try out.append(allocator, b);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Returns the text of the 1-based line `target_line` in `source`.
pub fn getSourceLine(source: string, target_line: u32): string {
    if (target_line == 0) {
        return "";
    }
    let current_line: u32 = 1;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i < source.len) {
        if (source[i] == '\n') {
            if (current_line == target_line) {
                let line_end = i;
                if (line_end > line_start && source[line_end - 1] == '\r') {
                    line_end -= 1;
                }
                return source[line_start..line_end];
            }
            current_line += 1;
            line_start = i + 1;
        }
        i += 1;
    }
    if (current_line == target_line) {
        let line_end = source.len;
        if (line_end > line_start && source[line_end - 1] == '\r') {
            line_end -= 1;
        }
        return source[line_start..line_end];
    }
    return "";
}

/// Formats a human-readable diagnostic report for `message` and `spans` against `source`.
pub fn formatSpannedError(
    allocator: std.mem.Allocator,
    source: string,
    message: string,
    spans: []const SpanContext,
): ([]u8)! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    const writer = out.writer(allocator);

    try writer.print("error: {s}\n", [message]);
    for (ctx of spans) {
        if (!ctx.span.isDefined()) {
            continue;
        }
        const loc = ctx.span.location(source);
        const line_text = getSourceLine(source, loc.line_number);
        try writer.print("  --> line {d}:{d}\n", [loc.line_number, loc.line_position]);
        try writer.print("   |\n", []);
        try writer.print("{d: >3} | {s}\n", [loc.line_number, line_text]);
        try writer.print("   | ", []);
        let col: u32 = 1;
        while (col < loc.line_position) {
            try writer.writeByte(' ');
            col += 1;
        }
        const caret_len: u32 = if (loc.length == 0) 1 else loc.length;
        let k: u32 = 0;
        while (k < caret_len && k < 80) {
            try writer.writeByte('^');
            k += 1;
        }
        if (ctx.description.len > 0) {
            try writer.print(" {s}", [ctx.description]);
        }
        try writer.writeByte('\n');
    }
    return out.toOwnedSlice(allocator);
}
