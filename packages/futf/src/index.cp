// Source: crates.io/futf@0.1.5 (https://github.com/servo/futf, MIT OR Apache-2.0) | Upstream LOC: 246 -> CP LOC: 239 (97.2%)

/// Discriminant for `Meaning` variants.
pub enum MeaningKind {
    Whole,
    LeadSurrogate,
    TrailSurrogate,
    Prefix,
    Suffix,
}

/// Meaning of a complete or partial UTF-8 codepoint.
pub struct Meaning {
    pub kind: MeaningKind,
    pub scalar: u32,
    pub surrogate: u16,
    pub needed: usize,

    pub static fn whole(ch: u32): Meaning {
        return Meaning {
            kind: MeaningKind.Whole,
            scalar: ch,
            surrogate: 0,
            needed: 0,
        };
    }

    pub static fn leadSurrogate(index: u16): Meaning {
        return Meaning {
            kind: MeaningKind.LeadSurrogate,
            scalar: 0,
            surrogate: index,
            needed: 0,
        };
    }

    pub static fn trailSurrogate(index: u16): Meaning {
        return Meaning {
            kind: MeaningKind.TrailSurrogate,
            scalar: 0,
            surrogate: index,
            needed: 0,
        };
    }

    pub static fn prefix(needed_bytes: usize): Meaning {
        return Meaning {
            kind: MeaningKind.Prefix,
            scalar: 0,
            surrogate: 0,
            needed: needed_bytes,
        };
    }

    pub static fn suffix(): Meaning {
        return Meaning {
            kind: MeaningKind.Suffix,
            scalar: 0,
            surrogate: 0,
            needed: 0,
        };
    }

    pub fn isWhole(): bool {
        return _.kind == MeaningKind.Whole;
    }

    pub fn isLeadSurrogate(): bool {
        return _.kind == MeaningKind.LeadSurrogate;
    }

    pub fn isTrailSurrogate(): bool {
        return _.kind == MeaningKind.TrailSurrogate;
    }

    pub fn isPrefix(): bool {
        return _.kind == MeaningKind.Prefix;
    }

    pub fn isSuffix(): bool {
        return _.kind == MeaningKind.Suffix;
    }

    pub fn asChar(): u32? {
        if (_.kind == MeaningKind.Whole) return _.scalar;
        return null;
    }

    pub fn surrogateCodeUnit(): u16? {
        if (_.kind == MeaningKind.LeadSurrogate) return 0xD800 + _.surrogate;
        if (_.kind == MeaningKind.TrailSurrogate) return 0xDC00 + _.surrogate;
        return null;
    }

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
    pub bytes: []const u8,
    pub rewind: usize,
    pub meaning: Meaning,

    pub fn eq(other: Codepoint): bool {
        if (_.rewind != other.rewind || !_.meaning.eq(other.meaning) || _.bytes.len != other.bytes.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.bytes.len) : (i += 1) {
            if (_.bytes[i] != other.bytes[i]) return false;
        }
        return true;
    }
}

pub type CodePoint = Codepoint;

pub enum ByteKind {
    Ascii,
    Start,
    Cont,
}

/// Classification of a single UTF-8 byte.
pub struct ByteClass {
    pub kind: ByteKind,
    pub start_len: usize,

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
    for (b of buf) {
        if (c := ByteClass.classify(b)) {
            if (c.kind != ByteKind.Cont) return false;
        } else {
            return false;
        }
    }
    return true;
}

fn isValidUnicodeScalar(n: u32): bool {
    return n <= 0x10FFFF && !(n >= 0xD800 && n <= 0xDFFF);
}

/// Decode a syntactically valid 2-, 3-, or 4-byte UTF-8 sequence into a `Meaning`.
pub fn decode(buf: []const u8): Meaning? {
    if (buf.len < 2 || buf.len > 4) return null;
    let n: u32 = 0;
    if (buf.len == 2) {
        n = ((u32(buf[0] & 0b11111)) << 6) | u32(buf[1] & 0x3F);
        if (n < 0x80) return null;
    } else if (buf.len == 3) {
        n = ((u32(buf[0] & 0b1111)) << 12) | ((u32(buf[1] & 0x3F)) << 6) | u32(buf[2] & 0x3F);
        if (n <= 0x07FF) return null;
        if (n >= 0xD800 && n <= 0xDBFF) return Meaning.leadSurrogate((n as u16) - 0xD800);
        if (n >= 0xDC00 && n <= 0xDFFF) return Meaning.trailSurrogate((n as u16) - 0xDC00);
    } else {
        n = ((u32(buf[0] & 0b111)) << 18)
            | ((u32(buf[1] & 0x3F)) << 12)
            | ((u32(buf[2] & 0x3F)) << 6)
            | u32(buf[3] & 0x3F);
        if (n < 0x10000) return null;
    }
    if (!isValidUnicodeScalar(n)) return null;
    return Meaning.whole(n);
}

fn classifyFromStart(buf: []const u8, start: usize, idx: usize, n: usize, checked: usize): Codepoint? {
    const avail = buf.len - start;
    if (avail >= n) {
        const bytes = buf[start .. start + n];
        if (checked < n && !allCont(bytes[checked..n])) return null;
        const m = decode(bytes) ?? return null;
        return Codepoint { bytes: bytes, rewind: idx - start, meaning: m };
    }
    return Codepoint { bytes: buf[start .. start + avail], rewind: idx - start, meaning: Meaning.prefix(n - avail) };
}

/// Describes the UTF-8 codepoint containing the byte at index `idx` within `buf`.
pub fn classify(buf: []const u8, idx: usize): Codepoint? {
    if (idx >= buf.len) return null;

    const x = buf[idx];
    const cls = ByteClass.classify(x) ?? return null;

    if (cls.kind == ByteKind.Ascii) {
        return Codepoint { bytes: buf[idx .. idx + 1], rewind: 0, meaning: Meaning.whole(u32(x)) };
    }
    if (cls.kind == ByteKind.Start) {
        return classifyFromStart(buf, idx, idx, cls.start_len, 1);
    }

    let start: usize = idx;
    let checked: usize = 0;
    while (true) {
        if (start == 0) {
            return Codepoint { bytes: buf[0 .. idx + 1], rewind: idx, meaning: Meaning.suffix() };
        }
        start -= 1;
        checked += 1;
        const prev = ByteClass.classify(buf[start]) ?? return null;

        if (prev.kind == ByteKind.Start) {
            return classifyFromStart(buf, start, idx, prev.start_len, checked);
        }
        if (prev.kind != ByteKind.Cont) return null;
        if (idx - start >= 3) return null;
    }
    return null;
}
