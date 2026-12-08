// packages/chumsky/src/span.cp — Source spans, wrapped values, line/column mapping (chumsky::span)
// Faithful port of chumsky@0.14.2 src/span.rs with source location & line/col utilities.

const std = @import("std");

/// Ordering comparison result for spans and offsets.
pub enum SpanOrder {
    Less,
    Equal,
    Greater,
}

/// A lightweight byte-offset span `[start, end)` with an optional source context identifier.
/// Matches `chumsky::span::SimpleSpan<usize, usize>`.
pub struct SimpleSpan {
    start: usize = 0,
    end: usize = 0,
    context: usize = 0,

    /// Construct a new `SimpleSpan` with context ID `context` and byte range `[start, end)`.
    static fn init(context: usize, start: usize, end: usize): SimpleSpan {
        return SimpleSpan{
            start: start,
            end: end,
            context: context,
        };
    }

    /// Construct a `SimpleSpan` with default context `0`.
    static fn new(start: usize, end: usize): SimpleSpan {
        return SimpleSpan{
            start: start,
            end: end,
            context: 0,
        };
    }

    /// Construct a zero-length point span at `offset` with default context `0`.
    static fn splat(offset: usize): SimpleSpan {
        return SimpleSpan{
            start: offset,
            end: offset,
            context: 0,
        };
    }

    /// Construct a zero-length point span at `offset` with explicit `context`.
    static fn splatWithContext(context: usize, offset: usize): SimpleSpan {
        return SimpleSpan{
            start: offset,
            end: offset,
            context: context,
        };
    }

    /// Construct a span covering the full length `[0, total_len)`.
    static fn full(total_len: usize): SimpleSpan {
        return SimpleSpan{
            start: 0,
            end: total_len,
            context: 0,
        };
    }

    /// Return the start offset of this span.
    fn getStart(): usize {
        return _.start;
    }

    /// Return the exclusive end offset of this span.
    fn getEnd(): usize {
        return _.end;
    }

    /// Return the context identifier (e.g. file ID) of this span.
    fn getContext(): usize {
        return _.context;
    }

    /// Return the byte length `end - start` (0 if inverted).
    fn len(): usize {
        if (_.end >= _.start) {
            return _.end - _.start;
        }
        return 0;
    }

    /// Return true if `start >= end`.
    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Return true if `offset` lies within `[start, end)`.
    fn contains(offset: usize): bool {
        return offset >= _.start && offset < _.end;
    }

    /// Return true if `offset` lies within `[start, end]` (inclusive).
    fn containsInclusive(offset: usize): bool {
        return offset >= _.start && offset <= _.end;
    }

    /// Return true if `other` is completely contained within this span (same context).
    fn containsSpan(other: SimpleSpan): bool {
        return _.context == other.context && _.start <= other.start && other.end <= _.end;
    }

    /// Return true if this span overlaps with `other`.
    fn overlaps(other: SimpleSpan): bool {
        if (_.context != other.context) return false;
        return _.start < other.end && other.start < _.end;
    }

    /// Return true if this span is adjacent to or overlaps with `other`.
    fn touches(other: SimpleSpan): bool {
        if (_.context != other.context) return false;
        return _.start <= other.end && other.start <= _.end;
    }

    /// Union of two spans, covering from `min(start)` to `max(end)`.
    fn unionWith(other: SimpleSpan): SimpleSpan {
        const s = if (_.start < other.start) _.start else other.start;
        const e = if (_.end > other.end) _.end else other.end;
        return SimpleSpan{
            start: s,
            end: e,
            context: _.context,
        };
    }

    /// Intersection of two spans, or `null` if disjoint or different contexts.
    fn intersection(other: SimpleSpan): SimpleSpan? {
        if (_.context != other.context) return null;
        const s = if (_.start > other.start) _.start else other.start;
        const e = if (_.end < other.end) _.end else other.end;
        if (s > e) return null;
        return SimpleSpan{
            start: s,
            end: e,
            context: _.context,
        };
    }

    /// Extend this span to end at `other.end` (chumsky `Span::to_end`).
    fn toEnd(other: SimpleSpan): SimpleSpan {
        return SimpleSpan{
            start: _.start,
            end: other.end,
            context: _.context,
        };
    }

    /// Return a zero-length span at the start of this span.
    fn toStart(): SimpleSpan {
        return SimpleSpan{
            start: _.start,
            end: _.start,
            context: _.context,
        };
    }

    /// Return a zero-length span at the end of this span.
    fn atEnd(): SimpleSpan {
        return SimpleSpan{
            start: _.end,
            end: _.end,
            context: _.context,
        };
    }

    /// Shift both `start` and `end` forward by `delta` bytes.
    fn shift(delta: usize): SimpleSpan {
        return SimpleSpan{
            start: _.start + delta,
            end: _.end + delta,
            context: _.context,
        };
    }

    /// Shift both `start` and `end` backward by `delta` bytes (saturating at 0).
    fn shiftBack(delta: usize): SimpleSpan {
        const s = if (_.start >= delta) _.start - delta else 0;
        const e = if (_.end >= delta) _.end - delta else 0;
        return SimpleSpan{
            start: s,
            end: e,
            context: _.context,
        };
    }

    /// Return a copy of this span with a different context ID.
    fn withContext(ctx: usize): SimpleSpan {
        return SimpleSpan{
            start: _.start,
            end: _.end,
            context: ctx,
        };
    }

    /// Clamp this span to `[0, max_len]`.
    fn clamp(max_len: usize): SimpleSpan {
        const s = if (_.start <= max_len) _.start else max_len;
        const e = if (_.end <= max_len) _.end else max_len;
        return SimpleSpan{
            start: s,
            end: if (e < s) s else e,
            context: _.context,
        };
    }

    /// Extract the corresponding slice from `source`, clamped safely to bounds.
    fn sliceOf(source: []const u8): []const u8 {
        const clamped = _.clamp(source.len);
        return source[clamped.start..clamped.end];
    }

    /// Exact equality check (context, start, end).
    fn eq(other: SimpleSpan): bool {
        return _.context == other.context && _.start == other.start && _.end == other.end;
    }

    /// Lexicographic ordering by `(context, start, end)`.
    fn cmp(other: SimpleSpan): SpanOrder {
        if (_.context < other.context) return .Less;
        if (_.context > other.context) return .Greater;
        if (_.start < other.start) return .Less;
        if (_.start > other.start) return .Greater;
        if (_.end < other.end) return .Less;
        if (_.end > other.end) return .Greater;
        return .Equal;
    }

    /// Hash value for storing spans in hash tables.
    fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        h = (h ^ u64(_.context)) *% 1099511628211;
        h = (h ^ u64(_.start)) *% 1099511628211;
        h = (h ^ u64(_.end)) *% 1099511628211;
        return h;
    }

    /// Format span as `"start..end"` (or `"ctx:start..end"` if context != 0) into `buf`.
    fn formatInto(buf: []u8): []const u8 {
        if (_.context != 0) {
            return std.fmt.bufPrint(buf, "{d}:{d}..{d}", .{ _.context, _.start, _.end }) catch buf[0..0];
        }
        return std.fmt.bufPrint(buf, "{d}..{d}", .{ _.start, _.end }) catch buf[0..0];
    }
}

/// Convenience constructor for `SimpleSpan.new(start, end)`.
pub fn simpleSpan(start: usize, end: usize): SimpleSpan {
    return SimpleSpan.new(start, end);
}

/// Convenience constructor for `SimpleSpan.init(context, start, end)`.
pub fn simpleSpanWithCtx(context: usize, start: usize, end: usize): SimpleSpan {
    return SimpleSpan.init(context, start, end);
}

/// Abstract span trait contract mirroring `chumsky::span::Span`.
pub trait Span {
    fn getStart(): usize;
    fn getEnd(): usize;
    fn getContext(): usize;
}

/// A half-open offset range `[start, end)` without context (mirrors `Range<usize>` as `Span`).
pub struct SpanRange {
    start: usize = 0,
    end: usize = 0,

    static fn init(start: usize, end: usize): SpanRange {
        return SpanRange{ start: start, end: end };
    }

    fn toSimpleSpan(): SimpleSpan {
        return SimpleSpan.new(_.start, _.end);
    }

    fn len(): usize {
        return if (_.end >= _.start) _.end - _.start else 0;
    }

    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    fn contains(offset: usize): bool {
        return offset >= _.start && offset < _.end;
    }

    fn eq(other: SpanRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// A value paired with its source span (mirrors `chumsky::span::Spanned<T, SimpleSpan>`).
pub struct Spanned<T> {
    inner: T,
    span: SimpleSpan,

    static fn init(inner: T, span: SimpleSpan): Spanned<T> {
        return Spanned<T>{
            inner: inner,
            span: span,
        };
    }

    fn intoInner(): T {
        return _.inner;
    }

    fn getSpan(): SimpleSpan {
        return _.span;
    }

    fn withSpan(new_span: SimpleSpan): Spanned<T> {
        return Spanned<T>{
            inner: _.inner,
            span: new_span,
        };
    }
}

/// Wrap a value with a `SimpleSpan` (mirrors `SpanWrap::with_span`).
pub fn withSpan(comptime T: type, value: T, span: SimpleSpan): Spanned(T) {
    return Spanned(T).init(value, span);
}

/// A string slice paired with a `SimpleSpan`.
pub struct SpannedStr {
    text: string = "",
    span: SimpleSpan = SimpleSpan{},

    static fn init(text: string, span: SimpleSpan): SpannedStr {
        return SpannedStr{ text: text, span: span };
    }

    fn len(): usize {
        return _.text.len;
    }

    fn isEmpty(): bool {
        return _.text.len == 0;
    }

    fn eq(other: SpannedStr): bool {
        return _.span.eq(other.span) && std.mem.eql(u8, _.text, other.text);
    }
}

/// 1-based line and column coordinates in a UTF-8 source buffer.
pub struct LineCol {
    line: usize = 1,
    col: usize = 1,
    byte_offset: usize = 0,

    static fn init(line: usize, col: usize, byte_offset: usize): LineCol {
        return LineCol{
            line: line,
            col: col,
            byte_offset: byte_offset,
        };
    }

    fn eq(other: LineCol): bool {
        return _.line == other.line && _.col == other.col && _.byte_offset == other.byte_offset;
    }

    fn formatInto(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}:{d}", .{ _.line, _.col }) catch buf[0..0];
    }
}

/// Span start and end expressed as line/column pairs.
pub struct LineColSpan {
    start: LineCol = LineCol{},
    end: LineCol = LineCol{},

    static fn init(start: LineCol, end: LineCol): LineColSpan {
        return LineColSpan{ start: start, end: end };
    }

    fn isSingleLine(): bool {
        return _.start.line == _.end.line;
    }

    fn lineCount(): usize {
        if (_.end.line >= _.start.line) {
            return _.end.line - _.start.line + 1;
        }
        return 1;
    }
}

/// Precomputed line-start table for O(log N) byte-offset to line/column lookup.
pub struct SourceMap {
    source: string,
    line_starts: std.ArrayListUnmanaged(usize) = .empty,
    name: string = "<input>",

    static fn init(alloc: std.mem.Allocator, source: string): SourceMap! {
        let map = SourceMap{
            source: source,
            line_starts: .empty,
            name: "<input>",
        };
        try map.line_starts.append(alloc, 0);
        let i: usize = 0;
        while (i < source.len) : (i += 1) {
            if (source[i] == '\n') {
                try map.line_starts.append(alloc, i + 1);
            }
        }
        return map;
    }

    static fn initNamed(alloc: std.mem.Allocator, name: string, source: string): SourceMap! {
        let map = try SourceMap.init(alloc, source);
        map.name = name;
        return map;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.line_starts.deinit(alloc);
    }

    /// Return the total number of lines in the source.
    fn lineCount(): usize {
        return _.line_starts.items.len;
    }

    /// Convert a byte offset into a 1-based `LineCol` using binary search.
    fn lineCol(offset: usize): LineCol {
        const clamped = if (offset <= _.source.len) offset else _.source.len;
        const starts = _.line_starts.items;
        if (starts.len == 0) {
            return LineCol.init(1, 1, clamped);
        }
        let lo: usize = 0;
        let hi: usize = starts.len;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (starts[mid] <= clamped) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        const line_start = starts[lo];
        const col = (clamped - line_start) + 1;
        return LineCol.init(lo + 1, col, clamped);
    }

    /// Convert a `SimpleSpan` into a `LineColSpan`.
    fn spanToLineCol(span: SimpleSpan): LineColSpan {
        return LineColSpan.init(_.lineCol(span.start), _.lineCol(span.end));
    }

    /// Return the text of 1-based `line_num` (without trailing `\r\n` or `\n`).
    fn lineText(line_num: usize): string? {
        if (line_num == 0 || line_num > _.line_starts.items.len) return null;
        const idx = line_num - 1;
        const start = _.line_starts.items[idx];
        let end: usize = if (idx + 1 < _.line_starts.items.len) _.line_starts.items[idx + 1] else _.source.len;
        if (end > start && _.source[end - 1] == '\n') {
            end -= 1;
        }
        if (end > start && _.source[end - 1] == '\r') {
            end -= 1;
        }
        return _.source[start..end];
    }

    /// Return the byte span of 1-based `line_num`.
    fn lineSpan(line_num: usize): SimpleSpan? {
        if (line_num == 0 || line_num > _.line_starts.items.len) return null;
        const idx = line_num - 1;
        const start = _.line_starts.items[idx];
        const end = if (idx + 1 < _.line_starts.items.len) _.line_starts.items[idx + 1] else _.source.len;
        return SimpleSpan.new(start, end);
    }

    /// Extract the slice covered by `span`.
    fn slice(span: SimpleSpan): string {
        return span.sliceOf(_.source);
    }

    /// Format a diagnostic snippet pointing at `span` with a caret underline.
    fn formatSnippet(alloc: std.mem.Allocator, span: SimpleSpan, message: string): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        const lc = _.spanToLineCol(span);
        try out.print(alloc, "{s}:{d}:{d}: {s}\n", .{ _.name, lc.start.line, lc.start.col, message });
        if (line := _.lineText(lc.start.line)) {
            try out.print(alloc, " {d} | {s}\n", .{ lc.start.line, line });
            try out.appendSlice(alloc, "   | ");
            let c: usize = 1;
            while (c < lc.start.col) : (c += 1) {
                try out.append(alloc, ' ');
            }
            const width = if (lc.isSingleLine() && lc.end.col > lc.start.col) lc.end.col - lc.start.col else 1;
            let w: usize = 0;
            while (w < width) : (w += 1) {
                try out.append(alloc, '^');
            }
            try out.append(alloc, '\n');
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Multi-file span context registry mapping `context` IDs to `SourceMap` entries.
pub struct SpanContextRegistry {
    sources: std.ArrayListUnmanaged(SourceMap) = .empty,

    static fn init(): SpanContextRegistry {
        return SpanContextRegistry{ sources: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.sources.items.len) : (i += 1) {
            _.sources.items[i].deinit(alloc);
        }
        _.sources.deinit(alloc);
    }

    /// Register a new named source buffer and return its context ID.
    fn addSource(*_, alloc: std.mem.Allocator, name: string, source: string): usize! {
        const id = _.sources.items.len;
        const sm = try SourceMap.initNamed(alloc, name, source);
        try _.sources.append(alloc, sm);
        return id;
    }

    /// Look up the `SourceMap` for a context ID.
    fn get(ctx_id: usize): SourceMap? {
        if (ctx_id >= _.sources.items.len) return null;
        return _.sources.items[ctx_id];
    }

    /// Resolve a `SimpleSpan` into its source text slice, if registered.
    fn resolveSlice(span: SimpleSpan): string? {
        if (span.context >= _.sources.items.len) return null;
        return _.sources.items[span.context].slice(span);
    }

    /// Return the total number of registered sources.
    fn count(): usize {
        return _.sources.items.len;
    }
}
