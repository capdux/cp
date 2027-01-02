import { ManagedVec } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/attributed_text/src/lib.rs, error.rs, text_range.rs, text_storage.rs, attributed_text.rs, attribute_segments.rs
// Copyright 2025-2026 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// 1:1 CP port of `vendor/parley/attributed_text/src/{lib,error,text_range,text_storage,attributed_text,attribute_segments}.rs`.
//
/// Attributed Text for Parley: UTF-8 text storage, validated [`TextRange`],
/// rich boundary diagnostics ([`AttributedTextError`]), sweep-line attribute
/// segmentation ([`AttributeSegmentsWorkspace`] / [`AttributeSegments`]),
/// non-overlapping attribute tracks ([`AttributeTrack`]), and editable
/// [`AttributedText`] / [`MultiTrackAttributedText`].
///
/// # Design Overview
///
/// - [`TextRange`] validates half-open UTF-8 byte ranges `[start, end)` once against
///   contiguous or chunked text storage so downstream layout and styling APIs remain infallible.
/// - [`AttributedTextError`] preserves the offending range, text length, and enclosing
///   UTF-8 codepoint span via [`AttributedBoundaryInfo`].
/// - [`AttributeSegmentsWorkspace`] retains sweep-line scratch buffers across runs,
///   emitting non-overlapping segments with active attribute spans sorted in application order.
///
/// # Features
///
/// - `std` (enabled by default): Provided for forward compatibility with upstream `attributed_text`.

const FEATURE_STD: bool = true;

@cfg(feature = "std")
const ATTRIBUTED_TEXT_STD_COMPAT_ENABLED: bool = true;

// ============================================================================
// 1. UTF-8 Boundary Utilities & Rich Error Types (error.rs)
// ============================================================================

/// The non-exhaustive category of an attributed text error.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub enum AttributedTextErrorKind: u8 {
    /// Provided range indices were out of bounds relative to the text length.
    InvalidBounds = 0,
    /// The provided range had `start > end`.
    InvalidRange = 1,
    /// Either `start` or `end` was not aligned to a UTF-8 character boundary.
    NotOnCharBoundary = 2,
}

/// Identifies which endpoint of a range failed boundary validation.
///
/// This type is surfaced via [`AttributedBoundaryInfo`], which is attached to
/// [`AttributedTextError`] for boundary-related failures.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub enum AttributedTextEndpoint: u8 {
    /// The `start` endpoint of the range.
    Start = 0,
    /// The `end` endpoint of the range.
    End = 1,
}

/// Details about an offending index that was not on a UTF-8 character boundary.
///
/// Returned by [`AttributedTextError.boundary`] when the error kind is
/// [`AttributedTextErrorKind.NotOnCharBoundary`].
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub struct AttributedBoundaryInfo {
    /// Which endpoint (`start` or `end`) was invalid.
    pub which: AttributedTextEndpoint = AttributedTextEndpoint.Start,
    /// The offending byte index.
    pub index: usize = 0,
    /// The start byte index of the enclosing UTF-8 codepoint.
    pub char_start: usize = 0,
    /// The end byte index (exclusive) of the enclosing UTF-8 codepoint.
    pub char_end: usize = 0,
}

/// Byte span of a single UTF-8 codepoint.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub struct CharSpan {
    /// Inclusive start byte offset of the codepoint.
    pub start: usize = 0,
    /// Exclusive end byte offset of the codepoint.
    pub end: usize = 0,
}

/// Returns `true` if `index` lies on a UTF-8 character boundary in `bytes`.
///
/// Matches Rust's `str::is_char_boundary`: `0` and `bytes.len` are always boundaries;
/// any byte `b` that is NOT a UTF-8 continuation byte (`(b & 0xC0) != 0x80`) starts a scalar.
pub fn isUtf8CharBoundary(bytes: []const u8, index: usize): bool {
    if (index == 0 || index == bytes.len) return true;
    if (index > bytes.len) return false;
    return (bytes[index] & 0xC0) != 0x80;
}

/// Finds the enclosing UTF-8 codepoint span `(char_start, char_end)` for `index` in `bytes`.
pub fn enclosingCharSpan(bytes: []const u8, index: usize): CharSpan? {
    const len = bytes.len;
    if (index > len) return null;
    if (isUtf8CharBoundary(bytes, index)) {
        return CharSpan{ start: index, end: index };
    }

    // Previous boundary (max 3 bytes back)
    let s = index;
    let back: usize = 0;
    while (back < 4) : (back += 1) {
        if (s == 0) break;
        s -= 1;
        if (isUtf8CharBoundary(bytes, s)) break;
    }

    // Next boundary (max 3 bytes forward)
    let e = index;
    let fwd: usize = 0;
    while (fwd < 4) : (fwd += 1) {
        if (e >= len) break;
        e += 1;
        if (isUtf8CharBoundary(bytes, e)) break;
    }

    if (s <= e) {
        return CharSpan{ start: s, end: e };
    }
    return null;
}

/// Rich error type for attributed text operations.
///
/// Carries an [`AttributedTextErrorKind`] plus contextual information about the
/// attempted range and, when relevant, the enclosing UTF-8 character span at
/// the offending index.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct AttributedTextError {
    /// The non-exhaustive category describing this error.
    pub kind: AttributedTextErrorKind = AttributedTextErrorKind.InvalidBounds,
    /// The start byte index of the caller-provided range.
    pub start: usize = 0,
    /// The end byte index (exclusive) of the caller-provided range.
    pub end: usize = 0,
    /// The length in bytes of the underlying text at the time of failure.
    pub len: usize = 0,
    /// Extra detail for boundary-related errors, when available.
    pub boundary: AttributedBoundaryInfo? = null,

    /// Constructs an `InvalidBounds` error.
    pub static fn invalidBounds(start: usize, end: usize, len: usize): AttributedTextError {
        return AttributedTextError{
            kind: AttributedTextErrorKind.InvalidBounds,
            start: start,
            end: end,
            len: len,
            boundary: null,
        };
    }

    /// Constructs an `InvalidRange` (`start > end`) error.
    pub static fn invalidRange(start: usize, end: usize, len: usize): AttributedTextError {
        return AttributedTextError{
            kind: AttributedTextErrorKind.InvalidRange,
            start: start,
            end: end,
            len: len,
            boundary: null,
        };
    }

    /// Constructs a `NotOnCharBoundary` error with enclosing UTF-8 codepoint span details.
    pub static fn notOnCharBoundary(
        bytes: []const u8,
        start: usize,
        end: usize,
        len: usize,
        which: AttributedTextEndpoint,
        index: usize,
    ): AttributedTextError {
        let cs = index;
        let ce = index;
        if (span := enclosingCharSpan(bytes, index)) {
            cs = span.start;
            ce = span.end;
        }
        return AttributedTextError{
            kind: AttributedTextErrorKind.NotOnCharBoundary,
            start: start,
            end: end,
            len: len,
            boundary: AttributedBoundaryInfo{
                which: which,
                index: index,
                char_start: cs,
                char_end: ce,
            },
        };
    }

    /// Formats a human-readable diagnostic message into `buf`.
    pub fn formatMessage(buf: []u8): []const u8 {
        if (_.kind == AttributedTextErrorKind.InvalidBounds) {
            return std.fmt.bufPrint(buf, "range {d}..{d} out of bounds for len {d}", .{ _.start, _.end, _.len }) catch "invalid bounds";
        }
        if (_.kind == AttributedTextErrorKind.InvalidRange) {
            return std.fmt.bufPrint(buf, "invalid range {d}..{d}: start > end", .{ _.start, _.end }) catch "invalid range";
        }
        if (b := _.boundary) {
            const which_str: []const u8 = if (b.which == AttributedTextEndpoint.Start) "start" else "end";
            return std.fmt.bufPrint(
                buf,
                "range {d}..{d}: {s} index {d} not on UTF-8 boundary (char {d}..{d})",
                .{ _.start, _.end, which_str, b.index, b.char_start, b.char_end },
            ) catch "not on UTF-8 boundary";
        }
        return std.fmt.bufPrint(buf, "range {d}..{d} not on UTF-8 boundary", .{ _.start, _.end }) catch "not on UTF-8 boundary";
    }

    /// Returns the machine-readable category for this error (mirrors Rust `Error::kind`).
    pub fn errorKind(): AttributedTextErrorKind {
        return _.kind;
    }

    /// Returns the start byte index of the range provided by the caller (mirrors Rust `Error::start`).
    pub fn startIndex(): usize {
        return _.start;
    }

    /// Returns the end byte index of the range provided by the caller (mirrors Rust `Error::end`).
    pub fn endIndex(): usize {
        return _.end;
    }

    /// Returns the length in bytes of the underlying text at the time of failure (mirrors Rust `Error::len`).
    pub fn textLen(): usize {
        return _.len;
    }

    /// Returns extra details for boundary-related errors, if available (mirrors Rust `Error::boundary`).
    pub fn boundaryInfo(): AttributedBoundaryInfo? {
        return _.boundary;
    }

    /// Returns `true` if this error is [`AttributedTextErrorKind.InvalidBounds`].
    pub fn isInvalidBounds(): bool {
        return _.kind == AttributedTextErrorKind.InvalidBounds;
    }

    /// Returns `true` if this error is [`AttributedTextErrorKind.InvalidRange`].
    pub fn isInvalidRange(): bool {
        return _.kind == AttributedTextErrorKind.InvalidRange;
    }

    /// Returns `true` if this error is [`AttributedTextErrorKind.NotOnCharBoundary`].
    pub fn isNotOnCharBoundary(): bool {
        return _.kind == AttributedTextErrorKind.NotOnCharBoundary;
    }

    /// Returns a short static ASCII identifier for the error category.
    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .InvalidBounds => "InvalidBounds",
            .InvalidRange => "InvalidRange",
            .NotOnCharBoundary => "NotOnCharBoundary",
        };
    }

    /// Constructs a `NotOnCharBoundary` error from explicit enclosing character bounds
    /// (used by non-contiguous storage implementations such as [`ChunkedTextStorage`]).
    pub static fn notOnCharBoundaryExplicit(
        start: usize,
        end: usize,
        len: usize,
        which: AttributedTextEndpoint,
        index: usize,
        char_start: usize,
        char_end: usize,
    ): AttributedTextError {
        return AttributedTextError{
            kind: AttributedTextErrorKind.NotOnCharBoundary,
            start: start,
            end: end,
            len: len,
            boundary: AttributedBoundaryInfo{
                which: which,
                index: index,
                char_start: char_start,
                char_end: char_end,
            },
        };
    }
}

// ============================================================================
// 2. Validated TextRange (text_range.rs)
// ============================================================================

/// Result of splitting a [`TextRange`] at a byte boundary into `[left, right]`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct TextRangeSplit {
    /// Prefix range `[start, mid)`.
    pub left: TextRange = TextRange{},
    /// Suffix range `[mid, end)`.
    pub right: TextRange = TextRange{},
}

/// Result of validating a byte range against a UTF-8 text buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct TextRangeValidation {
    /// Present when validation succeeded.
    pub range: TextRange? = null,
    /// Present when validation failed.
    pub err: AttributedTextError? = null,

    /// Returns `true` if validation succeeded.
    pub fn isOk(): bool {
        return _.range != null;
    }

    /// Returns `true` if validation failed.
    pub fn isErr(): bool {
        return _.err != null;
    }
}

/// A validated byte range into a UTF-8 text buffer.
///
/// This is a convenience wrapper around a half-open byte range `[start, end)` that
/// carries invariants useful for attributed text APIs:
///
/// - `start <= end`
/// - `start` and `end` are within the text bounds
/// - `start` and `end` lie on UTF-8 codepoint boundaries
///
/// `TextRange` lets you validate once and then pass the range to APIs that can be
/// infallible with respect to range correctness.
@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default]
pub struct TextRange {
    /// The start byte offset (inclusive).
    pub start: usize = 0,
    /// The end byte offset (exclusive).
    pub end: usize = 0,

    /// Validates `start..end` against a UTF-8 byte slice and returns a [`TextRangeValidation`].
    pub static fn validate(text: []const u8, start: usize, end: usize): TextRangeValidation {
        const text_len = text.len;
        if (start > end) {
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.invalidRange(start, end, text_len),
            };
        }
        if (start > text_len || end > text_len) {
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.invalidBounds(start, end, text_len),
            };
        }
        if (!isUtf8CharBoundary(text, start)) {
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.notOnCharBoundary(
                    text,
                    start,
                    end,
                    text_len,
                    AttributedTextEndpoint.Start,
                    start,
                ),
            };
        }
        if (!isUtf8CharBoundary(text, end)) {
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.notOnCharBoundary(
                    text,
                    start,
                    end,
                    text_len,
                    AttributedTextEndpoint.End,
                    end,
                ),
            };
        }
        return TextRangeValidation{
            range: TextRange{ start: start, end: end },
            err: null,
        };
    }

    /// Creates a `TextRange` without validation.
    ///
    /// This is intended for internal callers that already maintain range invariants.
    pub static fn newUnchecked(start: usize, end: usize): TextRange {
        return TextRange{ start: start, end: end };
    }

    /// Returns the length of this range in bytes.
    pub fn len(): usize {
        return _.end - _.start;
    }

    /// Returns `true` if this range contains no bytes.
    pub fn isEmpty(): bool {
        return _.start == _.end;
    }

    /// Returns `true` if `index` is contained in this range.
    pub fn contains(index: usize): bool {
        return _.start <= index && index < _.end;
    }

    /// Returns `true` if this range and `other` overlap.
    pub fn overlaps(other: TextRange): bool {
        return _.start < other.end && _.end > other.start;
    }

    /// Returns the non-empty intersection of `self` and `other`, or `null` if disjoint.
    pub fn intersection(other: TextRange): TextRange? {
        const s = if (_.start > other.start) _.start else other.start;
        const e = if (_.end < other.end) _.end else other.end;
        if (s < e) {
            return TextRange{ start: s, end: e };
        }
        return null;
    }

    /// Returns the bounding union covering both `self` and `other`.
    pub fn unionWith(other: TextRange): TextRange {
        const s = if (_.start < other.start) _.start else other.start;
        const e = if (_.end > other.end) _.end else other.end;
        return TextRange{ start: s, end: e };
    }

    /// Shifts both endpoints forward by `delta` bytes (saturating on overflow).
    pub fn shiftForward(delta: usize): TextRange {
        return TextRange{
            start: _.start +| delta,
            end: _.end +| delta,
        };
    }

    /// Shifts both endpoints backward by `delta` bytes (saturating at 0).
    pub fn shiftBackward(delta: usize): TextRange {
        return TextRange{
            start: _.start -| delta,
            end: _.end -| delta,
        };
    }

    /// Shifts both endpoints by a signed `delta`, returning `null` if underflow occurs.
    pub fn shift(delta: isize): TextRange? {
        if (delta >= 0) {
            const d: usize = @intCast(delta);
            return TextRange{ start: _.start + d, end: _.end + d };
        }
        const neg: usize = @intCast(-delta);
        if (neg > _.start || neg > _.end) return null;
        return TextRange{ start: _.start - neg, end: _.end - neg };
    }

    /// Returns `true` if both ranges have identical endpoints.
    pub fn equals(other: TextRange): bool {
        return _.start == other.start && _.end == other.end;
    }

    /// Returns the inclusive start byte offset (mirrors Rust `TextRange::start`).
    pub fn startOffset(): usize {
        return _.start;
    }

    /// Returns the exclusive end byte offset (mirrors Rust `TextRange::end`).
    pub fn endOffset(): usize {
        return _.end;
    }

    /// Returns `true` if `other` is completely contained within this range (`self.start <= other.start && other.end <= self.end`).
    pub fn containsRange(other: TextRange): bool {
        return _.start <= other.start && other.end <= _.end;
    }

    /// Returns `true` if this range is directly adjacent to `other` without overlap.
    pub fn isAdjacentTo(other: TextRange): bool {
        return _.end == other.start || other.end == _.start;
    }

    /// Clamps both endpoints to `[0, max_len]` while preserving `start <= end`.
    pub fn clampTo(max_len: usize): TextRange {
        const s = if (_.start < max_len) _.start else max_len;
        const e = if (_.end < max_len) _.end else max_len;
        return TextRange{ start: s, end: if (e < s) s else e };
    }

    /// Splits this range at `mid` into a [`TextRangeSplit`] (`[start..mid, mid..end]`),
    /// or returns `null` if `mid` is outside `[start, end]`.
    pub fn splitAt(mid: usize): TextRangeSplit? {
        if (mid < _.start || mid > _.end) return null;
        return TextRangeSplit{
            left: TextRange{ start: _.start, end: mid },
            right: TextRange{ start: mid, end: _.end },
        };
    }

    /// Slices `text` by this range (clamped defensively to `text.len`).
    pub fn sliceBytes(text: []const u8): []const u8 {
        const s = if (_.start <= text.len) _.start else text.len;
        const e = if (_.end <= text.len) _.end else text.len;
        if (s >= e) return "";
        return text[s..e];
    }

    /// Returns an empty range positioned at `offset`.
    pub static fn emptyAt(offset: usize): TextRange {
        return TextRange{ start: offset, end: offset };
    }
}

// ============================================================================
// 3. TextChunk & ChunkedTextStorage (text_storage.rs)
// ============================================================================

/// A borrowed contiguous chunk of text from a text storage.
///
/// The [`TextRange`] is expressed in the storage's global byte coordinate space, while
/// `text` holds the borrowed UTF-8 bytes for just this chunk.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct TextChunk {
    /// This chunk's range in the storage's global byte coordinate space.
    pub range: TextRange = TextRange{},
    /// This chunk's borrowed UTF-8 text.
    pub text: []const u8 = "",

    /// Creates a text chunk for `range`.
    pub static fn init(range: TextRange, text: []const u8): TextChunk {
        return TextChunk{ range: range, text: text };
    }

    /// Returns this chunk's range in the storage's global byte coordinate space (mirrors Rust `TextChunk::range`).
    pub fn rangeValue(): TextRange {
        return _.range;
    }

    /// Returns this chunk's borrowed UTF-8 text slice (mirrors Rust `TextChunk::text`).
    pub fn textSlice(): []const u8 {
        return _.text;
    }

    /// Returns the byte length of this chunk.
    pub fn len(): usize {
        return _.text.len;
    }

    /// Returns `true` if this chunk contains no bytes.
    pub fn isEmpty(): bool {
        return _.text.len == 0;
    }

    /// Returns a sub-chunk restricted to `sub` (in global byte coordinates), or `null` if disjoint.
    pub fn subslice(sub: TextRange): TextChunk? {
        const inter = _.range.intersection(sub) orelse return null;
        const rel_start = inter.start - _.range.start;
        const rel_end = inter.end - _.range.start;
        if (rel_end > _.text.len) return null;
        return TextChunk{
            range: inter,
            text: _.text[rel_start..rel_end],
        };
    }
}

/// Iterator yielding a single contiguous [`TextChunk`] for a non-empty [`TextRange`].
@[Copy, Clone, Debug]
pub struct ContiguousChunkIter {
    range: TextRange = TextRange{},
    text: []const u8 = "",
    yielded: bool = false,

    /// Creates an iterator over `text[range.start..range.end]`.
    pub static fn init(text: []const u8, range: TextRange): ContiguousChunkIter {
        return ContiguousChunkIter{
            range: range,
            text: text,
            yielded: range.isEmpty(),
        };
    }

    /// Returns the next [`TextChunk`], or `null` when exhausted.
    pub fn next(*_): TextChunk? {
        if (_.yielded) return null;
        _.yielded = true;
        return TextChunk{
            range: _.range,
            text: _.text[_.range.start.._.range.end],
        };
    }
}

/// Iterator over chunks of a [`ChunkedTextStorage`] intersecting a [`TextRange`].
@[Copy, Clone, Debug]
pub struct ChunkedTextIter {
    chunks: []const []const u8,
    range: TextRange = TextRange{},
    chunk_idx: usize = 0,
    chunk_start: usize = 0,

    /// Returns the next [`TextChunk`] intersecting `range`, or `null` when exhausted.
    pub fn next(*_): TextChunk? {
        while (_.chunk_idx < _.chunks.len) {
            const chunk = _.chunks[_.chunk_idx];
            const offset = _.chunk_start;
            const s = if (_.range.start > offset) _.range.start else offset;
            _.chunk_start += chunk.len;
            _.chunk_idx += 1;
            const e = if (_.range.end < _.chunk_start) _.range.end else _.chunk_start;
            if (s < e) {
                return TextChunk{
                    range: TextRange.newUnchecked(s, e),
                    text: chunk[(s - offset)..(e - offset)],
                };
            }
        }
        return null;
    }
}

/// Non-contiguous rope-like text storage backed by a slice of borrowed UTF-8 chunks.
fn resizeU32Zero(vec: *ManagedVec<u32>, alloc: std.mem.Allocator, count: usize): void! {
    if (vec.buf.len == 0) vec.alloc = alloc;
    vec.clearRetainingCapacity();
    if (count > 0) {
        vec.reserve(count)?;
        @memset(vec.buf[0..count], 0);
        vec.len = count;
        vec.items = vec.buf[0..count];
    }
}

fn replaceByteRange(buf: *ManagedVec<u8>, alloc: std.mem.Allocator, start: usize, del_len: usize, replacement: []const u8): void! {
    if (buf.buf.len == 0) buf.alloc = alloc;
    const old_len = buf.items.len;
    const end = start + del_len;
    const tail_len = old_len - end;
    if (replacement.len > del_len) {
        const grow = replacement.len - del_len;
        buf.reserve(grow)?;
        const new_len = old_len + grow;
        let i = tail_len;
        while (i > 0) {
            i -= 1;
            buf.buf[start + replacement.len + i] = buf.buf[end + i];
        }
        @memcpy(buf.buf[start .. start + replacement.len], replacement);
        buf.len = new_len;
        buf.items = buf.buf[0..new_len];
    } else {
        if (replacement.len > 0) {
            @memcpy(buf.buf[start .. start + replacement.len], replacement);
        }
        if (replacement.len < del_len) {
            let i: usize = 0;
            while (i < tail_len) : (i += 1) {
                buf.buf[start + replacement.len + i] = buf.buf[end + i];
            }
            const new_len = old_len - (del_len - replacement.len);
            buf.len = new_len;
            buf.items = buf.buf[0..new_len];
        }
    }
}

pub struct ChunkedTextStorage {
    chunks_data: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    total_len: usize = 0,

    /// Creates an empty [`ChunkedTextStorage`].
    pub static fn init(): ChunkedTextStorage {
        return ChunkedTextStorage{
            chunks_data: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            total_len: 0,
        };
    }

    /// Releases the internal chunk list.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.chunks_data.deinit();
        _.total_len = 0;
    }

    /// Appends a UTF-8 chunk slice to the storage.
    pub fn pushChunk(*_, alloc: std.mem.Allocator, chunk: []const u8): void! {
        if (_.chunks_data.buf.len == 0) _.chunks_data.alloc = alloc;
        _.chunks_data.push(chunk)?;
        _.total_len += chunk.len;
    }

    /// Returns the total byte length across all chunks.
    pub fn len(): usize {
        return _.total_len;
    }

    /// Returns `true` if the underlying text is empty.
    pub fn isEmpty(): bool {
        return _.total_len == 0;
    }

    /// Returns whether `index` is a UTF-8 character boundary across the chunked storage.
    pub fn isCharBoundary(index: usize): bool {
        if (index > _.total_len) return false;
        let chunk_start: usize = 0;
        let i: usize = 0;
        while (i < _.chunks_data.items.len) : (i += 1) {
            const chunk = _.chunks_data.items[i];
            const chunk_end = chunk_start + chunk.len;
            if (index < chunk_end) {
                return isUtf8CharBoundary(chunk, index - chunk_start);
            }
            if (index == chunk_end) return true;
            chunk_start = chunk_end;
        }
        return index == _.total_len;
    }

    /// Non-contiguous storage has no contiguous string fast path; returns `null`.
    pub fn asStr(): string? {
        return null;
    }

    /// Iterates over contiguous, non-empty chunks covering `range`.
    pub fn chunks(range: TextRange): ChunkedTextIter {
        return ChunkedTextIter{
            chunks: _.chunks_data.items,
            range: range,
            chunk_idx: 0,
            chunk_start: 0,
        };
    }

    /// Returns the number of underlying borrowed chunks.
    pub fn chunkCount(): usize {
        return _.chunks_data.items.len;
    }

    /// Clears all chunks while retaining backing capacity.
    pub fn clear(*_) {
        _.chunks_data.clearRetainingCapacity();
        _.total_len = 0;
    }

    /// Returns the byte at global offset `index`, or `null` if out of bounds.
    pub fn byteAt(index: usize): u8? {
        if (index >= _.total_len) return null;
        let chunk_start: usize = 0;
        let i: usize = 0;
        while (i < _.chunks_data.items.len) : (i += 1) {
            const chunk = _.chunks_data.items[i];
            const chunk_end = chunk_start + chunk.len;
            if (index < chunk_end) {
                return chunk[index - chunk_start];
            }
            chunk_start = chunk_end;
        }
        return null;
    }

    /// Finds the enclosing UTF-8 codepoint span `(char_start, char_end)` for `index` across chunks.
    pub fn enclosingCharSpanAt(index: usize): CharSpan? {
        if (index > _.total_len) return null;
        if (_.isCharBoundary(index)) {
            return CharSpan{ start: index, end: index };
        }
        let s = index;
        let back: usize = 0;
        while (back < 4) : (back += 1) {
            if (s == 0) break;
            s -= 1;
            if (_.isCharBoundary(s)) break;
        }
        let e = index;
        let fwd: usize = 0;
        while (fwd < 4) : (fwd += 1) {
            if (e >= _.total_len) break;
            e += 1;
            if (_.isCharBoundary(e)) break;
        }
        if (s <= e) {
            return CharSpan{ start: s, end: e };
        }
        return null;
    }

    /// Validates `start..end` against this chunked storage (mirrors Rust `TextStorage::validate_range`).
    pub fn validateRange(start: usize, end: usize): TextRangeValidation {
        if (start > end) {
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.invalidRange(start, end, _.total_len),
            };
        }
        if (start > _.total_len || end > _.total_len) {
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.invalidBounds(start, end, _.total_len),
            };
        }
        if (!_.isCharBoundary(start)) {
            let cs = start;
            let ce = start;
            if (sp := _.enclosingCharSpanAt(start)) {
                cs = sp.start;
                ce = sp.end;
            }
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.notOnCharBoundaryExplicit(
                    start,
                    end,
                    _.total_len,
                    AttributedTextEndpoint.Start,
                    start,
                    cs,
                    ce,
                ),
            };
        }
        if (!_.isCharBoundary(end)) {
            let cs = end;
            let ce = end;
            if (sp := _.enclosingCharSpanAt(end)) {
                cs = sp.start;
                ce = sp.end;
            }
            return TextRangeValidation{
                range: null,
                err: AttributedTextError.notOnCharBoundaryExplicit(
                    start,
                    end,
                    _.total_len,
                    AttributedTextEndpoint.End,
                    end,
                    cs,
                    ce,
                ),
            };
        }
        return TextRangeValidation{
            range: TextRange{ start: start, end: end },
            err: null,
        };
    }

    /// Copies all chunks into `out` and returns the number of bytes written.
    pub fn copyToSlice(out: []u8): usize {
        let written: usize = 0;
        let i: usize = 0;
        while (i < _.chunks_data.items.len && written < out.len) : (i += 1) {
            const chunk = _.chunks_data.items[i];
            const avail = out.len - written;
            const n = if (chunk.len < avail) chunk.len else avail;
            @memcpy(out[written..(written + n)], chunk[0..n]);
            written += n;
        }
        return written;
    }
}

// ============================================================================
// 4. AttributeSpan & Sweep-Line Attribute Segmentation (attribute_segments.rs)
// ============================================================================

/// A single attribute value paired with its validated [`TextRange`].
pub struct AttributeSpan<Attr> {
    /// The byte range covered by this attribute span.
    pub range: TextRange = TextRange{},
    /// The attribute payload.
    pub value: Attr,
}

/// Internal sweep-line builder entry storing `(attr_index, start_boundary, end_boundary)`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
struct SpanBuildEntry {
    attr_index: u32 = 0,
    start: u32 = 0,
    end: u32 = 0,
}

fn sortU32Slice(items: []u32) {
    if (items.len < 2) return;
    // Insertion sort for small slices, shell sort gap sequence for larger slices (zero allocations).
    let gap: usize = items.len / 2;
    while (gap > 0) : (gap /= 2) {
        let i: usize = gap;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            let j: usize = i;
            while (j >= gap && items[j - gap] > key) : (j -= gap) {
                items[j] = items[j - gap];
            }
            items[j] = key;
        }
    }
}

fn binarySearchU32(items: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == target) return mid;
        if (items[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

fn lowerBoundU32(items: []const u32, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Reusable allocation workspace for attribute segmentation.
///
/// Reusing a workspace amortizes setup allocations when processing many pieces of text.
///
/// Indices are stored as `u32` to reduce memory footprint on 64-bit platforms.
/// Zero-length attribute ranges are excluded from the active span set, but their
/// boundaries are still included in segmentation, so they can split output ranges.
pub struct AttributeSegmentsWorkspace {
    boundaries: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    start_counts: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    end_counts: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    start_offsets: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    start_events: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    end_offsets: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    end_events: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    span_build: ManagedVec<SpanBuildEntry> = ManagedVec<SpanBuildEntry>.init(std.heap.page_allocator),
    active: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),

    /// Create an empty workspace.
    pub static fn init(): AttributeSegmentsWorkspace {
        return AttributeSegmentsWorkspace{};
    }

    /// Release all retained workspace buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.boundaries.deinit();
        _.start_counts.deinit();
        _.end_counts.deinit();
        _.start_offsets.deinit();
        _.start_events.deinit();
        _.end_offsets.deinit();
        _.end_events.deinit();
        _.span_build.deinit();
        _.active.deinit();
    }

    /// Builds internal sweep-line event tables from a slice of [`TextRange`] values.
    pub fn buildFromRanges(
        *_,
        alloc: std.mem.Allocator,
        text_len: usize,
        ranges: []const TextRange,
    ): void! {
        const len_u32: u32 = @intCast(text_len);
        const attr_count = ranges.len;

        if (_.boundaries.buf.len == 0) _.boundaries.alloc = alloc;
        if (_.span_build.buf.len == 0) _.span_build.alloc = alloc;
        if (_.active.buf.len == 0) _.active.alloc = alloc;

        _.boundaries.clearRetainingCapacity();
        _.boundaries.reserve(2 + attr_count * 2)?;
        _.boundaries.appendAssumeCapacity(0);
        _.boundaries.appendAssumeCapacity(len_u32);
        _.span_build.clearRetainingCapacity();
        _.span_build.reserve(attr_count)?;

        let idx: usize = 0;
        while (idx < attr_count) : (idx += 1) {
            const range = ranges[idx];
            const start_u32: u32 = @intCast(range.start);
            const end_u32: u32 = @intCast(range.end);
            _.boundaries.appendAssumeCapacity(start_u32);
            _.boundaries.appendAssumeCapacity(end_u32);
            if (!range.isEmpty()) {
                _.span_build.appendAssumeCapacity(SpanBuildEntry{
                    attr_index: @intCast(idx),
                    start: start_u32,
                    end: end_u32,
                });
            }
        }

        // Sort and deduplicate boundaries
        sortU32Slice(_.boundaries.items);
        if (_.boundaries.items.len > 1) {
            let write_idx: usize = 1;
            let read_idx: usize = 1;
            while (read_idx < _.boundaries.items.len) : (read_idx += 1) {
                if (_.boundaries.items[read_idx] != _.boundaries.items[write_idx - 1]) {
                    _.boundaries.items[write_idx] = _.boundaries.items[read_idx];
                    write_idx += 1;
                }
            }
            _.boundaries.truncate(write_idx);
        }

        const boundary_count = _.boundaries.items.len;

        resizeU32Zero(&_.start_counts, alloc, boundary_count)?;
        resizeU32Zero(&_.end_counts, alloc, boundary_count)?;

        let sb_i: usize = 0;
        while (sb_i < _.span_build.items.len) : (sb_i += 1) {
            const s_val = _.span_build.items[sb_i].start;
            const e_val = _.span_build.items[sb_i].end;
            const start_boundary = binarySearchU32(_.boundaries.items, s_val) orelse 0;
            const end_boundary = binarySearchU32(_.boundaries.items, e_val) orelse 0;
            _.span_build.items[sb_i].start = @intCast(start_boundary);
            _.span_build.items[sb_i].end = @intCast(end_boundary);
            _.start_counts.items[start_boundary] += 1;
            _.end_counts.items[end_boundary] += 1;
        }

        resizeU32Zero(&_.start_offsets, alloc, boundary_count + 1)?;
        resizeU32Zero(&_.end_offsets, alloc, boundary_count + 1)?;

        let start_cursor: usize = 0;
        let b_i: usize = 0;
        while (b_i < boundary_count) : (b_i += 1) {
            start_cursor += _.start_counts.items[b_i] as usize;
            _.start_offsets.items[b_i + 1] = @intCast(start_cursor);
        }

        let end_cursor: usize = 0;
        b_i = 0;
        while (b_i < boundary_count) : (b_i += 1) {
            end_cursor += _.end_counts.items[b_i] as usize;
            _.end_offsets.items[b_i + 1] = @intCast(end_cursor);
        }

        resizeU32Zero(&_.start_events, alloc, _.start_offsets.items[boundary_count] as usize)?;
        resizeU32Zero(&_.end_events, alloc, _.end_offsets.items[boundary_count] as usize)?;

        // Reuse counts as per-boundary write cursors.
        @memset(_.start_counts.items, 0);
        @memset(_.end_counts.items, 0);

        sb_i = 0;
        while (sb_i < _.span_build.items.len) : (sb_i += 1) {
            const entry = _.span_build.items[sb_i];
            const start_boundary: usize = entry.start as usize;
            const end_boundary: usize = entry.end as usize;

            const start_ix: usize = (_.start_offsets.items[start_boundary] as usize) +
                (_.start_counts.items[start_boundary] as usize);
            _.start_events.items[start_ix] = entry.attr_index;
            _.start_counts.items[start_boundary] += 1;

            const end_ix: usize = (_.end_offsets.items[end_boundary] as usize) +
                (_.end_counts.items[end_boundary] as usize);
            _.end_events.items[end_ix] = entry.attr_index;
            _.end_counts.items[end_boundary] += 1;
        }

        _.active.clearRetainingCapacity();
        _.active.reserve(_.span_build.items.len)?;
    }

    /// Updates the sorted `active` span id list when crossing `boundary_index`.
    pub fn updateActiveForBoundary(*_, boundary_index: usize) {
        const end_lo: usize = _.end_offsets.items[boundary_index] as usize;
        const end_hi: usize = _.end_offsets.items[boundary_index + 1] as usize;
        let ei: usize = end_lo;
        while (ei < end_hi) : (ei += 1) {
            const id = _.end_events.items[ei];
            if (ix := binarySearchU32(_.active.items, id)) {
                * = _.active.orderedRemove(ix);
            }
        }

        const start_lo: usize = _.start_offsets.items[boundary_index] as usize;
        const start_hi: usize = _.start_offsets.items[boundary_index + 1] as usize;
        let si: usize = start_lo;
        while (si < start_hi) : (si += 1) {
            const id = _.start_events.items[si];
            const ix = lowerBoundU32(_.active.items, id);
            if (ix < _.active.items.len && _.active.items[ix] == id) {
                continue;
            }
            _.active.insert(ix, id) catch {};
        }
    }

    /// Returns the number of boundary points currently prepared in the workspace.
    pub fn boundaryCount(): usize {
        return _.boundaries.items.len;
    }

    /// Returns the number of non-empty segments implied by the prepared boundaries.
    pub fn segmentCount(): usize {
        if (_.boundaries.items.len < 2) return 0;
        return _.boundaries.items.len - 1;
    }

    /// Returns `true` if no segments are currently prepared in this workspace.
    pub fn isEmpty(): bool {
        return _.boundaries.items.len < 2;
    }

    /// Returns the `index`-th prepared segment [`TextRange`], or `null` if out of bounds.
    pub fn segmentRangeAt(index: usize): TextRange? {
        if (index + 1 >= _.boundaries.items.len) return null;
        const s: usize = _.boundaries.items[index] as usize;
        const e: usize = _.boundaries.items[index + 1] as usize;
        return TextRange.newUnchecked(s, e);
    }

    /// Clears all scratch vectors while retaining allocated capacities for reuse.
    pub fn clear(*_) {
        _.boundaries.clearRetainingCapacity();
        _.start_counts.clearRetainingCapacity();
        _.end_counts.clearRetainingCapacity();
        _.start_offsets.clearRetainingCapacity();
        _.start_events.clearRetainingCapacity();
        _.end_offsets.clearRetainingCapacity();
        _.end_events.clearRetainingCapacity();
        _.span_build.clearRetainingCapacity();
        _.active.clearRetainingCapacity();
    }

    /// Collects all non-empty sweep-line segment ranges for `text_len` and `ranges` into `out`
    /// (mirrors Rust `AttributeSegmentsWorkspace::for_each_span_segment_unchecked` range decomposition).
    pub fn collectSegmentRanges(
        *_,
        alloc: std.mem.Allocator,
        text_len: usize,
        ranges: []const TextRange,
        out: *ManagedVec<TextRange>,
    ): void! {
        if (out.buf.len == 0) out.alloc = alloc;
        _.buildFromRanges(alloc, text_len, ranges)?;
        let idx: usize = 0;
        while (idx + 1 < _.boundaries.items.len) : (idx += 1) {
            _.updateActiveForBoundary(idx);
            const s: usize = _.boundaries.items[idx] as usize;
            const e: usize = _.boundaries.items[idx + 1] as usize;
            out.push(TextRange.newUnchecked(s, e))?;
        }
        _.active.clearRetainingCapacity();
    }

    /// Returns the currently active span indices (sorted in application order).
    pub fn activeIds(): []const u32 {
        return _.active.items;
    }
}

/// Iterator over active spans in application order (and reverse application order).
///
/// Obtain this by calling [`ActiveSpans.iter`].
pub struct ActiveSpansIter<Attr> {
    ids: []const u32,
    spans: []const AttributeSpan(Attr),
    front: usize = 0,
    back: usize = 0,

    /// Returns the number of remaining active spans.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Returns the next active span in forward application order.
    pub fn next(*_): AttributeSpan<Attr>? {
        if (_.front >= _.back) return null;
        const attr_index: usize = _.ids[_.front] as usize;
        _.front += 1;
        return _.spans[attr_index];
    }

    /// Returns the next active span in reverse application order (last-writer-wins).
    pub fn nextBack(*_): AttributeSpan<Attr>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        const attr_index: usize = _.ids[_.back] as usize;
        return _.spans[attr_index];
    }
}

/// A view of the attribute spans active over a particular segment.
///
/// Provides iteration in both application order (ascending span id) and reverse
/// application order (descending span id — useful for last-writer-wins resolution).
pub struct ActiveSpans<Attr> {
    active_ids: []const u32,
    spans: []const AttributeSpan(Attr),

    /// Iterate over the active spans in application order (ascending span id).
    pub fn iter(): ActiveSpansIter<Attr> {
        return ActiveSpansIter<Attr>{
            ids: _.active_ids,
            spans: _.spans,
            front: 0,
            back: _.active_ids.len,
        };
    }

    /// Returns `true` if no attribute spans are active in this segment.
    pub fn isEmpty(): bool {
        return _.active_ids.len == 0;
    }

    /// Returns the number of active attribute spans.
    pub fn len(): usize {
        return _.active_ids.len;
    }
}

/// A range yielded by [`AttributeSegments`] with its active attribute spans.
pub struct AttributeSegment<Attr> {
    /// The segment byte range.
    pub range: TextRange = TextRange{},
    active_ids: []const u32,
    spans: []const AttributeSpan(Attr),

    /// Returns the spans active over this segment.
    pub fn activeSpans(): ActiveSpans<Attr> {
        return ActiveSpans<Attr>{
            active_ids: _.active_ids,
            spans: _.spans,
        };
    }
}

/// Iterator over contiguous attribute segments produced from an [`AttributedText`].
///
/// Each yielded item is a non-empty, non-overlapping [`TextRange`]. The active spans
/// for the yielded range are exposed through [`AttributeSegments.activeSpans`].
pub struct AttributeSegments<Attr> {
    spans: []const AttributeSpan(Attr),
    workspace: *AttributeSegmentsWorkspace,
    index: usize = 0,

    /// Initializes a segment iterator over `spans` using `workspace`.
    pub static fn init(
        alloc: std.mem.Allocator,
        text_len: usize,
        spans: []const AttributeSpan(Attr),
        workspace: *AttributeSegmentsWorkspace,
    ): AttributeSegments<Attr>! {
        let tmp_ranges = ManagedVec<TextRange>.init(alloc);
        defer tmp_ranges.deinit();
        tmp_ranges.reserve(spans.len)?;
        let i: usize = 0;
        while (i < spans.len) : (i += 1) {
            tmp_ranges.appendAssumeCapacity(spans[i].range);
        }
        workspace.buildFromRanges(alloc, text_len, tmp_ranges.items)?;
        return AttributeSegments<Attr>{
            spans: spans,
            workspace: workspace,
            index: 0,
        };
    }

    /// Returns the number of remaining segments.
    pub fn remainingLen(): usize {
        const b_len = _.workspace.boundaries.items.len;
        if (b_len <= _.index + 1) return 0;
        return b_len - (_.index + 1);
    }

    /// Advances to the next non-empty, non-overlapping [`TextRange`], or `null` when exhausted.
    pub fn next(*_): TextRange? {
        if (_.index + 1 < _.workspace.boundaries.items.len) {
            _.workspace.updateActiveForBoundary(_.index);
            const start: usize = _.workspace.boundaries.items[_.index] as usize;
            const end: usize = _.workspace.boundaries.items[_.index + 1] as usize;
            _.index += 1;
            return TextRange.newUnchecked(start, end);
        }
        _.workspace.active.clearRetainingCapacity();
        return null;
    }

    /// Returns the spans active for the most recently yielded segment.
    ///
    /// Before the first successful `next` call or after exhaustion, returns an empty view.
    pub fn activeSpans(): ActiveSpans<Attr> {
        return ActiveSpans<Attr>{
            active_ids: _.workspace.active.items,
            spans: _.spans,
        };
    }

    /// Returns the next segment as a combined range and active-span view.
    pub fn nextSegment(*_): AttributeSegment<Attr>? {
        const range = _.next() orelse return null;
        return AttributeSegment<Attr>{
            range: range,
            active_ids: _.workspace.active.items,
            spans: _.spans,
        };
    }
}

// ============================================================================
// 5. Non-Overlapping Interval Track (AttributeTrack<Attr>)
// ============================================================================

/// Range query iterator over an [`AttributeTrack`], yielding spans overlapping `query`.
pub struct AttributeTrackRangeIter<Attr> {
    spans: []const AttributeSpan(Attr),
    query: TextRange = TextRange{},
    cursor: usize = 0,

    /// Returns the next span overlapping `query` (clipped to `query`), or `null`.
    pub fn next(*_): AttributeSpan<Attr>? {
        while (_.cursor < _.spans.len) {
            const sp = _.spans[_.cursor];
            _.cursor += 1;
            if (sp.range.start >= _.query.end) return null;
            if (clipped := sp.range.intersection(_.query)) {
                return AttributeSpan<Attr>{
                    range: clipped,
                    value: sp.value,
                };
            }
        }
        return null;
    }
}

/// Ordered, non-overlapping attribute track supporting efficient interval splitting,
/// overwrite, automatic merging of adjacent equal-value spans, edit offset synchronization
/// (insert/delete), and range queries.
pub struct AttributeTrack<Attr> {
    spans: ManagedVec<AttributeSpan(Attr)> = ManagedVec<AttributeSpan(Attr)>.init(std.heap.page_allocator),

    /// Creates an empty [`AttributeTrack`].
    pub static fn init(): AttributeTrack<Attr> {
        return AttributeTrack<Attr>{
            spans: ManagedVec<AttributeSpan(Attr)>.init(std.heap.page_allocator),
        };
    }

    /// Releases track storage.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.spans.deinit();
    }

    /// Clears all spans while retaining allocated capacity.
    pub fn clear(*_) {
        _.spans.clearRetainingCapacity();
    }

    /// Returns the number of stored non-overlapping spans.
    pub fn len(): usize {
        return _.spans.items.len;
    }

    /// Returns the underlying sorted slice of non-overlapping spans.
    pub fn items(): []const AttributeSpan(Attr) {
        return _.spans.items;
    }

    /// Applies `value` over `range`, splitting or overwriting any overlapping spans,
    /// then coalescing adjacent spans with equal values.
    pub fn applyOverwrite(*_, alloc: std.mem.Allocator, range: TextRange, value: Attr): void! {
        if (range.isEmpty()) return;

        let next_spans = ManagedVec<AttributeSpan(Attr)>.init(alloc);
        errdefer next_spans.deinit();
        next_spans.reserve(_.spans.items.len + 2)?;

        let inserted = false;
        let i: usize = 0;
        while (i < _.spans.items.len) : (i += 1) {
            const sp = _.spans.items[i];
            if (sp.range.end <= range.start) {
                next_spans.push(sp)?;
            } else if (sp.range.start >= range.end) {
                if (!inserted) {
                    next_spans.push(AttributeSpan<Attr>{ range: range, value: value })?;
                    inserted = true;
                }
                next_spans.push(sp)?;
            } else {
                // Overlapping span: preserve left/right remainders outside `range`.
                if (sp.range.start < range.start) {
                    next_spans.push(AttributeSpan<Attr>{
                        range: TextRange.newUnchecked(sp.range.start, range.start),
                        value: sp.value,
                    })?;
                }
                if (!inserted) {
                    next_spans.push(AttributeSpan<Attr>{ range: range, value: value })?;
                    inserted = true;
                }
                if (sp.range.end > range.end) {
                    next_spans.push(AttributeSpan<Attr>{
                        range: TextRange.newUnchecked(range.end, sp.range.end),
                        value: sp.value,
                    })?;
                }
            }
        }

        if (!inserted) {
            next_spans.push(AttributeSpan<Attr>{ range: range, value: value })?;
        }

        _.spans.deinit();
        _.spans = next_spans;
        _.mergeAdjacent();
    }

    /// Merges contiguous adjacent spans whose values are equal (`std.meta.eql`).
    pub fn mergeAdjacent(*_) {
        if (_.spans.items.len < 2) return;
        let write_idx: usize = 0;
        let read_idx: usize = 1;
        while (read_idx < _.spans.items.len) : (read_idx += 1) {
            const cur = _.spans.items[read_idx];
            if (_.spans.items[write_idx].range.end == cur.range.start &&
                std.meta.eql(_.spans.items[write_idx].value, cur.value))
            {
                _.spans.items[write_idx].range.end = cur.range.end;
            } else {
                write_idx += 1;
                _.spans.items[write_idx] = cur;
            }
        }
        _.spans.truncate(write_idx + 1);
    }

    /// Clears all attributes overlapping `range`, splitting any span that straddles `range`.
    pub fn clearRange(*_, alloc: std.mem.Allocator, range: TextRange): void! {
        if (range.isEmpty() || _.spans.items.len == 0) return;

        let next_spans = ManagedVec<AttributeSpan(Attr)>.init(alloc);
        errdefer next_spans.deinit();
        next_spans.reserve(_.spans.items.len + 1)?;

        let i: usize = 0;
        while (i < _.spans.items.len) : (i += 1) {
            const sp = _.spans.items[i];
            if (!sp.range.overlaps(range)) {
                next_spans.push(sp)?;
            } else {
                if (sp.range.start < range.start) {
                    next_spans.push(AttributeSpan<Attr>{
                        range: TextRange.newUnchecked(sp.range.start, range.start),
                        value: sp.value,
                    })?;
                }
                if (sp.range.end > range.end) {
                    next_spans.push(AttributeSpan<Attr>{
                        range: TextRange.newUnchecked(range.end, sp.range.end),
                        value: sp.value,
                    })?;
                }
            }
        }

        _.spans.deinit();
        _.spans = next_spans;
    }

    /// Synchronizes span offsets after inserting `insert_len` bytes at `at`.
    ///
    /// Spans strictly after `at` shift right; spans strictly containing `at` expand to cover
    /// the inserted text.
    pub fn adjustForInsert(*_, at: usize, insert_len: usize) {
        if (insert_len == 0) return;
        let i: usize = 0;
        while (i < _.spans.items.len) : (i += 1) {
            if (_.spans.items[i].range.start >= at) {
                _.spans.items[i].range.start += insert_len;
                _.spans.items[i].range.end += insert_len;
            } else if (_.spans.items[i].range.end > at) {
                _.spans.items[i].range.end += insert_len;
            }
        }
    }

    /// Synchronizes span offsets after deleting bytes in `[start, end)`.
    ///
    /// Spans completely inside `[start, end)` are removed; overlapping spans are clipped
    /// and trailing spans are shifted left by `end - start`, then adjacent equal spans merge.
    pub fn adjustForDelete(*_, start: usize, end: usize) {
        if (start >= end) return;
        const delta = end - start;
        let write_idx: usize = 0;
        let i: usize = 0;
        while (i < _.spans.items.len) : (i += 1) {
            let sp = _.spans.items[i];
            if (sp.range.end <= start) {
                _.spans.items[write_idx] = sp;
                write_idx += 1;
            } else if (sp.range.start >= end) {
                sp.range.start -= delta;
                sp.range.end -= delta;
                _.spans.items[write_idx] = sp;
                write_idx += 1;
            } else {
                const new_start = if (sp.range.start < start) sp.range.start else start;
                const new_end = if (sp.range.end > end) sp.range.end - delta else start;
                if (new_start < new_end) {
                    sp.range.start = new_start;
                    sp.range.end = new_end;
                    _.spans.items[write_idx] = sp;
                    write_idx += 1;
                }
            }
        }
        _.spans.truncate(write_idx);
        _.mergeAdjacent();
    }

    /// Looks up the attribute active at byte `index` via binary search.
    pub fn valueAt(index: usize): Attr? {
        let lo: usize = 0;
        let hi: usize = _.spans.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const sp = _.spans.items[mid];
            if (index < sp.range.start) {
                hi = mid;
            } else if (index >= sp.range.end) {
                lo = mid + 1;
            } else {
                return sp.value;
            }
        }
        return null;
    }

    /// Returns a range iterator over spans overlapping `query` (clipped to `query`).
    pub fn queryRange(query: TextRange): AttributeTrackRangeIter<Attr> {
        // Binary search for the first span whose end > query.start
        let lo: usize = 0;
        let hi: usize = _.spans.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.spans.items[mid].range.end <= query.start) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return AttributeTrackRangeIter<Attr>{
            spans: _.spans.items,
            query: query,
            cursor: lo,
        };
    }

    /// Returns a newly allocated list of spans clipped to `range` with offsets rebased to `0`.
    pub fn sliceToRange(alloc: std.mem.Allocator, range: TextRange): ManagedVec<AttributeSpan(Attr)>! {
        let out = ManagedVec<AttributeSpan(Attr)>.init(alloc);
        errdefer out.deinit();
        let it = _.queryRange(range);
        while (sp := it.next()) {
            out.push(AttributeSpan<Attr>{
                range: TextRange.newUnchecked(sp.range.start - range.start, sp.range.end - range.start),
                value: sp.value,
            })?;
        }
        return out;
    }
}

// ============================================================================
// 6. AttributedText & MultiTrackAttributedText (attributed_text.rs)
// ============================================================================

/// Iterator over attribute spans matching a point index in [`AttributedText`].
pub struct AttributesAtIter<Attr> {
    spans: []const AttributeSpan(Attr),
    index: usize = 0,
    cursor: usize = 0,

    /// Returns the next attribute span covering `index`, or `null`.
    pub fn next(*_): AttributeSpan<Attr>? {
        while (_.cursor < _.spans.len) {
            const sp = _.spans[_.cursor];
            _.cursor += 1;
            if (sp.range.contains(_.index)) {
                return sp;
            }
        }
        return null;
    }
}

/// Iterator over attribute spans overlapping a [`TextRange`] in [`AttributedText`].
pub struct AttributesForRangeIter<Attr> {
    spans: []const AttributeSpan(Attr),
    query: TextRange = TextRange{},
    cursor: usize = 0,

    /// Returns the next attribute span overlapping `query`, or `null`.
    pub fn next(*_): AttributeSpan<Attr>? {
        while (_.cursor < _.spans.len) {
            const sp = _.spans[_.cursor];
            _.cursor += 1;
            if (sp.range.overlaps(_.query)) {
                return sp;
            }
        }
        return null;
    }
}

/// A block of UTF-8 text with attributes applied to ranges within the text.
///
/// Preserves upstream Parley `AttributedText` semantics (application-ordered spans,
/// validated byte ranges, sweep-line segmentation via [`AttributeSegmentsWorkspace`])
/// and additionally supports mutable text editing (`insertText`, `deleteRange`,
/// `replaceRange`, `clearRange`, `sliceAttributes`) with automatic span offset sync.
pub struct AttributedText<Attr> {
    buffer: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator),
    attributes: ManagedVec<AttributeSpan(Attr)> = ManagedVec<AttributeSpan(Attr)>.init(std.heap.page_allocator),

    /// Create an empty `AttributedText` with no text and no attributes.
    pub static fn init(): AttributedText<Attr> {
        return AttributedText<Attr>{
            buffer: ManagedVec<u8>.init(std.heap.page_allocator),
            attributes: ManagedVec<AttributeSpan(Attr)>.init(std.heap.page_allocator),
        };
    }

    /// Create an `AttributedText` initialized with a copy of `initial_text` and no attributes.
    pub static fn initFromSlice(alloc: std.mem.Allocator, initial_text: []const u8): AttributedText<Attr>! {
        let out = AttributedText<Attr>{
            buffer: ManagedVec<u8>.init(alloc),
            attributes: ManagedVec<AttributeSpan(Attr)>.init(alloc),
        };
        errdefer out.deinit(alloc);
        out.buffer.appendSlice(initial_text)?;
        return out;
    }

    /// Create an `AttributedText` from text and unchecked attribute spans.
    ///
    /// Attributes are retained in the order provided. Callers are responsible for
    /// ensuring each [`TextRange`] is valid for `initial_text`.
    pub static fn fromAttributesUnchecked(
        alloc: std.mem.Allocator,
        initial_text: []const u8,
        spans: []const AttributeSpan(Attr),
    ): AttributedText<Attr>! {
        let out = AttributedText<Attr>{
            buffer: ManagedVec<u8>.init(alloc),
            attributes: ManagedVec<AttributeSpan(Attr)>.init(alloc),
        };
        errdefer out.deinit(alloc);
        out.buffer.appendSlice(initial_text)?;
        out.attributes.appendSlice(spans)?;
        return out;
    }

    /// Releases the underlying text buffer and attribute span storage.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buffer.deinit();
        _.attributes.deinit();
    }

    /// Borrow the underlying UTF-8 text slice.
    pub fn text(): []const u8 {
        return _.buffer.items;
    }

    /// Borrow the underlying text as a contiguous slice.
    pub fn asStr(): []const u8 {
        return _.buffer.items;
    }

    /// Replaces the underlying text and clears all applied attribute spans.
    ///
    /// This retains the allocated storage for both text and spans so the same
    /// `AttributedText` value can be reused across rebuilds.
    pub fn setText(*_, alloc: std.mem.Allocator, new_text: []const u8): void! {
        if (_.buffer.buf.len == 0) _.buffer.alloc = alloc;
        _.buffer.clearRetainingCapacity();
        _.buffer.appendSlice(new_text)?;
        _.attributes.clearRetainingCapacity();
    }

    /// Returns the length of the underlying text, in bytes.
    pub fn len(): usize {
        return _.buffer.items.len;
    }

    /// Returns `true` if the underlying text is empty.
    pub fn isEmpty(): bool {
        return _.buffer.items.len == 0;
    }

    /// Returns whether `index` is a UTF-8 character boundary in the text.
    pub fn isCharBoundary(index: usize): bool {
        return isUtf8CharBoundary(_.buffer.items, index);
    }

    /// Validates `start..end` against the underlying UTF-8 text.
    pub fn validateRange(start: usize, end: usize): TextRangeValidation {
        return TextRange.validate(_.buffer.items, start, end);
    }

    /// Iterates over borrowed text chunks covering `range`.
    pub fn chunks(range: TextRange): ContiguousChunkIter {
        return ContiguousChunkIter.init(_.buffer.items, range);
    }

    /// Apply an `attribute` to a validated [`TextRange`] within the text.
    pub fn applyAttribute(*_, alloc: std.mem.Allocator, range: TextRange, attribute: Attr): void! {
        if (_.attributes.buf.len == 0) _.attributes.alloc = alloc;
        _.attributes.push(AttributeSpan<Attr>{
            range: range,
            value: attribute,
        })?;
    }

    /// Apply an `attribute` to a byte range within the text after validating bounds
    /// and UTF-8 codepoint boundaries. Returns `null` on success or an [`AttributedTextError`].
    pub fn applyAttributeBytes(
        *_,
        alloc: std.mem.Allocator,
        start: usize,
        end: usize,
        attribute: Attr,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, start, end);
        if (e := res.err) return e;
        if (_.attributes.buf.len == 0) _.attributes.alloc = alloc;
        _.attributes.push(AttributeSpan<Attr>{
            range: TextRange.newUnchecked(start, end),
            value: attribute,
        })?;
        return null;
    }

    /// Returns all applied attribute spans in application order.
    pub fn attributesSlice(): []const AttributeSpan(Attr) {
        return _.attributes.items;
    }

    /// Get an iterator over the attributes that apply at the given byte `index`.
    pub fn attributesAt(index: usize): AttributesAtIter<Attr> {
        return AttributesAtIter<Attr>{
            spans: _.attributes.items,
            index: index,
            cursor: 0,
        };
    }

    /// Get an iterator over the attributes that overlap the given [`TextRange`].
    pub fn attributesForRange(range: TextRange): AttributesForRangeIter<Attr> {
        return AttributesForRangeIter<Attr>{
            spans: _.attributes.items,
            query: range,
            cursor: 0,
        };
    }

    /// Returns the number of attribute spans applied to the text.
    pub fn attributesLen(): usize {
        return _.attributes.items.len;
    }

    /// Returns the attribute span at the given insertion-order index, or `null`.
    pub fn attributeAtIdx(index: usize): AttributeSpan<Attr>? {
        if (index >= _.attributes.items.len) return null;
        return _.attributes.items[index];
    }

    /// Remove all applied attribute spans.
    pub fn clearAttributes(*_) {
        _.attributes.clearRetainingCapacity();
    }

    /// Returns `true` if at least one attribute span has been applied.
    pub fn hasAttributes(): bool {
        return _.attributes.items.len > 0;
    }

    /// Slices the underlying UTF-8 text by `range` (clamped defensively to the text length).
    pub fn sliceText(range: TextRange): []const u8 {
        return range.sliceBytes(_.buffer.items);
    }

    /// Pops and returns the most recently applied attribute span, or `null` if none remain.
    pub fn popLastAttribute(*_): AttributeSpan<Attr>? {
        if (_.attributes.items.len == 0) return null;
        return _.attributes.pop();
    }

    /// Builds a sweep-line [`AttributeSegments`] iterator using `workspace`.
    pub fn segments(
        alloc: std.mem.Allocator,
        workspace: *AttributeSegmentsWorkspace,
    ): AttributeSegments<Attr>! {
        return AttributeSegments<Attr>.init(alloc, _.buffer.items.len, _.attributes.items, workspace);
    }

    /// Clears all attribute coverage within `range`, splitting any span that straddles `range`.
    pub fn clearRange(*_, alloc: std.mem.Allocator, range: TextRange): void! {
        if (range.isEmpty() || _.attributes.items.len == 0) return;

        let next_attrs = ManagedVec<AttributeSpan(Attr)>.init(alloc);
        errdefer next_attrs.deinit();
        next_attrs.reserve(_.attributes.items.len)?;

        let i: usize = 0;
        while (i < _.attributes.items.len) : (i += 1) {
            const sp = _.attributes.items[i];
            if (!sp.range.overlaps(range)) {
                next_attrs.push(sp)?;
            } else {
                if (sp.range.start < range.start) {
                    next_attrs.push(AttributeSpan<Attr>{
                        range: TextRange.newUnchecked(sp.range.start, range.start),
                        value: sp.value,
                    })?;
                }
                if (sp.range.end > range.end) {
                    next_attrs.push(AttributeSpan<Attr>{
                        range: TextRange.newUnchecked(range.end, sp.range.end),
                        value: sp.value,
                    })?;
                }
            }
        }

        _.attributes.deinit();
        _.attributes = next_attrs;
    }

    /// Inserts UTF-8 `inserted` at byte offset `at` and synchronizes all attribute span offsets.
    ///
    /// Returns an [`AttributedTextError`] if `at` is out of bounds or not on a UTF-8 boundary.
    pub fn insertText(
        *_,
        alloc: std.mem.Allocator,
        at: usize,
        inserted: []const u8,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, at, at);
        if (e := res.err) return e;
        if (inserted.len == 0) return null;

        replaceByteRange(&_.buffer, alloc, at, 0, inserted)?;
        const delta = inserted.len;
        let i: usize = 0;
        while (i < _.attributes.items.len) : (i += 1) {
            if (_.attributes.items[i].range.start >= at) {
                _.attributes.items[i].range.start += delta;
                _.attributes.items[i].range.end += delta;
            } else if (_.attributes.items[i].range.end > at) {
                _.attributes.items[i].range.end += delta;
            }
        }
        return null;
    }

    /// Deletes the validated byte `range` from the text and updates/clips all attribute spans.
    ///
    /// Returns an [`AttributedTextError`] if `range` is invalid for the current text.
    pub fn deleteRange(
        *_,
        alloc: std.mem.Allocator,
        range: TextRange,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, range.start, range.end);
        if (e := res.err) return e;
        if (range.isEmpty()) return null;

        replaceByteRange(&_.buffer, alloc, range.start, range.len(), "")?;
        const delta = range.len();
        let write_idx: usize = 0;
        let i: usize = 0;
        while (i < _.attributes.items.len) : (i += 1) {
            let sp = _.attributes.items[i];
            if (sp.range.end <= range.start) {
                _.attributes.items[write_idx] = sp;
                write_idx += 1;
            } else if (sp.range.start >= range.end) {
                sp.range.start -= delta;
                sp.range.end -= delta;
                _.attributes.items[write_idx] = sp;
                write_idx += 1;
            } else {
                const new_start = if (sp.range.start < range.start) sp.range.start else range.start;
                const new_end = if (sp.range.end > range.end) sp.range.end - delta else range.start;
                if (new_start < new_end) {
                    sp.range.start = new_start;
                    sp.range.end = new_end;
                    _.attributes.items[write_idx] = sp;
                    write_idx += 1;
                }
            }
        }
        _.attributes.truncate(write_idx);
        return null;
    }

    /// Replaces `range` with `replacement` and synchronizes all attribute spans.
    pub fn replaceRange(
        *_,
        alloc: std.mem.Allocator,
        range: TextRange,
        replacement: []const u8,
    ): AttributedTextError?! {
        if (e := _.deleteRange(alloc, range)?) return e;
        return _.insertText(alloc, range.start, replacement);
    }

    /// Returns a newly allocated list of attribute spans clipped to `range` with
    /// offsets rebased relative to `range.start`.
    pub fn sliceAttributes(
        alloc: std.mem.Allocator,
        range: TextRange,
    ): ManagedVec<AttributeSpan(Attr)>! {
        let out = ManagedVec<AttributeSpan(Attr)>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.attributes.items.len) : (i += 1) {
            const sp = _.attributes.items[i];
            if (clipped := sp.range.intersection(range)) {
                out.push(AttributeSpan<Attr>{
                    range: TextRange.newUnchecked(clipped.start - range.start, clipped.end - range.start),
                    value: sp.value,
                })?;
            }
        }
        return out;
    }
}

/// Named/indexed attribute track entry inside [`MultiTrackAttributedText`].
pub struct AttributedTrackEntry<Attr> {
    /// Logical track identifier (e.g. font family, weight, color, underline).
    pub track_id: u32 = 0,
    /// Non-overlapping interval track for this attribute channel.
    pub track: AttributeTrack(Attr) = AttributeTrack(Attr).init(),
}

/// Multi-track attributed text combining a UTF-8 text buffer with multiple independent
/// non-overlapping [`AttributeTrack`] channels (with automatic split, overwrite,
/// adjacent-equal coalescing, and edit offset synchronization).
pub struct MultiTrackAttributedText<Attr> {
    buffer: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator),
    tracks: ManagedVec<AttributedTrackEntry(Attr)> = ManagedVec<AttributedTrackEntry(Attr)>.init(std.heap.page_allocator),

    /// Creates an empty [`MultiTrackAttributedText`].
    pub static fn init(): MultiTrackAttributedText<Attr> {
        return MultiTrackAttributedText<Attr>{
            buffer: ManagedVec<u8>.init(std.heap.page_allocator),
            tracks: ManagedVec<AttributedTrackEntry(Attr)>.init(std.heap.page_allocator),
        };
    }

    /// Creates a [`MultiTrackAttributedText`] initialized with `initial_text`.
    pub static fn initFromSlice(alloc: std.mem.Allocator, initial_text: []const u8): MultiTrackAttributedText<Attr>! {
        let out = MultiTrackAttributedText<Attr>{
            buffer: ManagedVec<u8>.init(alloc),
            tracks: ManagedVec<AttributedTrackEntry(Attr)>.init(alloc),
        };
        errdefer out.deinit(alloc);
        out.buffer.appendSlice(initial_text)?;
        return out;
    }

    /// Releases the text buffer and all attribute tracks.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buffer.deinit();
        let i: usize = 0;
        while (i < _.tracks.items.len) : (i += 1) {
            _.tracks.items[i].track.deinit(alloc);
        }
        _.tracks.deinit();
    }

    /// Returns the underlying UTF-8 text slice.
    pub fn text(): []const u8 {
        return _.buffer.items;
    }

    /// Returns the byte length of the underlying text.
    pub fn len(): usize {
        return _.buffer.items.len;
    }

    fn findOrCreateTrack(*_, alloc: std.mem.Allocator, track_id: u32): usize! {
        let i: usize = 0;
        while (i < _.tracks.items.len) : (i += 1) {
            if (_.tracks.items[i].track_id == track_id) return i;
        }
        if (_.tracks.buf.len == 0) _.tracks.alloc = alloc;
        _.tracks.push(AttributedTrackEntry<Attr>{
            track_id: track_id,
            track: AttributeTrack<Attr>.init(),
        })?;
        return _.tracks.items.len - 1;
    }

    fn findTrack(track_id: u32): usize? {
        let i: usize = 0;
        while (i < _.tracks.items.len) : (i += 1) {
            if (_.tracks.items[i].track_id == track_id) return i;
        }
        return null;
    }

    /// Applies `value` onto `track_id` over `range` (splitting/overwriting and merging adjacent).
    pub fn applyAttribute(
        *_,
        alloc: std.mem.Allocator,
        track_id: u32,
        range: TextRange,
        value: Attr,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, range.start, range.end);
        if (e := res.err) return e;
        const idx = _.findOrCreateTrack(alloc, track_id)?;
        _.tracks.items[idx].track.applyOverwrite(alloc, range, value)?;
        return null;
    }

    /// Clears `range` on `track_id` (or across all tracks if `track_id` is `null`).
    pub fn clearRange(
        *_,
        alloc: std.mem.Allocator,
        track_id: u32?,
        range: TextRange,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, range.start, range.end);
        if (e := res.err) return e;
        if (tid := track_id) {
            if (idx := _.findTrack(tid)) {
                _.tracks.items[idx].track.clearRange(alloc, range)?;
            }
            return null;
        }
        let i: usize = 0;
        while (i < _.tracks.items.len) : (i += 1) {
            _.tracks.items[i].track.clearRange(alloc, range)?;
        }
        return null;
    }

    /// Inserts UTF-8 text at `at` and synchronizes offsets across all tracks.
    pub fn insertText(
        *_,
        alloc: std.mem.Allocator,
        at: usize,
        inserted: []const u8,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, at, at);
        if (e := res.err) return e;
        if (inserted.len == 0) return null;
        replaceByteRange(&_.buffer, alloc, at, 0, inserted)?;
        let i: usize = 0;
        while (i < _.tracks.items.len) : (i += 1) {
            _.tracks.items[i].track.adjustForInsert(at, inserted.len);
        }
        return null;
    }

    /// Deletes `range` and synchronizes/clips all tracks.
    pub fn deleteRange(
        *_,
        alloc: std.mem.Allocator,
        range: TextRange,
    ): AttributedTextError?! {
        const res = TextRange.validate(_.buffer.items, range.start, range.end);
        if (e := res.err) return e;
        if (range.isEmpty()) return null;
        replaceByteRange(&_.buffer, alloc, range.start, range.len(), "")?;
        let i: usize = 0;
        while (i < _.tracks.items.len) : (i += 1) {
            _.tracks.items[i].track.adjustForDelete(range.start, range.end);
        }
        return null;
    }

    /// Replaces `range` with `replacement` and synchronizes all tracks.
    pub fn replaceRange(
        *_,
        alloc: std.mem.Allocator,
        range: TextRange,
        replacement: []const u8,
    ): AttributedTextError?! {
        if (e := _.deleteRange(alloc, range)?) return e;
        return _.insertText(alloc, range.start, replacement);
    }

    /// Queries the attribute value at `index` on `track_id`.
    pub fn valueAt(track_id: u32, index: usize): Attr? {
        if (idx := _.findTrack(track_id)) {
            return _.tracks.items[idx].track.valueAt(index);
        }
        return null;
    }

    /// Returns a sliced copy of `track_id`'s attributes clipped and rebased to `range`.
    pub fn sliceAttributes(
        alloc: std.mem.Allocator,
        track_id: u32,
        range: TextRange,
    ): ManagedVec<AttributeSpan(Attr)>! {
        if (idx := _.findTrack(track_id)) {
            return _.tracks.items[idx].track.sliceToRange(alloc, range);
        }
        return ManagedVec<AttributeSpan(Attr)>.init(alloc);
    }
}
