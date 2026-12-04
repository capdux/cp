// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Converts ranges of Unicode scalar values to equivalent ranges of UTF-8 bytes.
///
/// This module is useful for constructing byte-based automatons that need to
/// embed UTF-8 decoding. The most common use of this module is in conjunction
/// with `hir::ClassUnicodeRange`.
///
/// For example, the Basic Multilingual Plane `[0000-FFFF]` produces:
/// - `[00-7F]`
/// - `[C2-DF][80-BF]`
/// - `[E0][A0-BF][80-BF]`
/// - `[E1-EC][80-BF][80-BF]`
/// - `[ED][80-9F][80-BF]`
/// - `[EE-EF][80-BF][80-BF]`
///
/// Surrogate codepoints (`0xD800..=0xDFFF`) are automatically excluded.
/// 1:1 port of upstream `regex_syntax::utf8`.

import { utf8Encode } from "./debug.cp";

const MAX_UTF8_BYTES: usize = 4;

/// A single inclusive range of UTF-8 bytes.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Utf8Range {
    /// Start of byte range (inclusive).
    pub start: u8,
    /// End of byte range (inclusive).
    pub end: u8,

    /// Creates a new byte range `[start, end]`.
    pub static fn new(start: u8, end: u8): Utf8Range {
        return Utf8Range { start: start, end: end };
    }

    /// Returns `true` if and only if the given byte `b` is in this range.
    pub fn matches(b: u8): bool {
        return _.start <= b && b <= _.end;
    }
}

/// `Utf8Sequence` represents a sequence of `1..=4` byte ranges.
///
/// To match a `Utf8Sequence`, a candidate byte sequence must match each
/// successive range. For example, for `[C2-DF][80-BF]`, the byte sequence
/// `\xDD\x61` does not match because `0x61 < 0x80`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Utf8Sequence {
    /// Length of the sequence (`1..=4`).
    pub count: u8,
    /// Storage for up to 4 byte ranges.
    pub ranges: [4]Utf8Range,

    /// Creates a 1-byte `Utf8Sequence`.
    pub static fn one(r0: Utf8Range): Utf8Sequence {
        let z = Utf8Range { start: 0, end: 0 };
        const arr: [4]Utf8Range = [r0, z, z, z];
        return Utf8Sequence { count: 1, ranges: arr };
    }

    /// Creates a 2-byte `Utf8Sequence`.
    pub static fn two(r0: Utf8Range, r1: Utf8Range): Utf8Sequence {
        let z = Utf8Range { start: 0, end: 0 };
        const arr: [4]Utf8Range = [r0, r1, z, z];
        return Utf8Sequence { count: 2, ranges: arr };
    }

    /// Creates a 3-byte `Utf8Sequence`.
    pub static fn three(r0: Utf8Range, r1: Utf8Range, r2: Utf8Range): Utf8Sequence {
        let z = Utf8Range { start: 0, end: 0 };
        const arr: [4]Utf8Range = [r0, r1, r2, z];
        return Utf8Sequence { count: 3, ranges: arr };
    }

    /// Creates a 4-byte `Utf8Sequence`.
    pub static fn four(r0: Utf8Range, r1: Utf8Range, r2: Utf8Range, r3: Utf8Range): Utf8Sequence {
        const arr: [4]Utf8Range = [r0, r1, r2, r3];
        return Utf8Sequence { count: 4, ranges: arr };
    }

    /// Creates a new UTF-8 sequence from the encoded bytes of a scalar value range.
    /// Assumes `start.len == end.len` and length is in `1..=4`.
    pub static fn fromEncodedRange(start: []const u8, end: []const u8): Utf8Sequence {
        if (start.len == 1) {
            return Utf8Sequence.one(Utf8Range.new(start[0], end[0]));
        }
        if (start.len == 2) {
            return Utf8Sequence.two(
                Utf8Range.new(start[0], end[0]),
                Utf8Range.new(start[1], end[1]),
            );
        }
        if (start.len == 3) {
            return Utf8Sequence.three(
                Utf8Range.new(start[0], end[0]),
                Utf8Range.new(start[1], end[1]),
                Utf8Range.new(start[2], end[2]),
            );
        }
        return Utf8Sequence.four(
            Utf8Range.new(start[0], end[0]),
            Utf8Range.new(start[1], end[1]),
            Utf8Range.new(start[2], end[2]),
            Utf8Range.new(start[3], end[3]),
        );
    }

    /// Returns the underlying sequence of byte ranges as a slice.
    pub fn asSlice(): []const Utf8Range {
        return _.ranges[0..(_.count as usize)];
    }

    /// Returns the number of byte ranges in this sequence (`1..=4`).
    pub fn len(): usize {
        return _.count as usize;
    }

    /// Reverses the ranges in this sequence in place.
    /// Useful when constructing a UTF-8 automaton to match character classes in reverse.
    pub fn reverse(*_) {
        if (_.count == 2) {
            let tmp = _.ranges[0];
            _.ranges[0] = _.ranges[1];
            _.ranges[1] = tmp;
        } else if (_.count == 3) {
            let tmp = _.ranges[0];
            _.ranges[0] = _.ranges[2];
            _.ranges[2] = tmp;
        } else if (_.count == 4) {
            let t0 = _.ranges[0];
            _.ranges[0] = _.ranges[3];
            _.ranges[3] = t0;
            let t1 = _.ranges[1];
            _.ranges[1] = _.ranges[2];
            _.ranges[2] = t1;
        }
    }

    /// Returns `true` if and only if a prefix of `bytes` matches this sequence of byte ranges.
    pub fn matches(bytes: []const u8): bool {
        let n = _.count as usize;
        if (bytes.len < n) {
            return false;
        }
        let i: usize = 0;
        while (i < n) {
            if (!_.ranges[i].matches(bytes[i])) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }
}

/// Internal inclusive Unicode scalar range used by `Utf8Sequences`.
@[Copy, Clone, PartialEq, Eq, Debug]
struct ScalarRange {
    start: u32,
    end: u32,

    /// Returns `true` if `start <= end`.
    fn isValid(): bool {
        return _.start <= _.end;
    }

    /// Returns `true` if the range is strictly ASCII (`end <= 0x7F`).
    fn isAscii(): bool {
        return _.isValid() && _.end <= 0x7F;
    }

    /// Returns this range as a single `Utf8Range` if strictly ASCII.
    fn asAscii(): Utf8Range? {
        if (_.isAscii()) {
            return Utf8Range.new(_.start as u8, _.end as u8);
        }
        return null;
    }

    /// Encodes `start` and `end` as UTF-8 into `start_buf` and `end_buf`, returning byte length.
    fn encode(start_buf: []u8, end_buf: []u8): usize {
        let n1 = utf8Encode(_.start, start_buf);
        let _n2 = utf8Encode(_.end, end_buf);
        return n1;
    }
}

fn maxScalarValue(nbytes: usize): u32 {
    if (nbytes == 1) { return 0x007F; }
    if (nbytes == 2) { return 0x07FF; }
    if (nbytes == 3) { return 0xFFFF; }
    return 0x10FFFF;
}

/// An iterator over ranges of matching UTF-8 byte sequences.
///
/// The iteration represents an alternation of comprehensive byte sequences
/// that match precisely the set of UTF-8 encoded scalar values in `[start, end]`.
/// Each sequence matches a disjoint set of byte sequences and excludes surrogates.
@[Copy, Clone, Debug]
pub struct Utf8Sequences {
    range_stack: [32]ScalarRange,
    stack_len: usize,

    /// Creates a new iterator over UTF-8 byte ranges for the scalar value range `[start, end]`.
    pub static fn new(start: u32, end: u32): Utf8Sequences {
        let empty = ScalarRange { start: 0, end: 0 };
        let stack: [32]ScalarRange = [
            ScalarRange { start: start, end: end },
            empty, empty, empty, empty, empty, empty, empty,
            empty, empty, empty, empty, empty, empty, empty, empty,
            empty, empty, empty, empty, empty, empty, empty, empty,
            empty, empty, empty, empty, empty, empty, empty, empty,
        ];
        return Utf8Sequences { range_stack: stack, stack_len: 1 };
    }

    /// Resets the scalar value range, clearing any existing iteration state.
    pub fn reset(*_, start: u32, end: u32) {
        _.stack_len = 0;
        _.push(start, end);
    }

    fn push(*_, start: u32, end: u32) {
        if (_.stack_len < 32) {
            _.range_stack[_.stack_len] = ScalarRange { start: start, end: end };
            _.stack_len = _.stack_len + 1;
        }
    }

    /// Advances the iterator and returns the next `Utf8Sequence`, or `null` when exhausted.
    pub fn next(*_): Utf8Sequence? {
        while (_.stack_len > 0) {
            _.stack_len = _.stack_len - 1;
            let r = _.range_stack[_.stack_len];

            while (true) {
                // Split around surrogate range [0xD800..=0xDFFF]
                if (r.start < 0xE000 && r.end > 0xD7FF) {
                    _.push(0xE000, r.end);
                    r.end = 0xD7FF;
                    continue;
                }
                if (!r.isValid()) {
                    break;
                }
                // Split across UTF-8 byte-length boundaries
                let split_len = false;
                let i: usize = 1;
                while (i < MAX_UTF8_BYTES) {
                    let max_val = maxScalarValue(i);
                    if (r.start <= max_val && max_val < r.end) {
                        _.push(max_val + 1, r.end);
                        r.end = max_val;
                        split_len = true;
                        break;
                    }
                    i = i + 1;
                }
                if (split_len) {
                    continue;
                }
                let ascii = r.asAscii();
                if (ascii != null) {
                    return Utf8Sequence.one(ascii.?);
                }
                // Align lower/upper continuation byte boundaries
                let split_align = false;
                let j: usize = 1;
                while (j < MAX_UTF8_BYTES) {
                    let shift: u5 = (6 * j) as u5;
                    let m: u32 = (((1 as u32) << shift) - 1);
                    let inv_m: u32 = 0xFFFFFFFF ^ m;
                    if ((r.start & inv_m) != (r.end & inv_m)) {
                        if ((r.start & m) != 0) {
                            _.push((r.start | m) + 1, r.end);
                            r.end = r.start | m;
                            split_align = true;
                            break;
                        }
                        if ((r.end & m) != m) {
                            _.push(r.end & inv_m, r.end);
                            r.end = (r.end & inv_m) - 1;
                            split_align = true;
                            break;
                        }
                    }
                    j = j + 1;
                }
                if (split_align) {
                    continue;
                }
                let start_buf: [4]u8 = [0, 0, 0, 0];
                let end_buf: [4]u8 = [0, 0, 0, 0];
                let n = r.encode(start_buf[0..4], end_buf[0..4]);
                return Utf8Sequence.fromEncodedRange(start_buf[0..n], end_buf[0..n]);
            }
        }
        return null;
    }
}

/// Collects all `Utf8Sequence`s for the scalar value range `[start, end]` into `out`,
/// returning the number of sequences written.
pub fn collectUtf8Sequences(start: u32, end: u32, out: []Utf8Sequence): usize {
    let it = Utf8Sequences.new(start, end);
    let count: usize = 0;
    while (count < out.len) {
        let next_seq = it.next();
        if (next_seq == null) {
            break;
        }
        out[count] = next_seq.?;
        count = count + 1;
    }
    return count;
}

/// Tests whether `bytes` matches any `Utf8Sequence` in `seqs`.
pub fn utf8SequencesMatch(seqs: []const Utf8Sequence, bytes: []const u8): bool {
    let i: usize = 0;
    while (i < seqs.len) {
        if (seqs[i].matches(bytes)) {
            return true;
        }
        i = i + 1;
    }
    return false;
}

/// Formats a `Utf8Range` as `[HH]` or `[HH-HH]` into `out`, returning bytes written.
pub fn formatUtf8Range(r: Utf8Range, out: []u8): usize {
    if (r.start == r.end) {
        if (out.len < 4) { return 0; }
        out[0] = 0x5B;
        out[1] = utf8HexUpper((r.start >> 4) & 0xF);
        out[2] = utf8HexUpper(r.start & 0xF);
        out[3] = 0x5D;
        return 4;
    }
    if (out.len < 7) { return 0; }
    out[0] = 0x5B;
    out[1] = utf8HexUpper((r.start >> 4) & 0xF);
    out[2] = utf8HexUpper(r.start & 0xF);
    out[3] = 0x2D;
    out[4] = utf8HexUpper((r.end >> 4) & 0xF);
    out[5] = utf8HexUpper(r.end & 0xF);
    out[6] = 0x5D;
    return 7;
}

/// Formats a `Utf8Sequence` as concatenated `[HH-HH]` ranges into `out`, returning bytes written.
pub fn formatUtf8Sequence(seq: Utf8Sequence, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    let n = seq.count as usize;
    while (i < n && pos < out.len) {
        let w = formatUtf8Range(seq.ranges[i], out[pos..out.len]);
        pos = pos + w;
        i = i + 1;
    }
    return pos;
}

fn utf8HexUpper(v: u8): u8 {
    if (v < 10) { return 0x30 + v; }
    return 0x41 + (v - 10);
}
