// Subtags (Language, Script, Region, Variant) for unic-langid (crates.io/unic-langid@0.9.6)
// Mirrors upstream `unic-langid-impl/src/subtags/*` and `src/parser/errors.rs`.

const std = @import("std");
import { isAlpha, isDigit, isAlnum, toLowerByte, toUpperByte } from "cap:ascii";

pub const ParserError = error{
    InvalidLanguage,
    InvalidSubtag,
};

pub const LanguageIdentifierError = error{
    InvalidLanguage,
    InvalidSubtag,
    OutOfMemory,
};

// ---------------------------------------------------------------------------
// Fixed-size Inline ASCII Subtag Storage (mirrors TinyStr4 / TinyStr8)
// ---------------------------------------------------------------------------

/// Packs up to 4 ASCII bytes (zero-padded) into a little-endian u32.
pub fn packU32Le(bytes: []const u8): u32 {
    let buf: [4]u8 = [0, 0, 0, 0];
    const n = if (bytes.len > 4) 4 else bytes.len;
    for (i of 0..n) {
        buf[i] = bytes[i];
    }
    return std.mem.readInt(u32, &buf, .little);
}

/// Packs up to 8 ASCII bytes (zero-padded) into a little-endian u64.
pub fn packU64Le(bytes: []const u8): u64 {
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const n = if (bytes.len > 8) 8 else bytes.len;
    for (i of 0..n) {
        buf[i] = bytes[i];
    }
    return std.mem.readInt(u64, &buf, .little);
}

/// Computes the length of a zero-padded fixed byte array.
fn fixedLen4(buf: [4]u8): u8 {
    let n: u8 = 0;
    for (i of 0..4) {
        if (buf[i] == 0) break;
        n += 1;
    }
    return n;
}

fn fixedLen8(buf: [8]u8): u8 {
    let n: u8 = 0;
    for (i of 0..8) {
        if (buf[i] == 0) break;
        n += 1;
    }
    return n;
}

// ---------------------------------------------------------------------------
// Language Subtag (2..=3 or 5..=8 ASCII alphabetic, canonical lowercase; "und" -> empty)
// ---------------------------------------------------------------------------

pub struct Language {
    bytes: [8]u8,
    len: u8,

    /// Default undetermined language ("und").
    pub static fn default(): Language {
        return Language{
            bytes: [0, 0, 0, 0, 0, 0, 0, 0],
            len: 0,
        };
    }

    /// Parses a `Language` subtag from raw bytes per UTS #35.
    pub static fn fromBytes(v: []const u8): ParserError!Language {
        const slen = v.len;
        if (slen < 2 || slen > 8 || slen == 4) {
            return ParserError.InvalidLanguage;
        }
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        for (i of 0..slen) {
            if (!isAlpha(v[i])) {
                return ParserError.InvalidLanguage;
            }
            buf[i] = toLowerByte(v[i]);
        }
        if (slen == 3 && buf[0] == 'u' && buf[1] == 'n' && buf[2] == 'd') {
            return Language.default();
        }
        return Language{
            bytes: buf,
            len: slen as u8,
        };
    }

    /// Parses a `Language` subtag from a UTF-8 string slice.
    pub static fn fromStr(s: []const u8): ParserError!Language {
        return try Language.fromBytes(s);
    }

    /// Parses an optional byte slice (`null` -> undetermined `"und"`).
    pub static fn tryFromOptional(opt: ([]const u8)?): ParserError!Language {
        if (v := opt) {
            return try Language.fromBytes(v);
        }
        return Language.default();
    }

    /// Reconstructs a `Language` from a raw little-endian `u64` (TinyStr8 layout).
    pub static fn fromRawUnchecked(raw: u64): Language {
        if (raw == 0) {
            return Language.default();
        }
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, &buf, raw, .little);
        return Language{
            bytes: buf,
            len: fixedLen8(buf),
        };
    }

    /// Returns the raw little-endian `u64` representation, or `null` if undetermined.
    pub fn toRaw(): u64? {
        if (_.len == 0) {
            return null;
        }
        const b = _.bytes;
        return std.mem.readInt(u64, &b, .little);
    }

    /// Returns the canonical string slice (`"und"` if empty).
    pub fn asStr(): []const u8 {
        if (_.len == 0) {
            return "und";
        }
        return _.bytes[0..(_.len as usize)];
    }

    /// Returns true if the language is undetermined (`"und"`).
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Resets the language back to undetermined (`"und"`).
    pub fn clear(*_) {
        _.bytes = [0, 0, 0, 0, 0, 0, 0, 0];
        _.len = 0;
    }

    /// Exact equality against another `Language`.
    pub fn eql(other: Language): bool {
        if (_.len != other.len) return false;
        for (i of 0..(_.len as usize)) {
            if (_.bytes[i] != other.bytes[i]) return false;
        }
        return true;
    }

    /// Exact equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison against another `Language`.
    pub fn order(other: Language): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }

    /// Wildcard-aware matching per UTS #35.
    pub fn matches(other: Language, self_as_range: bool, other_as_range: bool): bool {
        return (self_as_range && _.len == 0) || (other_as_range && other.len == 0) || _.eql(other);
    }
}

// ---------------------------------------------------------------------------
// Script Subtag (4 ASCII alphabetic, canonical Titlecase, e.g. "Latn")
// ---------------------------------------------------------------------------

pub struct Script {
    bytes: [4]u8,

    /// Parses a `Script` subtag from raw bytes.
    pub static fn fromBytes(v: []const u8): ParserError!Script {
        if (v.len != 4) {
            return ParserError.InvalidSubtag;
        }
        let buf: [4]u8 = [0, 0, 0, 0];
        for (i of 0..4) {
            if (!isAlpha(v[i])) {
                return ParserError.InvalidSubtag;
            }
            buf[i] = if (i == 0) toUpperByte(v[i]) else toLowerByte(v[i]);
        }
        return Script{ bytes: buf };
    }

    /// Parses a `Script` subtag from a string slice.
    pub static fn fromStr(s: []const u8): ParserError!Script {
        return try Script.fromBytes(s);
    }

    /// Reconstructs a `Script` from a raw little-endian `u32` (TinyStr4 layout).
    pub static fn fromRawUnchecked(raw: u32): Script {
        let buf: [4]u8 = [0, 0, 0, 0];
        std.mem.writeInt(u32, &buf, raw, .little);
        return Script{ bytes: buf };
    }

    /// Returns the raw little-endian `u32` representation.
    pub fn toRaw(): u32 {
        const b = _.bytes;
        return std.mem.readInt(u32, &b, .little);
    }

    /// Returns the canonical 4-byte string slice.
    pub fn asStr(): []const u8 {
        return _.bytes[0..4];
    }

    /// Exact equality against another `Script`.
    pub fn eql(other: Script): bool {
        return _.toRaw() == other.toRaw();
    }

    /// Exact equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn order(other: Script): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }
}

// ---------------------------------------------------------------------------
// Region Subtag (2 ASCII alpha UPPERCASE or 3 ASCII digits, e.g. "US", "419")
// ---------------------------------------------------------------------------

pub struct Region {
    bytes: [4]u8,
    len: u8,

    /// Parses a `Region` subtag from raw bytes.
    pub static fn fromBytes(v: []const u8): ParserError!Region {
        if (v.len == 2) {
            if (!isAlpha(v[0]) || !isAlpha(v[1])) {
                return ParserError.InvalidSubtag;
            }
            return Region{
                bytes: [toUpperByte(v[0]), toUpperByte(v[1]), 0, 0],
                len: 2,
            };
        }
        if (v.len == 3) {
            if (!isDigit(v[0]) || !isDigit(v[1]) || !isDigit(v[2])) {
                return ParserError.InvalidSubtag;
            }
            return Region{
                bytes: [v[0], v[1], v[2], 0],
                len: 3,
            };
        }
        return ParserError.InvalidSubtag;
    }

    /// Parses a `Region` subtag from a string slice.
    pub static fn fromStr(s: []const u8): ParserError!Region {
        return try Region.fromBytes(s);
    }

    /// Reconstructs a `Region` from a raw little-endian `u32` (TinyStr4 layout).
    pub static fn fromRawUnchecked(raw: u32): Region {
        let buf: [4]u8 = [0, 0, 0, 0];
        std.mem.writeInt(u32, &buf, raw, .little);
        return Region{
            bytes: buf,
            len: fixedLen4(buf),
        };
    }

    /// Returns the raw little-endian `u32` representation.
    pub fn toRaw(): u32 {
        const b = _.bytes;
        return std.mem.readInt(u32, &b, .little);
    }

    /// Returns the canonical string slice.
    pub fn asStr(): []const u8 {
        return _.bytes[0..(_.len as usize)];
    }

    /// Exact equality against another `Region`.
    pub fn eql(other: Region): bool {
        return _.len == other.len && _.toRaw() == other.toRaw();
    }

    /// Exact equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn order(other: Region): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }
}

// ---------------------------------------------------------------------------
// Variant Subtag (5..=8 alnum OR 4 chars starting with digit + 3 alnum, lowercase)
// ---------------------------------------------------------------------------

pub struct Variant {
    bytes: [8]u8,
    len: u8,

    /// Parses a `Variant` subtag from raw bytes per UTS #35.
    pub static fn fromBytes(v: []const u8): ParserError!Variant {
        const slen = v.len;
        if (slen < 4 || slen > 8) {
            return ParserError.InvalidSubtag;
        }
        if (slen == 4) {
            if (!isDigit(v[0])) {
                return ParserError.InvalidSubtag;
            }
            for (i of 1..4) {
                if (!isAlnum(v[i])) {
                    return ParserError.InvalidSubtag;
                }
            }
        } else {
            for (i of 0..slen) {
                if (!isAlnum(v[i])) {
                    return ParserError.InvalidSubtag;
                }
            }
        }
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        for (i of 0..slen) {
            buf[i] = toLowerByte(v[i]);
        }
        return Variant{
            bytes: buf,
            len: slen as u8,
        };
    }

    /// Parses a `Variant` subtag from a string slice.
    pub static fn fromStr(s: []const u8): ParserError!Variant {
        return try Variant.fromBytes(s);
    }

    /// Reconstructs a `Variant` from a raw little-endian `u64` (TinyStr8 layout).
    pub static fn fromRawUnchecked(raw: u64): Variant {
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, &buf, raw, .little);
        return Variant{
            bytes: buf,
            len: fixedLen8(buf),
        };
    }

    /// Returns the raw little-endian `u64` representation.
    pub fn toRaw(): u64 {
        const b = _.bytes;
        return std.mem.readInt(u64, &b, .little);
    }

    /// Returns the canonical lowercase string slice.
    pub fn asStr(): []const u8 {
        return _.bytes[0..(_.len as usize)];
    }

    /// Exact equality against another `Variant`.
    pub fn eql(other: Variant): bool {
        return _.len == other.len && _.toRaw() == other.toRaw();
    }

    /// Exact equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn order(other: Variant): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }
}
