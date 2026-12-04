// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// Compact borrowed-or-owned string type and CSS output writer buffers.

import { Vec } from "cap:collections";

/// Maximum length of a borrowed `CowRcStr` slice before switching to owned storage.
pub const COW_RC_STR_MAX_BORROWED_LEN: usize = 0x7FFF_FFFF_FFFF_FFFF;

/// Storage tag distinguishing a zero-copy borrowed slice from an owned heap buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CowRcStrKind: u8 {
    /// Zero-copy slice borrowing directly from the original CSS input string.
    Borrowed = 0,
    /// Owned heap-allocated UTF-8 byte sequence (created when unescaping escapes or NUL bytes).
    Owned = 1,
}

/// Ordering result returned by lexicographical string comparisons.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CssOrdering: i8 {
    /// Left operand is lexicographically less than right operand.
    Less = -1,
    /// Operands are equal.
    Equal = 0,
    /// Left operand is lexicographically greater than right operand.
    Greater = 1,
}

/// A string that is either shared/owned (heap-allocated) or borrowed from the CSS input.
///
/// Mirrors Rust `cssparser::CowRcStr<'a>`. When no CSS escape sequences or NUL bytes
/// are encountered during tokenization, `CowRcStr` borrows directly from the source
/// string with zero heap allocation. When unescaping is required, it stores an owned
/// UTF-8 buffer.
@[Clone, Debug]
pub struct CowRcStr {
    /// Whether this string is borrowed or owned.
    pub kind: CowRcStrKind,
    /// Borrowed slice when `kind == CowRcStrKind.Borrowed`.
    pub borrowed: string,
    /// Owned UTF-8 bytes when `kind == CowRcStrKind.Owned`.
    pub owned: Vec<u8>,

    /// Create an empty borrowed `CowRcStr`.
    pub static fn empty(): CowRcStr {
        return CowRcStr{
            kind: CowRcStrKind.Borrowed,
            borrowed: "",
            owned: Vec<u8>.new(),
        };
    }

    /// Create a borrowed `CowRcStr` referencing `s` without copying.
    pub static fn fromStr(s: string): CowRcStr {
        return CowRcStr{
            kind: CowRcStrKind.Borrowed,
            borrowed: s,
            owned: Vec<u8>.new(),
        };
    }

    /// Create a borrowed `CowRcStr` from a raw UTF-8 byte slice.
    pub static fn fromBytes(bytes: []const u8): CowRcStr {
        return CowRcStr{
            kind: CowRcStrKind.Borrowed,
            borrowed: bytes,
            owned: Vec<u8>.new(),
        };
    }

    /// Create an owned `CowRcStr` taking ownership of `owned_bytes`.
    pub static fn fromOwned(owned_bytes: Vec<u8>): CowRcStr {
        return CowRcStr{
            kind: CowRcStrKind.Owned,
            borrowed: "",
            owned: owned_bytes,
        };
    }

    /// Create an owned `CowRcStr` by copying `s` into a new heap buffer.
    pub static fn fromCopiedStr(s: string): CowRcStr {
        let buf = Vec<u8>.withCapacity(s.len);
        let i: usize = 0;
        while (i < s.len) {
            buf.push(s[i]);
            i += 1;
        }
        return CowRcStr{
            kind: CowRcStrKind.Owned,
            borrowed: "",
            owned: buf,
        };
    }

    /// Return the underlying UTF-8 bytes as a `string` slice.
    pub fn asStr(): string {
        if (_.kind == CowRcStrKind.Owned) {
            return _.owned.asSlice();
        }
        return _.borrowed;
    }

    /// Return the underlying UTF-8 bytes as a byte slice.
    pub fn asBytes(): []const u8 {
        if (_.kind == CowRcStrKind.Owned) {
            return _.owned.asSlice();
        }
        return _.borrowed;
    }

    /// Return the byte length of the string.
    pub fn len(): usize {
        if (_.kind == CowRcStrKind.Owned) {
            return _.owned.len;
        }
        return _.borrowed.len;
    }

    /// Return `true` if the string has zero length.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Return `true` if this `CowRcStr` borrows directly from input without owning heap memory.
    pub fn isBorrowed(): bool {
        return _.kind == CowRcStrKind.Borrowed;
    }

    /// Return `true` if this `CowRcStr` owns its heap buffer.
    pub fn isOwned(): bool {
        return _.kind == CowRcStrKind.Owned;
    }

    /// Return the byte at `index`, or `null` if out of bounds.
    pub fn byteAt(index: usize): u8? {
        const s = _.asStr();
        if (index >= s.len) {
            return null;
        }
        return s[index];
    }

    /// Return a sub-slice of the underlying string.
    pub fn slice(start: usize, end: usize): string {
        const s = _.asStr();
        const clamped_end = if (end > s.len) s.len else end;
        const clamped_start = if (start > clamped_end) clamped_end else start;
        return s[clamped_start..clamped_end];
    }

    /// Return a deep clone of this `CowRcStr`.
    pub fn cloneStr(): CowRcStr {
        if (_.kind == CowRcStrKind.Borrowed) {
            return CowRcStr.fromStr(_.borrowed);
        }
        return CowRcStr.fromCopiedStr(_.owned.asSlice());
    }

    /// Check exact byte-for-byte equality with a `string`.
    pub fn eqStr(other: string): bool {
        const a = _.asStr();
        if (a.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < a.len) {
            if (a[i] != other[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Check exact byte-for-byte equality with another `CowRcStr`.
    pub fn equals(other: CowRcStr): bool {
        return _.eqStr(other.asStr());
    }

    /// Check ASCII case-insensitive equality against `other`.
    pub fn eqIgnoreAsciiCase(other: string): bool {
        const a = _.asStr();
        if (a.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < a.len) {
            const ca = asciiLowerByte(a[i]);
            const cb = asciiLowerByte(other[i]);
            if (ca != cb) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Return `true` if this string starts with `prefix`.
    pub fn startsWith(prefix: string): bool {
        const s = _.asStr();
        if (prefix.len > s.len) {
            return false;
        }
        let i: usize = 0;
        while (i < prefix.len) {
            if (s[i] != prefix[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Return `true` if this string starts with `prefix` (ASCII case-insensitive).
    pub fn startsWithIgnoreAsciiCase(prefix: string): bool {
        const s = _.asStr();
        if (prefix.len > s.len) {
            return false;
        }
        let i: usize = 0;
        while (i < prefix.len) {
            if (asciiLowerByte(s[i]) != asciiLowerByte(prefix[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Return `true` if this string ends with `suffix`.
    pub fn endsWith(suffix: string): bool {
        const s = _.asStr();
        if (suffix.len > s.len) {
            return false;
        }
        const offset = s.len - suffix.len;
        let i: usize = 0;
        while (i < suffix.len) {
            if (s[offset + i] != suffix[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Strip `prefix` if present and return the remaining slice, or `null`.
    pub fn stripPrefix(prefix: string): string? {
        if (!_.startsWith(prefix)) {
            return null;
        }
        const s = _.asStr();
        return s[prefix.len..s.len];
    }

    /// Strip `suffix` if present and return the remaining slice, or `null`.
    pub fn stripSuffix(suffix: string): string? {
        if (!_.endsWith(suffix)) {
            return null;
        }
        const s = _.asStr();
        return s[0..s.len - suffix.len];
    }

    /// Lexicographically compare this string with `other`.
    pub fn cmpStr(other: string): CssOrdering {
        const a = _.asStr();
        const min_len = if (a.len < other.len) a.len else other.len;
        let i: usize = 0;
        while (i < min_len) {
            if (a[i] < other[i]) {
                return CssOrdering.Less;
            }
            if (a[i] > other[i]) {
                return CssOrdering.Greater;
            }
            i += 1;
        }
        if (a.len < other.len) {
            return CssOrdering.Less;
        }
        if (a.len > other.len) {
            return CssOrdering.Greater;
        }
        return CssOrdering.Equal;
    }

    /// Lexicographically compare this string with another `CowRcStr`.
    pub fn cmp(other: CowRcStr): CssOrdering {
        return _.cmpStr(other.asStr());
    }

    /// Compute a 64-bit FNV-1a hash of the string bytes.
    pub fn hash64(): u64 {
        const s = _.asStr();
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < s.len) {
            h = (h ^ (s[i] as u64)) *% 1099511628211;
            i += 1;
        }
        return h;
    }

    /// Compute an ASCII case-insensitive 64-bit FNV-1a hash of the string bytes.
    pub fn hash64IgnoreAsciiCase(): u64 {
        const s = _.asStr();
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < s.len) {
            h = (h ^ (asciiLowerByte(s[i]) as u64)) *% 1099511628211;
            i += 1;
        }
        return h;
    }
}

/// Convert a single ASCII uppercase byte (`A`..`Z`) to lowercase (`a`..`z`).
pub fn asciiLowerByte(b: u8): u8 {
    if (b >= 65 && b <= 90) {
        return b + 32;
    }
    return b;
}

/// Convert a single ASCII lowercase byte (`a`..`z`) to uppercase (`A`..`Z`).
pub fn asciiUpperByte(b: u8): u8 {
    if (b >= 97 && b <= 122) {
        return b - 32;
    }
    return b;
}

/// Return `true` if `b` is an ASCII uppercase letter (`A`..`Z`).
pub fn isAsciiUppercase(b: u8): bool {
    return b >= 65 && b <= 90;
}

/// Return `true` if `b` is an ASCII lowercase letter (`a`..`z`).
pub fn isAsciiLowercase(b: u8): bool {
    return b >= 97 && b <= 122;
}

/// Return `true` if `b` is an ASCII decimal digit (`0`..`9`).
pub fn isAsciiDigit(b: u8): bool {
    return b >= 48 && b <= 57;
}

/// Return `true` if `b` is an ASCII hexadecimal digit (`0`..`9`, `a`..`f`, `A`..`F`).
pub fn isAsciiHexDigit(b: u8): bool {
    return (b >= 48 && b <= 57) || (b >= 65 && b <= 70) || (b >= 97 && b <= 102);
}

/// Return `true` if `b` is a 7-bit ASCII byte (`0x00`..`0x7F`).
pub fn isAsciiByte(b: u8): bool {
    return b < 128;
}

/// Compare two strings for exact byte-for-byte equality.
pub fn strEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Compare two strings for ASCII case-insensitive equality.
pub fn strEqIgnoreAsciiCase(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLowerByte(a[i]) != asciiLowerByte(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return `true` if `s` starts with `prefix`.
pub fn strStartsWith(s: string, prefix: string): bool {
    if (prefix.len > s.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (s[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return `true` if `bytes` starts with `prefix`.
pub fn bytesStartsWith(bytes: []const u8, prefix: []const u8): bool {
    if (prefix.len > bytes.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (bytes[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return `true` if two byte slices are ASCII case-insensitively equal.
pub fn bytesEqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLowerByte(a[i]) != asciiLowerByte(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Dynamic growable UTF-8 output buffer used by CSS serialization routines.
pub struct CssBuffer {
    /// Underlying byte storage.
    pub bytes: Vec<u8>,

    /// Create an empty `CssBuffer`.
    pub static fn new(): CssBuffer {
        return CssBuffer{
            bytes: Vec<u8>.new(),
        };
    }

    /// Create an empty `CssBuffer` with pre-allocated capacity.
    pub static fn withCapacity(cap: usize): CssBuffer {
        return CssBuffer{
            bytes: Vec<u8>.withCapacity(cap),
        };
    }

    /// Append a `string` slice to the buffer.
    pub fn writeStr(*_, s: string): bool {
        let i: usize = 0;
        while (i < s.len) {
            _.bytes.push(s[i]);
            i += 1;
        }
        return true;
    }

    /// Append a single byte to the buffer.
    pub fn writeByte(*_, b: u8): bool {
        _.bytes.push(b);
        return true;
    }

    /// Append a Unicode scalar value (encoded as UTF-8) to the buffer.
    pub fn writeChar(*_, cp: u32): bool {
        if (cp <= 0x7F) {
            _.bytes.push(cp as u8);
            return true;
        }
        if (cp <= 0x7FF) {
            _.bytes.push((0xC0 | ((cp >> 6) & 0x1F)) as u8);
            _.bytes.push((0x80 | (cp & 0x3F)) as u8);
            return true;
        }
        if (cp <= 0xFFFF) {
            _.bytes.push((0xE0 | ((cp >> 12) & 0x0F)) as u8);
            _.bytes.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
            _.bytes.push((0x80 | (cp & 0x3F)) as u8);
            return true;
        }
        if (cp <= 0x10FFFF) {
            _.bytes.push((0xF0 | ((cp >> 18) & 0x07)) as u8);
            _.bytes.push((0x80 | ((cp >> 12) & 0x3F)) as u8);
            _.bytes.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
            _.bytes.push((0x80 | (cp & 0x3F)) as u8);
            return true;
        }
        // Invalid code point: write U+FFFD replacement character.
        _.bytes.push(0xEF);
        _.bytes.push(0xBF);
        _.bytes.push(0xBD);
        return true;
    }

    /// Return the accumulated content as a `string`.
    pub fn asStr(): string {
        return _.bytes.asSlice();
    }

    /// Return the number of bytes written.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Return `true` if no bytes have been written.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Clear all written bytes without releasing capacity.
    pub fn clear(*_) {
        _.bytes.clear();
    }
}

/// Encode a Unicode code point `cp` as UTF-8 and append it to `out`.
pub fn pushUtf8CodePoint(out: *Vec<u8>, cp: u32) {
    if (cp <= 0x7F) {
        out.push(cp as u8);
    } else if (cp <= 0x7FF) {
        out.push((0xC0 | ((cp >> 6) & 0x1F)) as u8);
        out.push((0x80 | (cp & 0x3F)) as u8);
    } else if (cp <= 0xFFFF) {
        out.push((0xE0 | ((cp >> 12) & 0x0F)) as u8);
        out.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
        out.push((0x80 | (cp & 0x3F)) as u8);
    } else if (cp <= 0x10FFFF) {
        out.push((0xF0 | ((cp >> 18) & 0x07)) as u8);
        out.push((0x80 | ((cp >> 12) & 0x3F)) as u8);
        out.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
        out.push((0x80 | (cp & 0x3F)) as u8);
    } else {
        out.push(0xEF);
        out.push(0xBF);
        out.push(0xBD);
    }
}

/// Decode one UTF-8 code point starting at `s[pos]`, returning `(code_point, byte_len)`.
pub fn decodeUtf8CharAt(s: string, pos: usize): [u32, usize] {
    if (pos >= s.len) {
        return [0xFFFD, 0];
    }
    const b0 = s[pos];
    if (b0 < 0x80) {
        return [b0 as u32, 1];
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.len) {
        const b1 = s[pos + 1];
        const cp = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
        return [cp, 2];
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        const cp = (((b0 & 0x0F) as u32) << 12) | (((b1 & 0x3F) as u32) << 6) | ((b2 & 0x3F) as u32);
        return [cp, 3];
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        const b3 = s[pos + 3];
        const cp = (((b0 & 0x07) as u32) << 18)
            | (((b1 & 0x3F) as u32) << 12)
            | (((b2 & 0x3F) as u32) << 6)
            | ((b3 & 0x3F) as u32);
        return [cp, 4];
    }
    return [0xFFFD, 1];
}

/// Return the number of UTF-16 code units needed to represent `cp` (1 or 2).
pub fn codePointLenUtf16(cp: u32): usize {
    if (cp >= 0x10000) {
        return 2;
    }
    return 1;
}

/// Return `true` if `cp` is a valid Unicode scalar value (not a surrogate and <= U+10FFFF).
pub fn isValidUnicodeScalar(cp: u32): bool {
    if (cp > 0x10FFFF) {
        return false;
    }
    if (cp >= 0xD800 && cp <= 0xDFFF) {
        return false;
    }
    return true;
}
