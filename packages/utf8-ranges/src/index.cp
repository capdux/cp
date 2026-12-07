// Source: crates.io/utf8-ranges@1.0.5 (https://github.com/BurntSushi/utf8-ranges, Unlicense/MIT) | Upstream LOC: 475 -> CP LOC: 473 (99.6%)
/*!
 * `utf8-ranges` converts ranges of Unicode scalar values to equivalent ranges
 * of UTF-8 byte sequences. This is useful for constructing byte-based automata
 * (such as regex DFAs/NFAs) that embed UTF-8 decoding directly into byte transitions.
 *
 * Example: the Basic Multilingual Plane (`[0000-FFFF]`) compiles to:
 *   [0-7F]
 *   [C2-DF][80-BF]
 *   [E0][A0-BF][80-BF]
 *   [E1-EC][80-BF][80-BF]
 *   [ED][80-9F][80-BF]
 *   [EE-EF][80-BF][80-BF]
 *
 * Surrogate codepoints (`[D800-DFFF]`) are automatically excluded, so invalid
 * UTF-8 encodings are never matched.
 *
 * Full Unicode (`[000000-10FFFF]`) compiles to 9 disjoint sequences:
 *   [0-7F]
 *   [C2-DF][80-BF]
 *   [E0][A0-BF][80-BF]
 *   [E1-EC][80-BF][80-BF]
 *   [ED][80-9F][80-BF]
 *   [EE-EF][80-BF][80-BF]
 *   [F0][90-BF][80-BF][80-BF]
 *   [F1-F3][80-BF][80-BF][80-BF]
 *   [F4][80-8F][80-BF][80-BF]
 */

const std = @import("std");
import { encodeUtf8, isValidScalar } from "./char_utf8.cp";

pub { encodeUtf8, isValidScalar };

/// Maximum number of bytes in a UTF-8 encoded scalar value.
pub const MAX_UTF8_BYTES: usize = 4;

/// A single inclusive range of UTF-8 bytes `[start, end]`.
pub struct Utf8Range {
    /// Start of byte range (inclusive).
    pub start: u8,
    /// End of byte range (inclusive).
    pub end: u8,

    /// Creates a new inclusive byte range `[start, end]`.
    pub static fn new(start: u8, end: u8): Utf8Range {
        return Utf8Range { start: start, end: end };
    }

    /// Returns true if and only if the given byte `b` falls within `[start, end]`.
    pub fn matches(b: u8): bool {
        return _.start <= b and b <= _.end;
    }

    /// Returns true if two byte ranges are identical.
    pub fn eql(other: Utf8Range): bool {
        return _.start == other.start and _.end == other.end;
    }

    /// Formats this byte range as `[XX]` (when start == end) or `[XX-YY]` in uppercase hex.
    pub fn format(buf: []u8): ![]const u8 {
        if (_.start == _.end) {
            return try std.fmt.bufPrint(buf, "[{X}]", .{ _.start });
        }
        return try std.fmt.bufPrint(buf, "[{X}-{X}]", .{ _.start, _.end });
    }
}

/// Tag discriminator for `Utf8Sequence` (1 to 4 successive byte ranges).
pub enum Utf8SequenceKind {
    One,
    Two,
    Three,
    Four,
}

/// `Utf8Sequence` represents a sequence of 1 to 4 successive byte ranges.
///
/// To match a `Utf8Sequence`, a candidate byte slice must have length >= `self.len()`
/// and each prefix byte must match the corresponding `Utf8Range`.
///
/// For example, for `[C2-DF][80-BF]`, `\xDD\x61` does not match because `0x61 < 0x80`.
pub struct Utf8Sequence {
    pub kind: Utf8SequenceKind,
    pub ranges: [4]Utf8Range,

    /// Constructs a 1-byte sequence.
    pub static fn one(r0: Utf8Range): Utf8Sequence {
        return Utf8Sequence {
            kind: .One,
            ranges: [r0, Utf8Range.new(0, 0), Utf8Range.new(0, 0), Utf8Range.new(0, 0)],
        };
    }

    /// Constructs a 2-byte sequence.
    pub static fn two(r0: Utf8Range, r1: Utf8Range): Utf8Sequence {
        return Utf8Sequence {
            kind: .Two,
            ranges: [r0, r1, Utf8Range.new(0, 0), Utf8Range.new(0, 0)],
        };
    }

    /// Constructs a 3-byte sequence.
    pub static fn three(r0: Utf8Range, r1: Utf8Range, r2: Utf8Range): Utf8Sequence {
        return Utf8Sequence {
            kind: .Three,
            ranges: [r0, r1, r2, Utf8Range.new(0, 0)],
        };
    }

    /// Constructs a 4-byte sequence.
    pub static fn four(r0: Utf8Range, r1: Utf8Range, r2: Utf8Range, r3: Utf8Range): Utf8Sequence {
        return Utf8Sequence {
            kind: .Four,
            ranges: [r0, r1, r2, r3],
        };
    }

    /// Creates a new `Utf8Sequence` from the encoded UTF-8 boundary bytes of a scalar range.
    ///
    /// Assumes `start.len == end.len` and length is in `{1, 2, 3, 4}`.
    pub static fn fromEncodedRange(start: []const u8, end: []const u8): Utf8Sequence {
        std.debug.assert(start.len == end.len);
        switch (start.len) {
            1 => return Utf8Sequence.one(Utf8Range.new(start[0], end[0])),
            2 => return Utf8Sequence.two(
                Utf8Range.new(start[0], end[0]),
                Utf8Range.new(start[1], end[1]),
            ),
            3 => return Utf8Sequence.three(
                Utf8Range.new(start[0], end[0]),
                Utf8Range.new(start[1], end[1]),
                Utf8Range.new(start[2], end[2]),
            ),
            4 => return Utf8Sequence.four(
                Utf8Range.new(start[0], end[0]),
                Utf8Range.new(start[1], end[1]),
                Utf8Range.new(start[2], end[2]),
                Utf8Range.new(start[3], end[3]),
            ),
            else => unreachable,
        }
    }

    /// Returns the number of byte ranges in this sequence (guaranteed in `[1, 4]`).
    pub fn len(): usize {
        switch (_.kind) {
            .One => return 1,
            .Two => return 2,
            .Three => return 3,
            .Four => return 4,
        }
    }

    /// Returns the underlying sequence of byte ranges as a slice.
    pub fn asSlice(*_): []const Utf8Range {
        return _.ranges[0.._.len()];
    }

    /// Returns true if and only if a prefix of `bytes` matches this sequence of byte ranges.
    pub fn matches(bytes: []const u8): bool {
        const n = _.len();
        if (bytes.len < n) {
            return false;
        }
        for (i of 0..n) {
            if (!_.ranges[i].matches(bytes[i])) {
                return false;
            }
        }
        return true;
    }

    /// Returns true if `bytes` has exact length `self.len()` and matches every range.
    pub fn matchesExact(bytes: []const u8): bool {
        if (bytes.len != _.len()) {
            return false;
        }
        return _.matches(bytes);
    }

    /// Returns true if two `Utf8Sequence` values are equal.
    pub fn eql(other: Utf8Sequence): bool {
        if (_.kind != other.kind) {
            return false;
        }
        const n = _.len();
        for (i of 0..n) {
            if (!_.ranges[i].eql(other.ranges[i])) {
                return false;
            }
        }
        return true;
    }

    /// Formats this sequence as concatenated byte ranges (e.g. `[C2-DF][80-BF]`).
    pub fn format(buf: []u8): ![]const u8 {
        let pos: usize = 0;
        const n = _.len();
        for (i of 0..n) {
            let tmp: [16]u8 = undefined;
            const part = try _.ranges[i].format(&tmp);
            if (pos + part.len > buf.len) {
                return error.NoSpaceLeft;
            }
            @memcpy(buf[pos..pos + part.len], part);
            pos += part.len;
        }
        return buf[0..pos];
    }
}

/// Internal inclusive range of Unicode scalar values `[start, end]`.
pub struct ScalarRange {
    pub start: u32,
    pub end: u32,

    /// Creates a new `ScalarRange`.
    pub static fn new(start: u32, end: u32): ScalarRange {
        return ScalarRange { start: start, end: end };
    }

    /// Splits this range if it overlaps with surrogate codepoints (`0xD800..=0xDFFF`).
    ///
    /// Either or both returned ranges may be invalid (`start > end`) and will be
    /// filtered by `isValid()`.
    pub fn split(): (struct { r1: ScalarRange, r2: ScalarRange })? {
        if (_.start < 0xE000 and _.end > 0xD7FF) {
            return .{
                .r1 = ScalarRange { start: _.start, end: 0xD7FF },
                .r2 = ScalarRange { start: 0xE000, end: _.end },
            };
        }
        return null;
    }

    /// Returns true if and only if `start <= end`.
    pub fn isValid(): bool {
        return _.start <= _.end;
    }

    /// Returns true if the range is ASCII-only (every scalar value fits in 1 UTF-8 byte).
    pub fn isAscii(): bool {
        return _.isValid() and _.end <= 0x7F;
    }

    /// Returns this range as a `Utf8Range` if and only if all scalar values in this
    /// range can be encoded as a single ASCII byte.
    pub fn asAscii(): Utf8Range? {
        if (_.isAscii()) {
            return Utf8Range.new(@intCast(_.start), @intCast(_.end));
        }
        return null;
    }

    /// Writes the UTF-8 encoding of `start` and `end` into the destination slices.
    ///
    /// Both `start_buf` and `end_buf` must have length at least `MAX_UTF8_BYTES`.
    pub fn encode(start_buf: []u8, end_buf: []u8): usize {
        const n = encodeUtf8(_.start, start_buf).?;
        const m = encodeUtf8(_.end, end_buf).?;
        std.debug.assert(n == m);
        return n;
    }
}

/// Returns the maximum Unicode scalar value representable in `nbytes` UTF-8 bytes.
pub fn maxScalarValue(nbytes: usize): u32 {
    switch (nbytes) {
        1 => return 0x007F,
        2 => return 0x07FF,
        3 => return 0xFFFF,
        4 => return 0x10FFFF,
        else => unreachable,
    }
}

/// Maximum stack depth needed for splitting any Unicode scalar range into UTF-8 sequences.
/// In practice the depth never exceeds 16 entries; 64 provides generous headroom with zero heap allocation.
const STACK_CAP: usize = 64;

/// An iterator over disjoint ranges of matching UTF-8 byte sequences.
///
/// The iteration represents an alternation of comprehensive byte sequences that match
/// precisely the set of UTF-8 encoded Unicode scalar values in `[start, end]`.
///
/// A byte sequence corresponds to one of the scalar values in the given range if and
/// only if it completely matches exactly one of the `Utf8Sequence` items produced by
/// this iterator. No two produced sequences match the same byte sequence.
pub struct Utf8Sequences {
    stack: [STACK_CAP]ScalarRange,
    stack_len: usize,

    /// Creates a new iterator over UTF-8 byte ranges for the inclusive Unicode
    /// scalar value range `[start, end]`.
    pub static fn new(start: u32, end: u32): Utf8Sequences {
        let it = Utf8Sequences {
            stack: undefined,
            stack_len: 0,
        };
        it.push(start, end);
        return it;
    }

    /// Resets the iterator to a new inclusive Unicode scalar value range `[start, end]`,
    /// reusing the internal stack buffer.
    pub fn reset(*_, start: u32, end: u32) {
        _.stack_len = 0;
        _.push(start, end);
    }

    fn push(*_, start: u32, end: u32) {
        std.debug.assert(_.stack_len < STACK_CAP);
        _.stack[_.stack_len] = ScalarRange { start: start, end: end };
        _.stack_len += 1;
    }

    fn pop(*_): ScalarRange? {
        if (_.stack_len == 0) {
            return null;
        }
        _.stack_len -= 1;
        return _.stack[_.stack_len];
    }

    /// Advances the iterator and returns the next `Utf8Sequence`, or `null` when exhausted.
    pub fn next(*_): Utf8Sequence? {
        while (popped := _.pop()) {
            let r = popped;
            let invalid = false;
            while (true) {
                if (parts := r.split()) {
                    _.push(parts.r2.start, parts.r2.end);
                    r.start = parts.r1.start;
                    r.end = parts.r1.end;
                    continue;
                }
                if (!r.isValid()) {
                    invalid = true;
                    break;
                }
                let split_by_len = false;
                for (i of 1..MAX_UTF8_BYTES) {
                    const max = maxScalarValue(i);
                    if (r.start <= max and max < r.end) {
                        _.push(max + 1, r.end);
                        r.end = max;
                        split_by_len = true;
                        break;
                    }
                }
                if (split_by_len) {
                    continue;
                }
                if (ascii_range := r.asAscii()) {
                    return Utf8Sequence.one(ascii_range);
                }
                let split_by_bit = false;
                for (i of 1..MAX_UTF8_BYTES) {
                    const shift: u5 = @intCast(6 * i);
                    const m: u32 = (@as(u32, 1) << shift) - 1;
                    if ((r.start & ~m) != (r.end & ~m)) {
                        if ((r.start & m) != 0) {
                            _.push((r.start | m) + 1, r.end);
                            r.end = r.start | m;
                            split_by_bit = true;
                            break;
                        }
                        if ((r.end & m) != m) {
                            _.push(r.end & ~m, r.end);
                            r.end = (r.end & ~m) - 1;
                            split_by_bit = true;
                            break;
                        }
                    }
                }
                if (split_by_bit) {
                    continue;
                }
                let start_buf: [MAX_UTF8_BYTES]u8 = [0, 0, 0, 0];
                let end_buf: [MAX_UTF8_BYTES]u8 = [0, 0, 0, 0];
                const n = r.encode(&start_buf, &end_buf);
                return Utf8Sequence.fromEncodedRange(start_buf[0..n], end_buf[0..n]);
            }
            if (invalid) {
                continue;
            }
        }
        return null;
    }

    /// Collects all remaining `Utf8Sequence` items into a heap-allocated slice.
    /// Caller owns the returned slice and must free it with `allocator.free(...)`.
    pub fn collect(*_, allocator: std.mem.Allocator): ![]Utf8Sequence {
        let list: std.ArrayList(Utf8Sequence) = .empty;
        errdefer list.deinit(allocator);
        while (seq := _.next()) {
            try list.append(allocator, seq);
        }
        return try list.toOwnedSlice(allocator);
    }
}

/// Returns true if any `Utf8Sequence` in `seqs` matches a prefix of `bytes`.
pub fn matchesAny(seqs: []const Utf8Sequence, bytes: []const u8): bool {
    for (seq of seqs) {
        if (seq.matches(bytes)) {
            return true;
        }
    }
    return false;
}

/// Returns true if any `Utf8Sequence` in `seqs` matches `bytes` with exact length.
pub fn matchesAnyExact(seqs: []const Utf8Sequence, bytes: []const u8): bool {
    for (seq of seqs) {
        if (seq.matchesExact(bytes)) {
            return true;
        }
    }
    return false;
}
