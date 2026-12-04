// Source: crates.io/tinystr (https://github.com/unicode-org/icu4x)
// packages/tinystr/src/int_ops.cp
// SWAR bitmasking operations on aligned integers (Aligned4 / Aligned8) and 16-lane SIMD (Aligned16).
// 1:1 parity with ICU4X tinystr v0.8.3 `src/int_ops.rs`.

import { AsciiByte, asciiByteToU8, toAsciiByteArray4, toAsciiByteArray8 } from "./asciibyte.cp";

type TsVec16 = @Vector(16, u8);

/// Returns `true` on little-endian targets (runtime/comptime portable check).
pub fn isLittleEndian(): bool {
    const v: u16 = 0x0001;
    const bytes: [2]u8 = @bitCast(v);
    return bytes[0] == (1 as u8);
}

/// Counts leading zero bits in a `u32`.
fn clz32(x: u32): u32 {
    return @clz(x) as u32;
}

/// Counts trailing zero bits in a `u32`.
fn ctz32(x: u32): u32 {
    return @ctz(x) as u32;
}

/// Counts leading zero bits in a `u64`.
fn clz64(x: u64): u64 {
    return @clz(x) as u64;
}

/// Counts trailing zero bits in a `u64`.
fn ctz64(x: u64): u64 {
    return @ctz(x) as u64;
}

/// Packs 4 bytes in native-endian order into a `u32`.
fn u32FromNeBytes(b: [4]u8): u32 {
    if (isLittleEndian()) {
        return (b[0] as u32)
            | ((b[1] as u32) << (8 as u5))
            | ((b[2] as u32) << (16 as u5))
            | ((b[3] as u32) << (24 as u5));
    }
    return ((b[0] as u32) << (24 as u5))
        | ((b[1] as u32) << (16 as u5))
        | ((b[2] as u32) << (8 as u5))
        | (b[3] as u32);
}

/// Unpacks a `u32` into 4 bytes in native-endian order.
fn u32ToNeBytes(w: u32): [4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    if (isLittleEndian()) {
        out[0] = (w & (0xFF as u32)) as u8;
        out[1] = ((w >> (8 as u5)) & (0xFF as u32)) as u8;
        out[2] = ((w >> (16 as u5)) & (0xFF as u32)) as u8;
        out[3] = ((w >> (24 as u5)) & (0xFF as u32)) as u8;
        return out;
    }
    out[0] = ((w >> (24 as u5)) & (0xFF as u32)) as u8;
    out[1] = ((w >> (16 as u5)) & (0xFF as u32)) as u8;
    out[2] = ((w >> (8 as u5)) & (0xFF as u32)) as u8;
    out[3] = (w & (0xFF as u32)) as u8;
    return out;
}

/// Packs 8 bytes in native-endian order into a `u64`.
fn u64FromNeBytes(b: [8]u8): u64 {
    if (isLittleEndian()) {
        return (b[0] as u64)
            | ((b[1] as u64) << (8 as u6))
            | ((b[2] as u64) << (16 as u6))
            | ((b[3] as u64) << (24 as u6))
            | ((b[4] as u64) << (32 as u6))
            | ((b[5] as u64) << (40 as u6))
            | ((b[6] as u64) << (48 as u6))
            | ((b[7] as u64) << (56 as u6));
    }
    return ((b[0] as u64) << (56 as u6))
        | ((b[1] as u64) << (48 as u6))
        | ((b[2] as u64) << (40 as u6))
        | ((b[3] as u64) << (32 as u6))
        | ((b[4] as u64) << (24 as u6))
        | ((b[5] as u64) << (16 as u6))
        | ((b[6] as u64) << (8 as u6))
        | (b[7] as u64);
}

/// Unpacks a `u64` into 8 bytes in native-endian order.
fn u64ToNeBytes(w: u64): [8]u8 {
    let out: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    if (isLittleEndian()) {
        out[0] = (w & (0xFF as u64)) as u8;
        out[1] = ((w >> (8 as u6)) & (0xFF as u64)) as u8;
        out[2] = ((w >> (16 as u6)) & (0xFF as u64)) as u8;
        out[3] = ((w >> (24 as u6)) & (0xFF as u64)) as u8;
        out[4] = ((w >> (32 as u6)) & (0xFF as u64)) as u8;
        out[5] = ((w >> (40 as u6)) & (0xFF as u64)) as u8;
        out[6] = ((w >> (48 as u6)) & (0xFF as u64)) as u8;
        out[7] = ((w >> (56 as u6)) & (0xFF as u64)) as u8;
        return out;
    }
    out[0] = ((w >> (56 as u6)) & (0xFF as u64)) as u8;
    out[1] = ((w >> (48 as u6)) & (0xFF as u64)) as u8;
    out[2] = ((w >> (40 as u6)) & (0xFF as u64)) as u8;
    out[3] = ((w >> (32 as u6)) & (0xFF as u64)) as u8;
    out[4] = ((w >> (24 as u6)) & (0xFF as u64)) as u8;
    out[5] = ((w >> (16 as u6)) & (0xFF as u64)) as u8;
    out[6] = ((w >> (8 as u6)) & (0xFF as u64)) as u8;
    out[7] = (w & (0xFF as u64)) as u8;
    return out;
}

/// Converts a `u32` from native endianness to little-endian byte order.
fn u32ToLe(w: u32): u32 {
    if (isLittleEndian()) {
        return w;
    }
    return @byteSwap(w);
}

/// Converts a `u64` from native endianness to little-endian byte order.
fn u64ToLe(w: u64): u64 {
    if (isLittleEndian()) {
        return w;
    }
    return @byteSwap(w);
}

/// Internal helper struct that performs SWAR bitmasking operations on 4-byte aligned integers.
/// Supports ASCII strings up to 4 bytes long.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aligned4 {
    /// Native-endian packed 32-bit word of up to 4 ASCII bytes (zero-padded).
    pub word: u32,

    /// Constructs an `Aligned4` directly from a raw `u32` word.
    pub static fn fromWord(w: u32): Aligned4 {
        return Aligned4 { word: w };
    }

    /// Constructs an `Aligned4` from a slice of up to 4 raw ASCII bytes.
    pub static fn fromBytes(src: []const u8): Aligned4 {
        let b: [4]u8 = [0; 4];
        let n = src.len;
        if (n > 4) {
            n = 4;
        }
        let i: usize = 0;
        while (i < n) {
            b[i] = src[i];
            i += 1;
        }
        return Aligned4 { word: u32FromNeBytes(b) };
    }

    /// Constructs an `Aligned4` from a slice of up to 4 [`AsciiByte`] values.
    pub static fn fromAsciiBytes(src: []const AsciiByte): Aligned4 {
        let b: [4]u8 = [0; 4];
        let n = src.len;
        if (n > 4) {
            n = 4;
        }
        let i: usize = 0;
        while (i < n) {
            b[i] = asciiByteToU8(src[i]);
            i += 1;
        }
        return Aligned4 { word: u32FromNeBytes(b) };
    }

    /// Unpacks the word back into a 4-byte native-endian array.
    pub fn toBytes(): [4]u8 {
        return u32ToNeBytes(_.word);
    }

    /// Returns the active (non-NUL) byte length in `0..=4` using hardware zero-bit count.
    pub fn len(): usize {
        if (isLittleEndian()) {
            return (4 - (clz32(_.word) / 8)) as usize;
        }
        return (4 - (ctz32(_.word) / 8)) as usize;
    }

    /// Returns `true` if all 4 bytes are NUL (`0`).
    pub fn isEmpty(): bool {
        return _.word == (0 as u32);
    }

    /// Checks whether every non-NUL byte is an ASCII alphabetic letter (`A-Z` or `a-z`).
    pub fn isAsciiAlphabetic(): bool {
        const word = _.word;
        // High bit (0x80) is 0 for valid bytes and 1 for invalid bytes.
        const mask = (word +% (0x7f7f_7f7f as u32)) & (0x8080_8080 as u32);
        const lower = word | (0x2020_2020 as u32);
        const alpha = (~(lower +% (0x1f1f_1f1f as u32))) | (lower +% (0x0505_0505 as u32));
        return (alpha & mask) == (0 as u32);
    }

    /// Checks whether every non-NUL byte is an ASCII alphanumeric character (`A-Z`, `a-z`, `0-9`).
    pub fn isAsciiAlphanumeric(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f as u32)) & (0x8080_8080 as u32);
        const numeric = (~(word +% (0x5050_5050 as u32))) | (word +% (0x4646_4646 as u32));
        const lower = word | (0x2020_2020 as u32);
        const alpha = (~(lower +% (0x1f1f_1f1f as u32))) | (lower +% (0x0505_0505 as u32));
        return (alpha & numeric & mask) == (0 as u32);
    }

    /// Checks whether every non-NUL byte is an ASCII decimal digit (`0-9`).
    pub fn isAsciiNumeric(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f as u32)) & (0x8080_8080 as u32);
        const numeric = (~(word +% (0x5050_5050 as u32))) | (word +% (0x4646_4646 as u32));
        return (numeric & mask) == (0 as u32);
    }

    /// Checks whether the string contains no uppercase ASCII letters (`A-Z`).
    /// Non-letter characters are ignored.
    pub fn isAsciiLowercase(): bool {
        const word = _.word;
        const invalid_case = (~(word +% (0x3f3f_3f3f as u32))) | (word +% (0x2525_2525 as u32));
        return (invalid_case & (0x8080_8080 as u32)) == (0x8080_8080 as u32);
    }

    /// Checks whether the string is in ASCII title case (first char not lowercase, rest not uppercase).
    /// Non-letter characters are ignored.
    pub fn isAsciiTitlecase(): bool {
        const word = _.word;
        const invalid_case = if (isLittleEndian()) {
            (~(word +% (0x3f3f_3f1f as u32))) | (word +% (0x2525_2505 as u32))
        } else {
            (~(word +% (0x1f3f_3f3f as u32))) | (word +% (0x0525_2525 as u32))
        };
        return (invalid_case & (0x8080_8080 as u32)) == (0x8080_8080 as u32);
    }

    /// Checks whether the string contains no lowercase ASCII letters (`a-z`).
    /// Non-letter characters are ignored.
    pub fn isAsciiUppercase(): bool {
        const word = _.word;
        const invalid_case = (~(word +% (0x1f1f_1f1f as u32))) | (word +% (0x0505_0505 as u32));
        return (invalid_case & (0x8080_8080 as u32)) == (0x8080_8080 as u32);
    }

    /// Checks whether every non-NUL byte is a lowercase ASCII letter (`a-z`).
    pub fn isAsciiAlphabeticLowercase(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f as u32)) & (0x8080_8080 as u32);
        const lower_alpha = (~(word +% (0x1f1f_1f1f as u32))) | (word +% (0x0505_0505 as u32));
        return (lower_alpha & mask) == (0 as u32);
    }

    /// Checks whether every non-NUL byte is alphabetic, with the first byte uppercase (`A-Z`)
    /// and all subsequent bytes lowercase (`a-z`).
    pub fn isAsciiAlphabeticTitlecase(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f as u32)) & (0x8080_8080 as u32);
        const title_case = if (isLittleEndian()) {
            (~(word +% (0x1f1f_1f3f as u32))) | (word +% (0x0505_0525 as u32))
        } else {
            (~(word +% (0x3f1f_1f1f as u32))) | (word +% (0x2505_0505 as u32))
        };
        return (title_case & mask) == (0 as u32);
    }

    /// Checks whether every non-NUL byte is an uppercase ASCII letter (`A-Z`).
    pub fn isAsciiAlphabeticUppercase(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f as u32)) & (0x8080_8080 as u32);
        const upper_alpha = (~(word +% (0x3f3f_3f3f as u32))) | (word +% (0x2525_2525 as u32));
        return (upper_alpha & mask) == (0 as u32);
    }

    /// Converts all ASCII uppercase letters (`A-Z`) to lowercase (`a-z`) in parallel.
    pub fn toAsciiLowercaseBytes(): [4]u8 {
        const word = _.word;
        const result = word | (((word +% (0x3f3f_3f3f as u32)) & (~(word +% (0x2525_2525 as u32))) & (0x8080_8080 as u32)) >> (2 as u5));
        return u32ToNeBytes(result);
    }

    /// Converts all ASCII uppercase letters (`A-Z`) to lowercase (`a-z`), returning `[4]AsciiByte`.
    pub fn toAsciiLowercase(): [4]AsciiByte {
        return toAsciiByteArray4(_.toAsciiLowercaseBytes());
    }

    /// Converts the first character to uppercase and all remaining characters to lowercase in parallel.
    pub fn toAsciiTitlecaseBytes(): [4]u8 {
        const word = u32ToLe(_.word);
        const mask = ((word +% (0x3f3f_3f1f as u32)) & (~(word +% (0x2525_2505 as u32))) & (0x8080_8080 as u32)) >> (2 as u5);
        const result = (word | mask) & (~((0x20 as u32) & mask));
        return u32ToNeBytes(u32ToLe(result));
    }

    /// Converts the first character to uppercase and remaining to lowercase, returning `[4]AsciiByte`.
    pub fn toAsciiTitlecase(): [4]AsciiByte {
        return toAsciiByteArray4(_.toAsciiTitlecaseBytes());
    }

    /// Converts all ASCII lowercase letters (`a-z`) to uppercase (`A-Z`) in parallel.
    pub fn toAsciiUppercaseBytes(): [4]u8 {
        const word = _.word;
        const result = word & (~(((word +% (0x1f1f_1f1f as u32)) & (~(word +% (0x0505_0505 as u32))) & (0x8080_8080 as u32)) >> (2 as u5)));
        return u32ToNeBytes(result);
    }

    /// Converts all ASCII lowercase letters (`a-z`) to uppercase (`A-Z`), returning `[4]AsciiByte`.
    pub fn toAsciiUppercase(): [4]AsciiByte {
        return toAsciiByteArray4(_.toAsciiUppercaseBytes());
    }
}

/// Internal helper struct that performs SWAR bitmasking operations on 8-byte aligned integers.
/// Supports ASCII strings up to 8 bytes long.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aligned8 {
    /// Native-endian packed 64-bit word of up to 8 ASCII bytes (zero-padded).
    pub word: u64,

    /// Constructs an `Aligned8` directly from a raw `u64` word.
    pub static fn fromWord(w: u64): Aligned8 {
        return Aligned8 { word: w };
    }

    /// Constructs an `Aligned8` from a slice of up to 8 raw ASCII bytes.
    pub static fn fromBytes(src: []const u8): Aligned8 {
        let b: [8]u8 = [0; 8];
        let n = src.len;
        if (n > 8) {
            n = 8;
        }
        let i: usize = 0;
        while (i < n) {
            b[i] = src[i];
            i += 1;
        }
        return Aligned8 { word: u64FromNeBytes(b) };
    }

    /// Constructs an `Aligned8` from a slice of up to 8 [`AsciiByte`] values.
    pub static fn fromAsciiBytes(src: []const AsciiByte): Aligned8 {
        let b: [8]u8 = [0; 8];
        let n = src.len;
        if (n > 8) {
            n = 8;
        }
        let i: usize = 0;
        while (i < n) {
            b[i] = asciiByteToU8(src[i]);
            i += 1;
        }
        return Aligned8 { word: u64FromNeBytes(b) };
    }

    /// Unpacks the word back into an 8-byte native-endian array.
    pub fn toBytes(): [8]u8 {
        return u64ToNeBytes(_.word);
    }

    /// Returns the active (non-NUL) byte length in `0..=8` using hardware zero-bit count.
    pub fn len(): usize {
        if (isLittleEndian()) {
            return (8 - (clz64(_.word) / 8)) as usize;
        }
        return (8 - (ctz64(_.word) / 8)) as usize;
    }

    /// Returns `true` if all 8 bytes are NUL (`0`).
    pub fn isEmpty(): bool {
        return _.word == (0 as u64);
    }

    /// Checks whether every non-NUL byte is an ASCII alphabetic letter (`A-Z` or `a-z`).
    pub fn isAsciiAlphabetic(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f_7f7f_7f7f as u64)) & (0x8080_8080_8080_8080 as u64);
        const lower = word | (0x2020_2020_2020_2020 as u64);
        const alpha = (~(lower +% (0x1f1f_1f1f_1f1f_1f1f as u64))) | (lower +% (0x0505_0505_0505_0505 as u64));
        return (alpha & mask) == (0 as u64);
    }

    /// Checks whether every non-NUL byte is an ASCII alphanumeric character (`A-Z`, `a-z`, `0-9`).
    pub fn isAsciiAlphanumeric(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f_7f7f_7f7f as u64)) & (0x8080_8080_8080_8080 as u64);
        const numeric = (~(word +% (0x5050_5050_5050_5050 as u64))) | (word +% (0x4646_4646_4646_4646 as u64));
        const lower = word | (0x2020_2020_2020_2020 as u64);
        const alpha = (~(lower +% (0x1f1f_1f1f_1f1f_1f1f as u64))) | (lower +% (0x0505_0505_0505_0505 as u64));
        return (alpha & numeric & mask) == (0 as u64);
    }

    /// Checks whether every non-NUL byte is an ASCII decimal digit (`0-9`).
    pub fn isAsciiNumeric(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f_7f7f_7f7f as u64)) & (0x8080_8080_8080_8080 as u64);
        const numeric = (~(word +% (0x5050_5050_5050_5050 as u64))) | (word +% (0x4646_4646_4646_4646 as u64));
        return (numeric & mask) == (0 as u64);
    }

    /// Checks whether the string contains no uppercase ASCII letters (`A-Z`).
    /// Non-letter characters are ignored.
    pub fn isAsciiLowercase(): bool {
        const word = _.word;
        const invalid_case = (~(word +% (0x3f3f_3f3f_3f3f_3f3f as u64))) | (word +% (0x2525_2525_2525_2525 as u64));
        return (invalid_case & (0x8080_8080_8080_8080 as u64)) == (0x8080_8080_8080_8080 as u64);
    }

    /// Checks whether the string is in ASCII title case (first char not lowercase, rest not uppercase).
    /// Non-letter characters are ignored.
    pub fn isAsciiTitlecase(): bool {
        const word = _.word;
        const invalid_case = if (isLittleEndian()) {
            (~(word +% (0x3f3f_3f3f_3f3f_3f1f as u64))) | (word +% (0x2525_2525_2525_2505 as u64))
        } else {
            (~(word +% (0x1f3f_3f3f_3f3f_3f3f as u64))) | (word +% (0x0525_2525_2525_2525 as u64))
        };
        return (invalid_case & (0x8080_8080_8080_8080 as u64)) == (0x8080_8080_8080_8080 as u64);
    }

    /// Checks whether the string contains no lowercase ASCII letters (`a-z`).
    /// Non-letter characters are ignored.
    pub fn isAsciiUppercase(): bool {
        const word = _.word;
        const invalid_case = (~(word +% (0x1f1f_1f1f_1f1f_1f1f as u64))) | (word +% (0x0505_0505_0505_0505 as u64));
        return (invalid_case & (0x8080_8080_8080_8080 as u64)) == (0x8080_8080_8080_8080 as u64);
    }

    /// Checks whether every non-NUL byte is a lowercase ASCII letter (`a-z`).
    pub fn isAsciiAlphabeticLowercase(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f_7f7f_7f7f as u64)) & (0x8080_8080_8080_8080 as u64);
        const lower_alpha = (~(word +% (0x1f1f_1f1f_1f1f_1f1f as u64))) | (word +% (0x0505_0505_0505_0505 as u64));
        return (lower_alpha & mask) == (0 as u64);
    }

    /// Checks whether every non-NUL byte is alphabetic, with the first byte uppercase (`A-Z`)
    /// and all subsequent bytes lowercase (`a-z`).
    pub fn isAsciiAlphabeticTitlecase(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f_7f7f_7f7f as u64)) & (0x8080_8080_8080_8080 as u64);
        const title_case = if (isLittleEndian()) {
            (~(word +% (0x1f1f_1f1f_1f1f_1f3f as u64))) | (word +% (0x0505_0505_0505_0525 as u64))
        } else {
            (~(word +% (0x3f1f_1f1f_1f1f_1f1f as u64))) | (word +% (0x2505_0505_0505_0505 as u64))
        };
        return (title_case & mask) == (0 as u64);
    }

    /// Checks whether every non-NUL byte is an uppercase ASCII letter (`A-Z`).
    pub fn isAsciiAlphabeticUppercase(): bool {
        const word = _.word;
        const mask = (word +% (0x7f7f_7f7f_7f7f_7f7f as u64)) & (0x8080_8080_8080_8080 as u64);
        const upper_alpha = (~(word +% (0x3f3f_3f3f_3f3f_3f3f as u64))) | (word +% (0x2525_2525_2525_2525 as u64));
        return (upper_alpha & mask) == (0 as u64);
    }

    /// Converts all ASCII uppercase letters (`A-Z`) to lowercase (`a-z`) in parallel.
    pub fn toAsciiLowercaseBytes(): [8]u8 {
        const word = _.word;
        const result = word | (((word +% (0x3f3f_3f3f_3f3f_3f3f as u64)) & (~(word +% (0x2525_2525_2525_2525 as u64))) & (0x8080_8080_8080_8080 as u64)) >> (2 as u6));
        return u64ToNeBytes(result);
    }

    /// Converts all ASCII uppercase letters (`A-Z`) to lowercase (`a-z`), returning `[8]AsciiByte`.
    pub fn toAsciiLowercase(): [8]AsciiByte {
        return toAsciiByteArray8(_.toAsciiLowercaseBytes());
    }

    /// Converts the first character to uppercase and all remaining characters to lowercase in parallel.
    pub fn toAsciiTitlecaseBytes(): [8]u8 {
        const word = u64ToLe(_.word);
        const mask = ((word +% (0x3f3f_3f3f_3f3f_3f1f as u64)) & (~(word +% (0x2525_2525_2525_2505 as u64))) & (0x8080_8080_8080_8080 as u64)) >> (2 as u6);
        const result = (word | mask) & (~((0x20 as u64) & mask));
        return u64ToNeBytes(u64ToLe(result));
    }

    /// Converts the first character to uppercase and remaining to lowercase, returning `[8]AsciiByte`.
    pub fn toAsciiTitlecase(): [8]AsciiByte {
        return toAsciiByteArray8(_.toAsciiTitlecaseBytes());
    }

    /// Converts all ASCII lowercase letters (`a-z`) to uppercase (`A-Z`) in parallel.
    pub fn toAsciiUppercaseBytes(): [8]u8 {
        const word = _.word;
        const result = word & (~(((word +% (0x1f1f_1f1f_1f1f_1f1f as u64)) & (~(word +% (0x0505_0505_0505_0505 as u64))) & (0x8080_8080_8080_8080 as u64)) >> (2 as u6)));
        return u64ToNeBytes(result);
    }

    /// Converts all ASCII lowercase letters (`a-z`) to uppercase (`A-Z`), returning `[8]AsciiByte`.
    pub fn toAsciiUppercase(): [8]AsciiByte {
        return toAsciiByteArray8(_.toAsciiUppercaseBytes());
    }
}

/// 16-lane SIMD helper for 16-byte ASCII strings using `@Vector(16, u8)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aligned16 {
    /// Raw 16-byte ASCII buffer.
    pub bytes: [16]u8,

    /// Constructs an `Aligned16` from a 16-byte array.
    pub static fn fromBytes(b: [16]u8): Aligned16 {
        return Aligned16 { bytes: b };
    }

    /// Checks whether all 16 bytes are non-NUL ASCII (`0x01..=0x7F`) in one SIMD pass.
    pub fn isAllValidNonNullAscii(): bool {
        const v: TsVec16 = _.bytes;
        const v_zero: TsVec16 = @splat(0 as u8);
        const v_hi: TsVec16 = @splat(0x80 as u8);
        return !@reduce(.Or, v == v_zero) && !@reduce(.Or, v >= v_hi);
    }

    /// Converts all ASCII uppercase letters (`A-Z`) to lowercase (`a-z`) using 16-lane SIMD.
    pub fn toAsciiLowercaseBytes(): [16]u8 {
        const v: TsVec16 = _.bytes;
        const v_A: TsVec16 = @splat('A' as u8);
        const v_Z: TsVec16 = @splat('Z' as u8);
        const v_32: TsVec16 = @splat(32 as u8);
        const v_0: TsVec16 = @splat(0 as u8);
        const mask: TsVec16 = @select(u8, v >= v_A, @select(u8, v <= v_Z, v_32, v_0), v_0);
        const out: [16]u8 = v + mask;
        return out;
    }

    /// Converts all ASCII lowercase letters (`a-z`) to uppercase (`A-Z`) using 16-lane SIMD.
    pub fn toAsciiUppercaseBytes(): [16]u8 {
        const v: TsVec16 = _.bytes;
        const v_a: TsVec16 = @splat('a' as u8);
        const v_z: TsVec16 = @splat('z' as u8);
        const v_32: TsVec16 = @splat(32 as u8);
        const v_0: TsVec16 = @splat(0 as u8);
        const mask: TsVec16 = @select(u8, v >= v_a, @select(u8, v <= v_z, v_32, v_0), v_0);
        const out: [16]u8 = v - mask;
        return out;
    }
}
