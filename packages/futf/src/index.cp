// Source: crates.io/futf@0.1.5 (https://github.com/servo/futf, MIT OR Apache-2.0) | Upstream LOC: 246 -> CP LOC: 379 (154.1%)
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// http://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or http://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.
//
// Pure-CP 1:1 port of Servo's `futf` crate: handling fragments of UTF-8,
// including CESU-8 / WTF-8 surrogate code units, incomplete prefixes at the
// end of a buffer, and incomplete suffixes at the start of a buffer.

/// Discriminant for `Meaning` variants.
pub enum MeaningKind {
    /// We found a whole Unicode scalar value.
    Whole,
    /// We found a UTF-16 leading surrogate code unit (`U+D800`..=`U+DBFF`).
    LeadSurrogate,
    /// We found a UTF-16 trailing surrogate code unit (`U+DC00`..=`U+DFFF`).
    TrailSurrogate,
    /// We found only a prefix of a codepoint before the buffer ended.
    Prefix,
    /// We found only a suffix of a codepoint before running off the start of the buffer.
    Suffix,
}

/// Meaning of a complete or partial UTF-8 codepoint.
///
/// Not all checking is performed eagerly. That is, a codepoint `Prefix` or
/// `Suffix` may in reality have no valid completion.
pub struct Meaning {
    /// Variant kind.
    pub kind: MeaningKind,
    /// Scalar value (`u32`, valid Unicode scalar) when `kind == MeaningKind.Whole`.
    pub scalar: u32,
    /// 10-bit surrogate index (`0..=0x03FF`) when `kind` is `LeadSurrogate` or `TrailSurrogate`.
    pub surrogate: u16,
    /// Number of additional bytes needed when `kind == MeaningKind.Prefix`.
    pub needed: usize,

    /// Construct `Meaning::Whole(ch)`.
    pub static fn whole(ch: u32): Meaning {
        return Meaning {
            kind: MeaningKind.Whole,
            scalar: ch,
            surrogate: 0,
            needed: 0,
        };
    }

    /// Construct `Meaning::LeadSurrogate(index)`.
    ///
    /// `index` is the code unit's 10-bit offset within `U+D800..=U+DBFF`.
    pub static fn leadSurrogate(index: u16): Meaning {
        return Meaning {
            kind: MeaningKind.LeadSurrogate,
            scalar: 0,
            surrogate: index,
            needed: 0,
        };
    }

    /// Construct `Meaning::TrailSurrogate(index)`.
    ///
    /// `index` is the code unit's 10-bit offset within `U+DC00..=U+DFFF`.
    pub static fn trailSurrogate(index: u16): Meaning {
        return Meaning {
            kind: MeaningKind.TrailSurrogate,
            scalar: 0,
            surrogate: index,
            needed: 0,
        };
    }

    /// Construct `Meaning::Prefix(needed_bytes)`.
    pub static fn prefix(needed_bytes: usize): Meaning {
        return Meaning {
            kind: MeaningKind.Prefix,
            scalar: 0,
            surrogate: 0,
            needed: needed_bytes,
        };
    }

    /// Construct `Meaning::Suffix`.
    pub static fn suffix(): Meaning {
        return Meaning {
            kind: MeaningKind.Suffix,
            scalar: 0,
            surrogate: 0,
            needed: 0,
        };
    }

    /// Returns `true` if this meaning represents a complete Unicode scalar value.
    pub fn isWhole(): bool {
        return _.kind == MeaningKind.Whole;
    }

    /// Returns `true` if this meaning represents a UTF-16 lead surrogate (`U+D800..=U+DBFF`).
    pub fn isLeadSurrogate(): bool {
        return _.kind == MeaningKind.LeadSurrogate;
    }

    /// Returns `true` if this meaning represents a UTF-16 trail surrogate (`U+DC00..=U+DFFF`).
    pub fn isTrailSurrogate(): bool {
        return _.kind == MeaningKind.TrailSurrogate;
    }

    /// Returns `true` if this meaning represents a prefix truncated by end-of-buffer.
    pub fn isPrefix(): bool {
        return _.kind == MeaningKind.Prefix;
    }

    /// Returns `true` if this meaning represents a suffix truncated by start-of-buffer.
    pub fn isSuffix(): bool {
        return _.kind == MeaningKind.Suffix;
    }

    /// Returns the decoded Unicode scalar value if `Whole`, otherwise `null`.
    pub fn asChar(): u32? {
        if (_.kind == MeaningKind.Whole) {
            return _.scalar;
        }
        return null;
    }

    /// Returns the full UTF-16 surrogate code unit (`0xD800..=0xDFFF`) if surrogate, else `null`.
    pub fn surrogateCodeUnit(): u16? {
        if (_.kind == MeaningKind.LeadSurrogate) {
            return 0xD800 + _.surrogate;
        }
        if (_.kind == MeaningKind.TrailSurrogate) {
            return 0xDC00 + _.surrogate;
        }
        return null;
    }

    /// Structural equality check matching Rust `PartialEq` for `Meaning`.
    pub fn eq(other: Meaning): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == MeaningKind.Whole) return _.scalar == other.scalar;
        if (_.kind == MeaningKind.LeadSurrogate || _.kind == MeaningKind.TrailSurrogate) {
            return _.surrogate == other.surrogate;
        }
        if (_.kind == MeaningKind.Prefix) return _.needed == other.needed;
        return true;
    }
}

/// Represents a complete or partial UTF-8 codepoint.
pub struct Codepoint {
    /// The bytes that make up the partial or full codepoint.
    ///
    /// For a `Suffix` this depends on `idx`. We don't scan forward
    /// for additional continuation bytes after the reverse scan
    /// failed to locate a multibyte sequence start.
    pub bytes: []const u8,

    /// Start of the codepoint in the buffer, expressed as an offset
    /// back from `idx`.
    pub rewind: usize,

    /// Meaning of the partial or full codepoint.
    pub meaning: Meaning,

    /// Structural equality check matching Rust `PartialEq` for `Codepoint`.
    pub fn eq(other: Codepoint): bool {
        if (_.rewind != other.rewind) return false;
        if (!_.meaning.eq(other.meaning)) return false;
        if (_.bytes.len != other.bytes.len) return false;
        let i: usize = 0;
        while (i < _.bytes.len) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }
}

/// CamelCase alias for `Codepoint`.
pub type CodePoint = Codepoint;

/// Internal UTF-8 byte classification kind.
pub enum ByteKind {
    Ascii,
    Start,
    Cont,
}

/// Internal classification of a single UTF-8 byte.
pub struct ByteClass {
    pub kind: ByteKind,
    /// Expected sequence length (`2`, `3`, or `4`) when `kind == ByteKind.Start`.
    pub start_len: usize,

    /// Classify a single byte into ASCII, multi-byte Start(2|3|4), Cont, or invalid (`null`).
    pub static fn classify(x: u8): ByteClass? {
        const top = x & 0xC0;
        if (top == 0xC0) {
            if ((x & 0b11111_000) == 0b11110_000) {
                return ByteClass { kind: ByteKind.Start, start_len: 4 };
            }
            if ((x & 0b1111_0000) == 0b1110_0000) {
                return ByteClass { kind: ByteKind.Start, start_len: 3 };
            }
            if ((x & 0b111_00000) == 0b110_00000) {
                return ByteClass { kind: ByteKind.Start, start_len: 2 };
            }
            return null;
        }
        if (top == 0x80) {
            return ByteClass { kind: ByteKind.Cont, start_len: 0 };
        }
        return ByteClass { kind: ByteKind.Ascii, start_len: 1 };
    }
}

/// Returns `true` if every byte in `buf` is a UTF-8 continuation byte (`0x80..=0xBF`).
pub fn allCont(buf: []const u8): bool {
    let i: usize = 0;
    while (i < buf.len) {
        const cls = ByteClass.classify(buf[i]);
        if (c := cls) {
            if (c.kind != ByteKind.Cont) return false;
        } else {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Check whether `n` is a valid Unicode scalar value (excluding surrogates and `> U+10FFFF`).
fn isValidUnicodeScalar(n: u32): bool {
    if (n > 0x10FFFF) return false;
    if (n >= 0xD800 && n <= 0xDFFF) return false;
    return true;
}

/// Decode a syntactically valid 2-, 3-, or 4-byte UTF-8 sequence into a `Meaning`.
///
/// Assumes `buf` has length `2..=4`, a valid leading byte, and the matching number
/// of continuation bytes. Rejects overlong encodings and values above `U+10FFFF`,
/// while classifying `U+D800..=U+DBFF` as `LeadSurrogate` and `U+DC00..=U+DFFF`
/// as `TrailSurrogate`.
pub fn decode(buf: []const u8): Meaning? {
    if (buf.len < 2 || buf.len > 4) return null;
    let n: u32 = 0;
    if (buf.len == 2) {
        n = ((u32(buf[0] & 0b11111)) << 6) | u32(buf[1] & 0x3F);
        if (n < 0x80) return null; // Overlong
    } else if (buf.len == 3) {
        n = ((u32(buf[0] & 0b1111)) << 12)
            | ((u32(buf[1] & 0x3F)) << 6)
            | u32(buf[2] & 0x3F);
        if (n <= 0x07FF) return null; // Overlong
        if (n >= 0xD800 && n <= 0xDBFF) {
            return Meaning.leadSurrogate((n as u16) - 0xD800);
        }
        if (n >= 0xDC00 && n <= 0xDFFF) {
            return Meaning.trailSurrogate((n as u16) - 0xDC00);
        }
    } else if (buf.len == 4) {
        n = ((u32(buf[0] & 0b111)) << 18)
            | ((u32(buf[1] & 0x3F)) << 12)
            | ((u32(buf[2] & 0x3F)) << 6)
            | u32(buf[3] & 0x3F);
        if (n < 0x10000) return null; // Overlong
    } else {
        return null;
    }

    if (!isValidUnicodeScalar(n)) return null;
    return Meaning.whole(n);
}

/// Describes the UTF-8 codepoint containing the byte at index `idx` within `buf`.
///
/// Returns `null` if `idx` is out of range, or if `buf` contains invalid UTF-8
/// in the vicinity of `idx`.
pub fn classify(buf: []const u8, idx: usize): Codepoint? {
    if (idx >= buf.len) {
        return null;
    }

    const x = buf[idx];
    const cls_opt = ByteClass.classify(x);
    if (cls_opt == null) return null;
    const cls = cls_opt.?;

    if (cls.kind == ByteKind.Ascii) {
        return Codepoint {
            bytes: buf[idx .. idx + 1],
            rewind: 0,
            meaning: Meaning.whole(u32(x)),
        };
    }

    if (cls.kind == ByteKind.Start) {
        const n = cls.start_len;
        const avail = buf.len - idx;
        if (avail >= n) {
            const bytes = buf[idx .. idx + n];
            if (!allCont(bytes[1..n])) {
                return null;
            }
            const m_opt = decode(bytes);
            if (m_opt == null) return null;
            return Codepoint {
                bytes: bytes,
                rewind: 0,
                meaning: m_opt.?,
            };
        } else {
            return Codepoint {
                bytes: buf[idx .. idx + avail],
                rewind: 0,
                meaning: Meaning.prefix(n - avail),
            };
        }
    }

    // ByteKind.Cont: scan backwards up to 3 bytes to locate the Start byte.
    let start: usize = idx;
    let checked: usize = 0;
    while (true) {
        if (start == 0) {
            // Fell off the beginning of the buffer.
            return Codepoint {
                bytes: buf[0 .. idx + 1],
                rewind: idx,
                meaning: Meaning.suffix(),
            };
        }

        start -= 1;
        checked += 1;
        const prev_opt = ByteClass.classify(buf[start]);
        if (prev_opt == null) return null;
        const prev = prev_opt.?;

        if (prev.kind == ByteKind.Cont) {
            // Keep scanning backwards.
        } else if (prev.kind == ByteKind.Start) {
            const n = prev.start_len;
            const avail = buf.len - start;
            if (avail >= n) {
                const bytes = buf[start .. start + n];
                if (checked < n) {
                    if (!allCont(bytes[checked..n])) {
                        return null;
                    }
                }
                const m_opt = decode(bytes);
                if (m_opt == null) return null;
                return Codepoint {
                    bytes: bytes,
                    rewind: idx - start,
                    meaning: m_opt.?,
                };
            } else {
                return Codepoint {
                    bytes: buf[start .. start + avail],
                    rewind: idx - start,
                    meaning: Meaning.prefix(n - avail),
                };
            }
        } else {
            return null;
        }

        if (idx - start >= 3) {
            // Looked at 3 bytes before a continuation byte and didn't find a start byte.
            return null;
        }
    }
    return null;
}
