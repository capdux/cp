// Character slice range abstraction and UTF-8 scalar value decoding.
// 1:1 port of `dissimilar/src/range.rs`.

import { Vec } from "cap:collections";
import { find as findChars, charsSliceEqual } from "./find.cp";

const EMPTY_CHARS: [1]u32 = [0];

/// Returns the number of UTF-8 bytes required to encode a Unicode scalar value `ch`.
pub fn utf8CharLen(ch: u32): usize {
    if (ch < 0x80) return 1;
    if (ch < 0x800) return 2;
    if (ch < 0x10000) return 3;
    return 4;
}

/// Decodes a UTF-8 byte slice `text` into a `Vec<u32>` of Unicode scalar values.
/// Invalid UTF-8 sequences fall back to byte-level decoding (U+FFFD or raw byte)
/// so the byte length sum always matches `text.len` for valid UTF-8 inputs.
pub fn decodeUtf8Chars(text: []const u8): Vec<u32> {
    let out: Vec<u32> = Vec.new();
    let i: usize = 0;
    while (i < text.len) {
        const b0 = text[i];
        if (b0 < 0x80) {
            out.push(b0 as u32);
            i += 1;
        } else if ((b0 & 0xE0) == 0xC0 && i + 1 < text.len) {
            const b1 = text[i + 1];
            const cp: u32 = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
            out.push(cp);
            i += 2;
        } else if ((b0 & 0xF0) == 0xE0 && i + 2 < text.len) {
            const b1 = text[i + 1];
            const b2 = text[i + 2];
            const cp: u32 = (((b0 & 0x0F) as u32) << 12) | (((b1 & 0x3F) as u32) << 6) | ((b2 & 0x3F) as u32);
            out.push(cp);
            i += 3;
        } else if ((b0 & 0xF8) == 0xF0 && i + 3 < text.len) {
            const b1 = text[i + 1];
            const b2 = text[i + 2];
            const b3 = text[i + 3];
            const cp: u32 = (((b0 & 0x07) as u32) << 18)
                | (((b1 & 0x3F) as u32) << 12)
                | (((b2 & 0x3F) as u32) << 6)
                | ((b3 & 0x3F) as u32);
            out.push(cp);
            i += 4;
        } else {
            out.push(b0 as u32);
            i += 1;
        }
    }
    return out;
}

/// Resolved `(offset, len)` pair returned by `RangeBounds.tryIndex`.
pub struct IndexSpan {
    pub offset: usize = 0;
    pub len: usize = 0;
}

/// Kind of range bound mirroring Rust's `Range<usize>`, `RangeFrom<usize>`,
/// `RangeTo<usize>`, and `RangeFull`.
pub enum RangeBoundsKind {
    Bounded,
    From,
    To,
    Full,
}

/// Unified range bounds descriptor implementing `RangeBounds` for
/// `start..end`, `start..`, `..end`, and `..`.
pub struct RangeBounds {
    pub kind: RangeBoundsKind = RangeBoundsKind.Full;
    pub start: usize = 0;
    pub end: usize = 0;

    /// `start..end` (`ops::Range<usize>`).
    pub static fn range(start: usize, end: usize): RangeBounds {
        return RangeBounds {
            kind: RangeBoundsKind.Bounded,
            start: start,
            end: end,
        };
    }

    /// `start..` (`ops::RangeFrom<usize>`).
    pub static fn from(start: usize): RangeBounds {
        return RangeBounds {
            kind: RangeBoundsKind.From,
            start: start,
            end: 0,
        };
    }

    /// `..end` (`ops::RangeTo<usize>`).
    pub static fn to(end: usize): RangeBounds {
        return RangeBounds {
            kind: RangeBoundsKind.To,
            start: 0,
            end: end,
        };
    }

    /// `..` (`ops::RangeFull`).
    pub static fn full(): RangeBounds {
        return RangeBounds {
            kind: RangeBoundsKind.Full,
            start: 0,
            end: 0,
        };
    }

    /// Attempts to resolve this bound against a container of length `total_len`.
    /// Returns `(offset, len)` on success, or `null` if out of bounds.
    pub fn tryIndex(total_len: usize): IndexSpan? {
        return switch (_.kind) {
            RangeBoundsKind.Bounded => if (_.start <= _.end && _.end <= total_len) IndexSpan { offset: _.start, len: _.end - _.start } else null,
            RangeBoundsKind.From => if (_.start <= total_len) IndexSpan { offset: _.start, len: total_len - _.start } else null,
            RangeBoundsKind.To => if (_.end <= total_len) IndexSpan { offset: 0, len: _.end } else null,
            RangeBoundsKind.Full => IndexSpan { offset: 0, len: total_len },
        };
    }
}

/// Pair of `Range` values returned by `Range.splitAt`.
pub struct RangePair {
    pub first: Range;
    pub second: Range;
}

/// Borrowed slice view over a document's Unicode scalar values (`[]const u32`),
/// tracking `offset` and `len` so ranges can be shifted or grown in O(1).
///
/// Mirrors `dissimilar::range::Range<'a>`.
pub struct Range {
    pub doc: []const u32;
    pub offset: usize = 0;
    pub len: usize = 0;

    /// Creates an empty `Range`.
    pub static fn empty(): Range {
        return Range {
            doc: EMPTY_CHARS[0..0],
            offset: 0,
            len: 0,
        };
    }

    /// Creates a `Range` covering the entire `doc` (`Range::new(doc, ..)`).
    pub static fn new(doc: []const u32): Range {
        return Range {
            doc: doc,
            offset: 0,
            len: doc.len,
        };
    }

    /// Creates a `Range` covering `bounds` within `doc`.
    pub static fn fromBounds(doc: []const u32, bounds: RangeBounds): Range {
        if (span := bounds.tryIndex(doc.len)) {
            return Range {
                doc: doc,
                offset: span.offset,
                len: span.len,
            };
        }
        return Range.empty();
    }

    /// Returns `true` if this range contains zero characters.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Returns the total UTF-8 byte length of all scalar values in this range.
    pub fn lenBytes(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            total += utf8CharLen(_.doc[_.offset + i]);
            i += 1;
        }
        return total;
    }

    /// Returns the underlying `[]const u32` slice for this range.
    pub fn asSlice(): []const u32 {
        if (_.len == 0) {
            return EMPTY_CHARS[0..0];
        }
        return _.doc[_.offset..(_.offset + _.len)];
    }

    /// Returns a sub-range using `RangeBounds`.
    pub fn substringBounds(bounds: RangeBounds): Range {
        if (span := bounds.tryIndex(_.len)) {
            return Range {
                doc: _.doc,
                offset: _.offset + span.offset,
                len: span.len,
            };
        }
        return Range.empty();
    }

    /// Returns the sub-range `start..end` relative to this range.
    pub fn substring(start: usize, end: usize): Range {
        return _.substringBounds(RangeBounds.range(start, end));
    }

    /// Returns the sub-range `start..` relative to this range.
    pub fn substringFrom(start: usize): Range {
        return _.substringBounds(RangeBounds.from(start));
    }

    /// Returns the sub-range `..end` relative to this range.
    pub fn substringTo(end: usize): Range {
        return _.substringBounds(RangeBounds.to(end));
    }

    /// Attempts to return a sub-range using `RangeBounds`, or `null` if out of bounds.
    pub fn get(bounds: RangeBounds): Range? {
        if (span := bounds.tryIndex(_.len)) {
            return Range {
                doc: _.doc,
                offset: _.offset + span.offset,
                len: span.len,
            };
        }
        return null;
    }

    /// Attempts to return the sub-range `start..`, or `null` if `start > _.len`.
    pub fn getFrom(start: usize): Range? {
        return _.get(RangeBounds.from(start));
    }

    /// Splits this range into `(..mid, mid..)`.
    pub fn splitAt(mid: usize): RangePair {
        return RangePair {
            first: _.substringTo(mid),
            second: _.substringFrom(mid),
        };
    }

    /// Returns the character at index `idx` within this range.
    pub fn charAt(idx: usize): u32 {
        return _.doc[_.offset + idx];
    }

    /// Returns the first character in this range, or `null` if empty.
    pub fn firstChar(): u32? {
        if (_.len == 0) return null;
        return _.doc[_.offset];
    }

    /// Returns the last character in this range, or `null` if empty.
    pub fn lastChar(): u32? {
        if (_.len == 0) return null;
        return _.doc[_.offset + _.len - 1];
    }

    /// Returns `true` if this range starts with the given character slice `prefix`.
    pub fn startsWithSlice(prefix: []const u32): bool {
        if (prefix.len > _.len) return false;
        return charsSliceEqual(_.doc[_.offset..(_.offset + prefix.len)], prefix);
    }

    /// Returns `true` if this range starts with `prefix_range`.
    pub fn startsWith(prefix_range: Range): bool {
        return _.startsWithSlice(prefix_range.asSlice());
    }

    /// Returns `true` if this range ends with the given character slice `suffix`.
    pub fn endsWithSlice(suffix: []const u32): bool {
        if (suffix.len > _.len) return false;
        const start = _.offset + _.len - suffix.len;
        return charsSliceEqual(_.doc[start..(start + suffix.len)], suffix);
    }

    /// Returns `true` if this range ends with `suffix_range`.
    pub fn endsWith(suffix_range: Range): bool {
        return _.endsWithSlice(suffix_range.asSlice());
    }

    /// Searches for the first occurrence of `needle_slice` in this range.
    pub fn findSlice(needle_slice: []const u32): usize? {
        return findChars(_.asSlice(), needle_slice);
    }

    /// Searches for the first occurrence of `needle_range` in this range.
    pub fn findRange(needle_range: Range): usize? {
        return findChars(_.asSlice(), needle_range.asSlice());
    }
}

/// Returns the underlying `[]const u32` slice for `range`.
/// Mirrors `dissimilar::range::slice`.
pub fn slice(range: Range): []const u32 {
    return range.asSlice();
}
