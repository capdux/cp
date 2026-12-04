// Source: crates.io/tinystr (https://github.com/unicode-org/icu4x)
// packages/tinystr/src/asciibyte.cp
// 7-bit ASCII byte representation (`0..=127`) with niche-optimized enum layout (ICU4X tinystr v0.8.3 parity).

/// A single 7-bit ASCII byte (`0x00..=0x7F`), represented as a `u8`-backed enum.
///
/// Mirrors Rust `tinystr::asciibyte::AsciiByte` (`#[repr(u8)]`), allowing `0x80..=0xFF`
/// to serve as niche bit patterns for `Option<TinyAsciiStr<N>>` and `NicheBytes<N>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AsciiByte {
    B0 = 0,
    B1 = 1,
    B2 = 2,
    B3 = 3,
    B4 = 4,
    B5 = 5,
    B6 = 6,
    B7 = 7,
    B8 = 8,
    B9 = 9,
    B10 = 10,
    B11 = 11,
    B12 = 12,
    B13 = 13,
    B14 = 14,
    B15 = 15,
    B16 = 16,
    B17 = 17,
    B18 = 18,
    B19 = 19,
    B20 = 20,
    B21 = 21,
    B22 = 22,
    B23 = 23,
    B24 = 24,
    B25 = 25,
    B26 = 26,
    B27 = 27,
    B28 = 28,
    B29 = 29,
    B30 = 30,
    B31 = 31,
    B32 = 32,
    B33 = 33,
    B34 = 34,
    B35 = 35,
    B36 = 36,
    B37 = 37,
    B38 = 38,
    B39 = 39,
    B40 = 40,
    B41 = 41,
    B42 = 42,
    B43 = 43,
    B44 = 44,
    B45 = 45,
    B46 = 46,
    B47 = 47,
    B48 = 48,
    B49 = 49,
    B50 = 50,
    B51 = 51,
    B52 = 52,
    B53 = 53,
    B54 = 54,
    B55 = 55,
    B56 = 56,
    B57 = 57,
    B58 = 58,
    B59 = 59,
    B60 = 60,
    B61 = 61,
    B62 = 62,
    B63 = 63,
    B64 = 64,
    B65 = 65,
    B66 = 66,
    B67 = 67,
    B68 = 68,
    B69 = 69,
    B70 = 70,
    B71 = 71,
    B72 = 72,
    B73 = 73,
    B74 = 74,
    B75 = 75,
    B76 = 76,
    B77 = 77,
    B78 = 78,
    B79 = 79,
    B80 = 80,
    B81 = 81,
    B82 = 82,
    B83 = 83,
    B84 = 84,
    B85 = 85,
    B86 = 86,
    B87 = 87,
    B88 = 88,
    B89 = 89,
    B90 = 90,
    B91 = 91,
    B92 = 92,
    B93 = 93,
    B94 = 94,
    B95 = 95,
    B96 = 96,
    B97 = 97,
    B98 = 98,
    B99 = 99,
    B100 = 100,
    B101 = 101,
    B102 = 102,
    B103 = 103,
    B104 = 104,
    B105 = 105,
    B106 = 106,
    B107 = 107,
    B108 = 108,
    B109 = 109,
    B110 = 110,
    B111 = 111,
    B112 = 112,
    B113 = 113,
    B114 = 114,
    B115 = 115,
    B116 = 116,
    B117 = 117,
    B118 = 118,
    B119 = 119,
    B120 = 120,
    B121 = 121,
    B122 = 122,
    B123 = 123,
    B124 = 124,
    B125 = 125,
    B126 = 126,
    B127 = 127,
}

/// Converts a raw `u8` in `0..=127` to an [`AsciiByte`], returning `null` if `b >= 0x80`.
pub fn asciiByteFromU8(b: u8): AsciiByte? {
    if (b >= (0x80 as u8)) {
        return null;
    }
    return @enumFromInt(b);
}

/// Converts a raw `u8` (caller guarantees `b < 0x80`) to an [`AsciiByte`].
pub fn asciiByteFromU8Unchecked(b: u8): AsciiByte {
    return @enumFromInt(b & (0x7F as u8));
}

/// Extracts the underlying `u8` value (`0..=127`) from an [`AsciiByte`].
pub fn asciiByteToU8(b: AsciiByte): u8 {
    return @intFromEnum(b);
}

/// Converts a single decimal digit (`0..=9`) to its ASCII digit [`AsciiByte`] (`'0'..'9'`).
///
/// Mirrors Rust `AsciiByte::from_decimal_digit`: out-of-range digits fall back to `AsciiByte.B32` (space).
pub fn asciiByteFromDecimalDigit(digit: u8): AsciiByte {
    return match (digit) {
        0 => AsciiByte.B48,
        1 => AsciiByte.B49,
        2 => AsciiByte.B50,
        3 => AsciiByte.B51,
        4 => AsciiByte.B52,
        5 => AsciiByte.B53,
        6 => AsciiByte.B54,
        7 => AsciiByte.B55,
        8 => AsciiByte.B56,
        9 => AsciiByte.B57,
        _ => AsciiByte.B32,
    };
}

/// Returns `true` if `b` is an ASCII uppercase letter (`'A'..='Z'`).
pub fn isAsciiByteUpper(b: u8): bool {
    return b >= ('A' as u8) && b <= ('Z' as u8);
}

/// Returns `true` if `b` is an ASCII lowercase letter (`'a'..='z'`).
pub fn isAsciiByteLower(b: u8): bool {
    return b >= ('a' as u8) && b <= ('z' as u8);
}

/// Returns `true` if `b` is an ASCII alphabetic letter (`'A'..='Z'` or `'a'..='z'`).
pub fn isAsciiByteAlphabetic(b: u8): bool {
    return isAsciiByteUpper(b) || isAsciiByteLower(b);
}

/// Returns `true` if `b` is an ASCII decimal digit (`'0'..='9'`).
pub fn isAsciiByteDigit(b: u8): bool {
    return b >= ('0' as u8) && b <= ('9' as u8);
}

/// Returns `true` if `b` is an ASCII alphanumeric character (`'A'..='Z'`, `'a'..='z'`, `'0'..='9'`).
pub fn isAsciiByteAlphanumeric(b: u8): bool {
    return isAsciiByteAlphabetic(b) || isAsciiByteDigit(b);
}

/// Converts a raw ASCII byte to its uppercase equivalent (`'a'..='z'` -> `'A'..='Z'`).
pub fn u8ToAsciiUppercase(b: u8): u8 {
    if (b >= ('a' as u8) && b <= ('z' as u8)) {
        return b - (32 as u8);
    }
    return b;
}

/// Converts a raw ASCII byte to its lowercase equivalent (`'A'..='Z'` -> `'a'..='z'`).
pub fn u8ToAsciiLowercase(b: u8): u8 {
    if (b >= ('A' as u8) && b <= ('Z' as u8)) {
        return b + (32 as u8);
    }
    return b;
}

/// Converts an [`AsciiByte`] to its ASCII uppercase equivalent.
pub fn asciiByteToUppercase(b: AsciiByte): AsciiByte {
    return asciiByteFromU8Unchecked(u8ToAsciiUppercase(asciiByteToU8(b)));
}

/// Converts an [`AsciiByte`] to its ASCII lowercase equivalent.
pub fn asciiByteToLowercase(b: AsciiByte): AsciiByte {
    return asciiByteFromU8Unchecked(u8ToAsciiLowercase(asciiByteToU8(b)));
}

/// Converts a 4-byte raw ASCII array into `[4]AsciiByte`.
pub fn toAsciiByteArray4(bytes: [4]u8): [4]AsciiByte {
    return [
        asciiByteFromU8Unchecked(bytes[0]),
        asciiByteFromU8Unchecked(bytes[1]),
        asciiByteFromU8Unchecked(bytes[2]),
        asciiByteFromU8Unchecked(bytes[3]),
    ];
}

/// Converts a 4-byte `[4]AsciiByte` array back into `[4]u8`.
pub fn fromAsciiByteArray4(bytes: [4]AsciiByte): [4]u8 {
    return [
        asciiByteToU8(bytes[0]),
        asciiByteToU8(bytes[1]),
        asciiByteToU8(bytes[2]),
        asciiByteToU8(bytes[3]),
    ];
}

/// Converts an 8-byte raw ASCII array into `[8]AsciiByte`.
pub fn toAsciiByteArray8(bytes: [8]u8): [8]AsciiByte {
    let out: [8]AsciiByte = [AsciiByte.B0; 8];
    let i: usize = 0;
    while (i < 8) {
        out[i] = asciiByteFromU8Unchecked(bytes[i]);
        i += 1;
    }
    return out;
}

/// Converts an 8-byte `[8]AsciiByte` array back into `[8]u8`.
pub fn fromAsciiByteArray8(bytes: [8]AsciiByte): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) {
        out[i] = asciiByteToU8(bytes[i]);
        i += 1;
    }
    return out;
}

/// Converts a 16-byte raw ASCII array into `[16]AsciiByte`.
pub fn toAsciiByteArray16(bytes: [16]u8): [16]AsciiByte {
    let out: [16]AsciiByte = [AsciiByte.B0; 16];
    let i: usize = 0;
    while (i < 16) {
        out[i] = asciiByteFromU8Unchecked(bytes[i]);
        i += 1;
    }
    return out;
}

/// Converts a 16-byte `[16]AsciiByte` array back into `[16]u8`.
pub fn fromAsciiByteArray16(bytes: [16]AsciiByte): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        out[i] = asciiByteToU8(bytes[i]);
        i += 1;
    }
    return out;
}
