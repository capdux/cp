// Source: crates.io/nom_locate@5.0.0 (https://github.com/fflorent/nom_locate, MIT) | Upstream LOC: 770 -> CP LOC: 722 (93.8%)
// nom_locate — A special input span type to locate tokens with byte offset, line number,
// byte/UTF-8 column calculation, line-beginning recovery, and arbitrary extra user metadata.
//
// Reuses CP ecosystem packages `memchr` (forward/reverse byte search, substring search,
// newline counting) and `bytecount` (SIMD UTF-8 character counting).
//
// Usage overview:
//   const input = newSpan("Lorem ipsum \n foobar");
//   const before = takeUntil(void, input, "foo").?;
//   const pos = position(void, before.remaining);
//   // pos.taken.locationOffset() == 14
//   // pos.taken.locationLine() == 2
//   // pos.taken.getColumn() == 2

const std = @import("std");
import { memchr, memrchr, countByte, find } from "../../memchr/src/index.cp";
import { numChars } from "../../bytecount/src/index.cp";

/// Result of comparing a span prefix against a target byte sequence (`nom::CompareResult`).
pub const CompareResult = enum {
    /// The prefix matched completely.
    ok,
    /// The input is shorter than the target, but matches up to its end.
    incomplete,
    /// A byte mismatch occurred.
    err,
};

/// Number of additional bytes needed when an input slice is too short (`nom::Needed`).
pub const Needed = union(enum) {
    /// An unknown number of additional bytes is needed.
    unknown,
    /// At least `size` additional bytes are needed.
    size: usize,
};

/// Result of `sliceIndex`, returning either the byte offset or how many more bytes are needed.
pub const SliceIndexResult = union(enum) {
    ok: usize,
    needed: Needed,
};

/// Snapshot of a resolved source location (0-based offset, 1-based line, 1-based columns).
pub struct Location {
    /// 0-based byte offset from the start of the input.
    offset: usize,
    /// 1-based line number.
    line: u32,
    /// 1-based ASCII byte column.
    column: usize,
    /// 1-based UTF-8 Unicode scalar column.
    utf8_column: usize,

    /// Exact equality comparison between two locations.
    pub fn eql(other: Location): bool {
        return _.offset == other.offset &&
            _.line == other.line &&
            _.column == other.column &&
            _.utf8_column == other.utf8_column;
    }
}

/// Byte column (1-based) and the slice of bytes on the current line preceding the span.
pub struct ColumnInfo {
    /// 1-based byte column within the current line.
    column: usize,
    /// Bytes from the start of the current line up to the start of the span.
    bytes_before: []const u8,
}

/// Element iterator over bytes of a `LocatedSpan`.
pub struct ElementIter {
    data: []const u8,
    index: usize,

    /// Creates a new byte iterator over `data`.
    pub static fn init(data: []const u8): ElementIter {
        return ElementIter { data: data, index: 0 };
    }

    /// Returns the next byte, or `null` at the end of the span.
    pub fn next(*_): u8? {
        if (_.index >= _.data.len) return null;
        const b = _.data[_.index];
        _.index += 1;
        return b;
    }

    /// Peeks at the next byte without advancing the iterator.
    pub fn peek(): u8? {
        if (_.index >= _.data.len) return null;
        return _.data[_.index];
    }

    /// Returns the number of remaining bytes.
    pub fn remaining(): usize {
        return _.data.len - _.index;
    }

    /// Resets the iterator back to the start of the slice.
    pub fn reset(*_) {
        _.index = 0;
    }
}

/// Indexed byte pair yielded by `IndexIter`.
pub struct IndexedByte {
    /// 0-based byte index within the current fragment.
    index: usize,
    /// Byte value at `index`.
    byte: u8,
}

/// Iterator over `(index, byte)` pairs of a `LocatedSpan`.
pub struct IndexIter {
    data: []const u8,
    index: usize,

    /// Creates a new indexed byte iterator over `data`.
    pub static fn init(data: []const u8): IndexIter {
        return IndexIter { data: data, index: 0 };
    }

    /// Returns the next `(index, byte)` pair, or `null` at the end.
    pub fn next(*_): IndexedByte? {
        if (_.index >= _.data.len) return null;
        const idx = _.index;
        const b = _.data[idx];
        _.index += 1;
        return IndexedByte { index: idx, byte: b };
    }

    /// Returns the number of remaining indexed elements.
    pub fn remaining(): usize {
        return _.data.len - _.index;
    }
}

/// Accumulator corresponding to `nom::ExtendInto` for collecting span fragments into a byte buffer.
pub struct SpanBuilder {
    allocator: std.mem.Allocator,
    buffer: std.ArrayList(u8),

    /// Creates an empty `SpanBuilder` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): SpanBuilder {
        return SpanBuilder {
            allocator: allocator,
            buffer: .empty,
        };
    }

    /// Releases the memory owned by this builder.
    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    /// Appends `bytes` into the builder.
    pub fn appendBytes(*_, bytes: []const u8): !void {
        try _.buffer.appendSlice(_.allocator, bytes);
    }

    /// Returns the accumulated bytes as a read-only slice.
    pub fn slice(): []const u8 {
        return _.buffer.items;
    }

    /// Returns the number of accumulated bytes.
    pub fn len(): usize {
        return _.buffer.items.len;
    }

    /// Clears all accumulated bytes while retaining capacity.
    pub fn clear(*_) {
        _.buffer.clearRetainingCapacity();
    }
}

/// Pair of spans produced by splitting an input span at a byte boundary.
pub fn SplitResult(comptime X: type): type {
    return struct {
        /// The remaining unconsumed suffix span.
        remaining: LocatedSpan(X),
        /// The consumed prefix span.
        taken: LocatedSpan(X),
    };
}

/// Counts UTF-8 Unicode scalar values in `bytes` using a simple scalar loop.
/// Useful for short lines where SIMD setup overhead is unnecessary.
pub fn naiveNumChars(bytes: []const u8): usize {
    let count: usize = 0;
    for (b of bytes) {
        if ((b & 0xC0) != 0x80) {
            count += 1;
        }
    }
    return count;
}

/// Case-insensitive ASCII byte equality helper.
fn asciiEqIgnoreCase(a: u8, b: u8): bool {
    const la = if (a >= 'A' && a <= 'Z') a + 32 else a;
    const lb = if (b >= 'A' && b <= 'Z') b + 32 else b;
    return la == lb;
}

/// A `LocatedSpan` wraps a byte/string fragment with location metadata:
///   - `offset`: 0-based byte offset from the beginning of the original input.
///   - `line`:   1-based line number within the original input.
///   - `fragment`: current slice of the input being parsed.
///   - `extra`:  arbitrary user-provided metadata (e.g., filename), ignored by `eql`/`hash`.
///
/// The `LocatedSpan` structure can be used as an input for nom-style parsers, supporting
/// offset/line tracking, ASCII and UTF-8 column queries, line-beginning recovery, slicing,
/// prefix comparison, token/substring search, and numeric parsing.
pub fn LocatedSpan(comptime X: type): type {
    return struct {
        const Self = @This();

        /// 0-based byte offset relative to the start of the original input.
        offset: usize,

        /// 1-based line number relative to the start of the original input.
        line: u32,

        /// Current spanned slice of the input.
        fragment: []const u8,

        /// Arbitrary extra user metadata (not compared in `eql` or hashed in `hash`).
        extra: X,

        /// Creates a span at offset 0, line 1 with default empty extra data (when `X == void`).
        ///
        /// `offset` starts at 0, `line` starts at 1, and `column` starts at 1.
        pub static fn init(program: []const u8): Self {
            if (X != void) {
                @compileError("LocatedSpan(X).init requires X == void; use newExtra for non-void extra");
            }
            return Self {
                offset: 0,
                line: 1,
                fragment: program,
                extra: @as(void, undefined),
            };
        }

        /// Creates a span at offset 0, line 1 with the given `extra` metadata.
        ///
        /// `offset` starts at 0, `line` starts at 1, and `column` starts at 1.
        pub static fn newExtra(program: []const u8, extra_val: X): Self {
            return Self {
                offset: 0,
                line: 1,
                fragment: program,
                extra: extra_val,
            };
        }

        /// Creates a span with explicit raw `offset` and `line`.
        ///
        /// Caller must guarantee that `fragment.ptr - offset` points to a valid start of the
        /// original input buffer; otherwise column and line-beginning queries are invalid.
        pub static fn newFromRawOffset(
            offset_val: usize,
            line_val: u32,
            frag: []const u8,
            extra_val: X,
        ): Self {
            return Self {
                offset: offset_val,
                line: line_val,
                fragment: frag,
                extra: extra_val,
            };
        }

        /// Returns the 0-based byte offset relative to the original input start.
        pub fn locationOffset(): usize {
            return _.offset;
        }

        /// Returns the 1-based line number relative to the original input start.
        pub fn locationLine(): u32 {
            return _.line;
        }

        /// Returns the underlying spanned byte slice.
        pub fn fragmentSlice(): []const u8 {
            return _.fragment;
        }

        /// Returns the underlying spanned bytes (alias for `fragmentSlice`).
        pub fn asBytes(): []const u8 {
            return _.fragment;
        }

        /// Consumes the span and returns its underlying fragment slice.
        pub fn intoFragment(): []const u8 {
            return _.fragment;
        }

        /// Returns a full `Location` snapshot (offset, line, ASCII column, UTF-8 column).
        pub fn location(): Location {
            const info = _.getColumnsAndBytesBefore();
            return Location {
                offset: _.offset,
                line: _.line,
                column: info.column,
                utf8_column: numChars(info.bytes_before) + 1,
            };
        }

        /// Transforms `extra` into another type `U` using `f`, preserving offset, line, and fragment.
        pub fn mapExtra(comptime U: type, f: fn (X) U): LocatedSpan(U) {
            const Target = LocatedSpan(U);
            return Target {
                offset: _.offset,
                line: _.line,
                fragment: _.fragment,
                extra: f(_.extra),
            };
        }

        /// Replaces `extra` with `new_extra` of type `U`, preserving offset, line, and fragment.
        pub fn withExtra(comptime U: type, new_extra: U): LocatedSpan(U) {
            const Target = LocatedSpan(U);
            return Target {
                offset: _.offset,
                line: _.line,
                fragment: _.fragment,
                extra: new_extra,
            };
        }

        /// Reconstructs the original input slice from the beginning of the input through the end
        /// of `_.fragment` by stepping backwards by `_.offset` bytes.
        ///
        /// Any bytes truncated after `_.fragment` cannot be recovered.
        fn getUnoffsettedSlice(): []const u8 {
            if (_.offset == 0) {
                return _.fragment;
            }
            const max_isize: usize = @intCast(std.math.maxInt(isize));
            std.debug.assert(_.offset <= max_isize);
            const orig_ptr: [*]const u8 = _.fragment.ptr - _.offset;
            return orig_ptr[0 .. _.offset + _.fragment.len];
        }

        /// Computes the 1-based byte column and the slice of bytes on the current line before
        /// this span.
        fn getColumnsAndBytesBefore(): ColumnInfo {
            const unoffsetted = _.getUnoffsettedSlice();
            const before_self = unoffsetted[0.._.offset];

            let col: usize = _.offset + 1;
            if (pos := memrchr('\n', before_self)) {
                col = _.offset - pos;
            }

            const line_start = _.offset - (col - 1);
            return ColumnInfo {
                column: col,
                bytes_before: before_self[line_start..],
            };
        }

        /// Returns the full line containing this `LocatedSpan` (excluding any trailing `'\n'`).
        ///
        /// The `getColumn` and `getUtf8Column` methods return indexes corresponding to this line.
        /// Note that if this span was truncated before the end of the original line, the returned
        /// slice will not include bytes after the end of `_.fragment`.
        pub fn getLineBeginning(): []const u8 {
            const column0 = _.getColumn() - 1;
            const unoffsetted = _.getUnoffsettedSlice();
            const the_line = unoffsetted[_.offset - column0 ..];
            if (pos := memchr('\n', the_line[column0..])) {
                return the_line[0 .. column0 + pos];
            }
            return the_line;
        }

        /// Returns the 1-based column index assuming 1 byte = 1 column (ASCII).
        pub fn getColumn(): usize {
            return _.getColumnsAndBytesBefore().column;
        }

        /// Returns the 1-based UTF-8 column index (counting Unicode scalar values via SIMD `bytecount`).
        pub fn getUtf8Column(): usize {
            const before_self = _.getColumnsAndBytesBefore().bytes_before;
            return numChars(before_self) + 1;
        }

        /// Returns the 1-based UTF-8 column index using a simple scalar loop (fast for short lines).
        pub fn naiveGetUtf8Column(): usize {
            const before_self = _.getColumnsAndBytesBefore().bytes_before;
            return naiveNumChars(before_self) + 1;
        }

        /// Equality comparison matching upstream `PartialEq`: compares `line`, `offset`, and
        /// `fragment`, intentionally ignoring `extra`.
        pub fn eql(other: Self): bool {
            return _.line == other.line &&
                _.offset == other.offset &&
                std.mem.eql(u8, _.fragment, other.fragment);
        }

        /// Hashes `offset`, `line`, and `fragment` into any Zig hasher (ignoring `extra`).
        pub fn hash(hasher: anytype) {
            std.hash.autoHash(hasher, _.offset);
            std.hash.autoHash(hasher, _.line);
            hasher.update(_.fragment);
        }

        /// Returns the byte length of the remaining fragment (`nom::Input::input_len`).
        pub fn inputLen(): usize {
            return _.fragment.len;
        }

        /// Returns true if the remaining fragment is empty.
        pub fn isEmpty(): bool {
            return _.fragment.len == 0;
        }

        /// Returns the byte distance from this span to `second` (`nom::Offset::offset`).
        pub fn offsetTo(second: Self): usize {
            return second.offset - _.offset;
        }

        /// Internal helper advancing offset and line count by `consumed_len` bytes.
        fn sliceBy(consumed_len: usize, next_fragment: []const u8): Self {
            if (consumed_len == 0) {
                return Self {
                    line: _.line,
                    offset: _.offset,
                    fragment: next_fragment,
                    extra: _.extra,
                };
            }

            const consumed = _.fragment[0..consumed_len];
            const next_offset = _.offset + consumed_len;
            const number_of_lines: u32 = @intCast(countByte('\n', consumed));
            const next_line = _.line + number_of_lines;

            return Self {
                line: next_line,
                offset: next_offset,
                fragment: next_fragment,
                extra: _.extra,
            };
        }

        /// Returns a prefix span of length `index`, keeping the same `offset` and `line`.
        pub fn take(index: usize): Self {
            std.debug.assert(index <= _.fragment.len);
            return _.sliceBy(0, _.fragment[0..index]);
        }

        /// Returns a suffix span starting at `index`, advancing `offset` and `line`.
        pub fn takeFrom(index: usize): Self {
            std.debug.assert(index <= _.fragment.len);
            return _.sliceBy(index, _.fragment[index..]);
        }

        /// Splits the span at `index` into `(remaining, taken)` matching `nom::Input::take_split`.
        pub fn takeSplit(index: usize): SplitResult(X) {
            const Split = SplitResult(X);
            return Split {
                remaining: _.takeFrom(index),
                taken: _.take(index),
            };
        }

        /// Slices the span to `[start..end]`, updating offset and line by `start`.
        pub fn sliceRange(start: usize, end: usize): Self {
            std.debug.assert(start <= end && end <= _.fragment.len);
            return _.sliceBy(start, _.fragment[start..end]);
        }

        /// Slices the span from `start` to the end (`nom::Slice<RangeFrom>`).
        pub fn sliceFrom(start: usize): Self {
            return _.takeFrom(start);
        }

        /// Slices the span from 0 to `end` (`nom::Slice<RangeTo>`).
        pub fn sliceTo(end: usize): Self {
            return _.take(end);
        }

        /// Returns an identical span (`nom::Slice<RangeFull>`).
        pub fn sliceFull(): Self {
            return Self {
                offset: _.offset,
                line: _.line,
                fragment: _.fragment,
                extra: _.extra,
            };
        }

        /// Returns the byte index for `count` elements, or `Needed.size` if insufficient bytes.
        pub fn sliceIndex(count: usize): SliceIndexResult {
            if (_.fragment.len >= count) {
                return .{ .ok = count };
            }
            return .{ .needed = .{ .size = count - _.fragment.len } };
        }

        /// Finds the index of the first byte matching `predicate`, or `null` if none match.
        pub fn position(predicate: fn (u8) bool): usize? {
            for (i of 0.._.fragment.len) {
                if (predicate(_.fragment[i])) {
                    return i;
                }
            }
            return null;
        }

        /// Splits the span at the first byte matching `predicate` (or returns `null` if none match).
        pub fn splitAtPosition(predicate: fn (u8) bool): SplitResult(X)? {
            const idx = _.position(predicate) orelse return null;
            return _.takeSplit(idx);
        }

        /// Splits the span at the first byte matching `predicate`, requiring at least 1 byte taken.
        pub fn splitAtPosition1(predicate: fn (u8) bool): SplitResult(X)? {
            const idx = _.position(predicate) orelse return null;
            if (idx == 0) return null;
            return _.takeSplit(idx);
        }

        /// Splits the span at the first byte matching `predicate`, or takes all bytes if none match.
        pub fn splitAtPositionComplete(predicate: fn (u8) bool): SplitResult(X) {
            const idx = _.position(predicate) orelse _.fragment.len;
            return _.takeSplit(idx);
        }

        /// Returns a byte iterator over the fragment.
        pub fn iterElements(): ElementIter {
            return ElementIter.init(_.fragment);
        }

        /// Returns an indexed `(index, byte)` iterator over the fragment.
        pub fn iterIndices(): IndexIter {
            return IndexIter.init(_.fragment);
        }

        /// Compares the start of this span with `target` (exact byte comparison).
        pub fn compare(target: []const u8): CompareResult {
            const min_len = @min(_.fragment.len, target.len);
            for (i of 0..min_len) {
                if (_.fragment[i] != target[i]) {
                    return .err;
                }
            }
            if (_.fragment.len < target.len) {
                return .incomplete;
            }
            return .ok;
        }

        /// Compares the start of this span with `target` using ASCII case-insensitive matching.
        pub fn compareNoCase(target: []const u8): CompareResult {
            const min_len = @min(_.fragment.len, target.len);
            for (i of 0..min_len) {
                if (!asciiEqIgnoreCase(_.fragment[i], target[i])) {
                    return .err;
                }
            }
            if (_.fragment.len < target.len) {
                return .incomplete;
            }
            return .ok;
        }

        /// Returns true if the fragment starts with `prefix`.
        pub fn startsWith(prefix: []const u8): bool {
            return _.compare(prefix) == .ok;
        }

        /// Returns true if the fragment ends with `suffix`.
        pub fn endsWith(suffix: []const u8): bool {
            return std.mem.endsWith(u8, _.fragment, suffix);
        }

        /// Returns true if `token` appears anywhere in the fragment (`nom::FindToken`).
        pub fn findToken(token: u8): bool {
            return memchr(token, _.fragment) != null;
        }

        /// Returns the byte index of the first occurrence of `substr` in the fragment (`nom::FindSubstring`).
        pub fn findSubstring(substr: []const u8): usize? {
            return find(_.fragment, substr);
        }

        /// Parses the entire fragment as an integer of type `I` in base `base` (`nom::ParseTo`).
        pub fn parseToInt(comptime I: type, base: u8): I? {
            return std.fmt.parseInt(I, _.fragment, base) catch null;
        }

        /// Parses the entire fragment as a floating-point number of type `F` (`nom::ParseTo`).
        pub fn parseToFloat(comptime F: type): F? {
            return std.fmt.parseFloat(F, _.fragment) catch null;
        }

        /// Appends this span's fragment bytes into `acc` (`nom::ExtendInto`).
        pub fn extendInto(acc: *SpanBuilder): !void {
            try acc.appendBytes(_.fragment);
        }

        /// Formats the span by writing its fragment bytes (matching `Display` impl).
        pub fn format(writer: anytype): !void {
            try writer.writeAll(_.fragment);
        }

        /// Writes a hex dump of the fragment bytes to `writer` (matching `HexDisplay` impl).
        pub fn formatHex(writer: anytype, chunk_size: usize): !void {
            const step = if (chunk_size == 0) 16 else chunk_size;
            let offset: usize = 0;
            while (offset < _.fragment.len) {
                const end = @min(offset + step, _.fragment.len);
                const chunk = _.fragment[offset..end];
                try writer.print("{x:0>8}\t", .{ offset });
                for (b of chunk) {
                    try writer.print("{x:0>2} ", .{ b });
                }
                try writer.writeByte('\n');
                offset = end;
            }
        }
    };
}

/// Default `LocatedSpan` with no extra metadata (`X = void`).
pub const Span = LocatedSpan(void);

/// Convenience constructor for `LocatedSpan(void)` at offset 0, line 1.
pub fn newSpan(program: []const u8): Span {
    return Span.init(program);
}

/// Captures the current position of `s` without consuming any bytes (1:1 with `nom_locate::position`).
/// Returns `remaining = s` and `taken = s.take(0)`.
pub fn position(comptime X: type, s: LocatedSpan(X)): SplitResult(X) {
    return s.takeSplit(0);
}

/// Matches an exact `tag_str` prefix on `s`, returning `(remaining, matched)` or `null`.
pub fn tag(comptime X: type, s: LocatedSpan(X), tag_str: []const u8): SplitResult(X)? {
    if (s.compare(tag_str) != .ok) return null;
    return s.takeSplit(tag_str.len);
}

/// Matches an ASCII case-insensitive `tag_str` prefix on `s`, returning `(remaining, matched)` or `null`.
pub fn tagNoCase(comptime X: type, s: LocatedSpan(X), tag_str: []const u8): SplitResult(X)? {
    if (s.compareNoCase(tag_str) != .ok) return null;
    return s.takeSplit(tag_str.len);
}

/// Consumes bytes up to (but not including) the first occurrence of `needle`, or returns `null`.
pub fn takeUntil(comptime X: type, s: LocatedSpan(X), needle: []const u8): SplitResult(X)? {
    const idx = s.findSubstring(needle) orelse return null;
    return s.takeSplit(idx);
}

/// Consumes exactly `count` bytes from `s`, or returns `null` if fewer than `count` bytes remain.
pub fn take(comptime X: type, s: LocatedSpan(X), count: usize): SplitResult(X)? {
    if (s.inputLen() < count) return null;
    return s.takeSplit(count);
}

/// Consumes leading bytes matching `predicate`.
pub fn takeWhile(comptime X: type, s: LocatedSpan(X), predicate: fn (u8) bool): SplitResult(X) {
    let idx: usize = 0;
    const bytes = s.asBytes();
    while (idx < bytes.len && predicate(bytes[idx])) {
        idx += 1;
    }
    return s.takeSplit(idx);
}

/// Consumes one or more leading bytes matching `predicate`, or returns `null` if zero match.
pub fn takeWhile1(comptime X: type, s: LocatedSpan(X), predicate: fn (u8) bool): SplitResult(X)? {
    const res = takeWhile(X, s, predicate);
    if (res.taken.isEmpty()) return null;
    return res;
}

/// Consumes between `m` and `n` (inclusive) leading bytes matching `predicate`, or returns `null`.
pub fn takeWhileMN(
    comptime X: type,
    s: LocatedSpan(X),
    m: usize,
    n: usize,
    predicate: fn (u8) bool,
): SplitResult(X)? {
    let idx: usize = 0;
    const bytes = s.asBytes();
    const limit = @min(n, bytes.len);
    while (idx < limit && predicate(bytes[idx])) {
        idx += 1;
    }
    if (idx < m) return null;
    return s.takeSplit(idx);
}

/// Consumes leading bytes until `predicate` returns true (or end of input).
pub fn takeTill(comptime X: type, s: LocatedSpan(X), predicate: fn (u8) bool): SplitResult(X) {
    const idx = s.position(predicate) orelse s.inputLen();
    return s.takeSplit(idx);
}

/// Consumes all remaining bytes of `s`.
pub fn rest(comptime X: type, s: LocatedSpan(X)): SplitResult(X) {
    return s.takeSplit(s.inputLen());
}

/// Recognizes the span consumed by advancing from `start` to `end` (inclusive of location metadata).
pub fn recognize(comptime X: type, start: LocatedSpan(X), end: LocatedSpan(X)): LocatedSpan(X) {
    const consumed = start.offsetTo(end);
    return start.take(consumed);
}
