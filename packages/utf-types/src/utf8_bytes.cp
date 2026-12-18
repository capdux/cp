// Typed UTF-8 byte enums and Mozilla lookup table (crates.io/utf_types@1.0.0)
// Copyright Mozilla Foundation — Apache-2.0 OR MIT
const std = @import("std");

/// Error returned when a byte does not fit the requested UTF-8 position.
pub const Utf8ByteError = error{
    InvalidByte,
};

/// Human-readable description matching `Display for Utf8ByteError`.
pub fn utf8ErrorMessage(): []const u8 {
    return "byte does not fit the requested position in UTF-8";
}

/// Build the 384-byte Mozilla UTF-8 prefix validation lookup table at comptime.
/// Entries 0..256 classify `second`; entries 256..384 classify non-ASCII `first`.
fn buildUtf8DataTable(): [384]u8 {
    @setEvalBranchQuota(100000);
    let table: [384]u8 = std.mem.zeroes([384]u8);
    // Trails (0x00..=0xFF)
    let i: u16 = 0;
    while (i < 0x100) {
        const second: u8 = @intCast(i);
        let combined: u8 = 1 << 2; // invalid lead
        if (second < 0x80 or second > 0xBF) combined |= 1 << 3; // normal trail
        if (second < 0xA0 or second > 0xBF) combined |= 1 << 4; // 3-byte special lower bound
        if (second < 0x80 or second > 0x9F) combined |= 1 << 5; // 3-byte special upper bound
        if (second < 0x90 or second > 0xBF) combined |= 1 << 6; // 4-byte special lower bound
        if (second < 0x80 or second > 0x8F) combined |= 1 << 7; // 4-byte special upper bound
        table[@as(usize, second)] = combined;
        i += 1;
    }
    // Non-ASCII leads (0x80..=0xFF)
    i = 0x80;
    while (i < 0x100) {
        const first: u8 = @intCast(i);
        const lane: u8 = if ((first >= 0xC2 and first <= 0xDF) or
            (first >= 0xE1 and first <= 0xEC) or
            (first >= 0xEE and first <= 0xEF) or
            (first >= 0xF1 and first <= 0xF3))
            (1 << 3)
        else if (first == 0xE0)
            (1 << 4)
        else if (first == 0xED)
            (1 << 5)
        else if (first == 0xF0)
            (1 << 6)
        else if (first == 0xF4)
            (1 << 7)
        else
            (1 << 2);
        table[0x80 + @as(usize, first)] = lane;
        i += 1;
    }
    return table;
}

const UTF8_DATA_TABLE: [384]u8 = buildUtf8DataTable();

/// Lookup backing UTF-8 prefix checks.
/// Returns 0 iff `first` and `second` form a prefix of a well-formed multi-byte
/// UTF-8 sequence (including a complete two-byte sequence). Lowest 2 bits are always 0.
pub fn utf8DataLookup(first: u8, second: u8): u8 {
    return UTF8_DATA_TABLE[@as(usize, second)] & UTF8_DATA_TABLE[@as(usize, first) + 0x80];
}

/// A byte in the ASCII range (`0x00..=0x7F`, single-byte UTF-8 sequence).
pub enum Ascii: u8 {
    B00 = 0x00,
    B01 = 0x01,
    B02 = 0x02,
    B03 = 0x03,
    B04 = 0x04,
    B05 = 0x05,
    B06 = 0x06,
    B07 = 0x07,
    B08 = 0x08,
    B09 = 0x09,
    B0a = 0x0a,
    B0b = 0x0b,
    B0c = 0x0c,
    B0d = 0x0d,
    B0e = 0x0e,
    B0f = 0x0f,
    B10 = 0x10,
    B11 = 0x11,
    B12 = 0x12,
    B13 = 0x13,
    B14 = 0x14,
    B15 = 0x15,
    B16 = 0x16,
    B17 = 0x17,
    B18 = 0x18,
    B19 = 0x19,
    B1a = 0x1a,
    B1b = 0x1b,
    B1c = 0x1c,
    B1d = 0x1d,
    B1e = 0x1e,
    B1f = 0x1f,
    B20 = 0x20,
    B21 = 0x21,
    B22 = 0x22,
    B23 = 0x23,
    B24 = 0x24,
    B25 = 0x25,
    B26 = 0x26,
    B27 = 0x27,
    B28 = 0x28,
    B29 = 0x29,
    B2a = 0x2a,
    B2b = 0x2b,
    B2c = 0x2c,
    B2d = 0x2d,
    B2e = 0x2e,
    B2f = 0x2f,
    B30 = 0x30,
    B31 = 0x31,
    B32 = 0x32,
    B33 = 0x33,
    B34 = 0x34,
    B35 = 0x35,
    B36 = 0x36,
    B37 = 0x37,
    B38 = 0x38,
    B39 = 0x39,
    B3a = 0x3a,
    B3b = 0x3b,
    B3c = 0x3c,
    B3d = 0x3d,
    B3e = 0x3e,
    B3f = 0x3f,
    B40 = 0x40,
    B41 = 0x41,
    B42 = 0x42,
    B43 = 0x43,
    B44 = 0x44,
    B45 = 0x45,
    B46 = 0x46,
    B47 = 0x47,
    B48 = 0x48,
    B49 = 0x49,
    B4a = 0x4a,
    B4b = 0x4b,
    B4c = 0x4c,
    B4d = 0x4d,
    B4e = 0x4e,
    B4f = 0x4f,
    B50 = 0x50,
    B51 = 0x51,
    B52 = 0x52,
    B53 = 0x53,
    B54 = 0x54,
    B55 = 0x55,
    B56 = 0x56,
    B57 = 0x57,
    B58 = 0x58,
    B59 = 0x59,
    B5a = 0x5a,
    B5b = 0x5b,
    B5c = 0x5c,
    B5d = 0x5d,
    B5e = 0x5e,
    B5f = 0x5f,
    B60 = 0x60,
    B61 = 0x61,
    B62 = 0x62,
    B63 = 0x63,
    B64 = 0x64,
    B65 = 0x65,
    B66 = 0x66,
    B67 = 0x67,
    B68 = 0x68,
    B69 = 0x69,
    B6a = 0x6a,
    B6b = 0x6b,
    B6c = 0x6c,
    B6d = 0x6d,
    B6e = 0x6e,
    B6f = 0x6f,
    B70 = 0x70,
    B71 = 0x71,
    B72 = 0x72,
    B73 = 0x73,
    B74 = 0x74,
    B75 = 0x75,
    B76 = 0x76,
    B77 = 0x77,
    B78 = 0x78,
    B79 = 0x79,
    B7a = 0x7a,
    B7b = 0x7b,
    B7c = 0x7c,
    B7d = 0x7d,
    B7e = 0x7e,
    B7f = 0x7f,

    /// Minimum possible value (`0x00`).
    pub const MIN_U8: u8 = 0x00;
    /// Maximum possible value (`0x7F`).
    pub const MAX_U8: u8 = 0x7f;
    pub static fn min(): Ascii { return Ascii.B00; }
    pub static fn max(): Ascii { return Ascii.B7f; }

    /// Whether `byte` is in range `0x00..=0x7F`.
    pub static fn is(byte: u8): bool {
        return byte >= Ascii.MIN_U8 and byte <= Ascii.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `Ascii.is(byte)`.
    pub static fn newUnchecked(byte: u8): Ascii {
        std.debug.assert(Ascii.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!Ascii {
        if (Ascii.is(byte)) {
            return Ascii.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }

    /// The number of bytes in this UTF-8 sequence.
    pub const LEN: usize = 1;

    /// Convert to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        return @intCast(_.toU8());
    }

    /// Return as a 1-byte array `[1]u8`.
    pub fn toBytes(): [1]u8 {
        return [_.toU8()];
    }
}

/// A byte in the non-ASCII range (`0x80..=0xFF`).
pub enum NonAscii: u8 {
    B80 = 0x80,
    B81 = 0x81,
    B82 = 0x82,
    B83 = 0x83,
    B84 = 0x84,
    B85 = 0x85,
    B86 = 0x86,
    B87 = 0x87,
    B88 = 0x88,
    B89 = 0x89,
    B8a = 0x8a,
    B8b = 0x8b,
    B8c = 0x8c,
    B8d = 0x8d,
    B8e = 0x8e,
    B8f = 0x8f,
    B90 = 0x90,
    B91 = 0x91,
    B92 = 0x92,
    B93 = 0x93,
    B94 = 0x94,
    B95 = 0x95,
    B96 = 0x96,
    B97 = 0x97,
    B98 = 0x98,
    B99 = 0x99,
    B9a = 0x9a,
    B9b = 0x9b,
    B9c = 0x9c,
    B9d = 0x9d,
    B9e = 0x9e,
    B9f = 0x9f,
    Ba0 = 0xa0,
    Ba1 = 0xa1,
    Ba2 = 0xa2,
    Ba3 = 0xa3,
    Ba4 = 0xa4,
    Ba5 = 0xa5,
    Ba6 = 0xa6,
    Ba7 = 0xa7,
    Ba8 = 0xa8,
    Ba9 = 0xa9,
    Baa = 0xaa,
    Bab = 0xab,
    Bac = 0xac,
    Bad = 0xad,
    Bae = 0xae,
    Baf = 0xaf,
    Bb0 = 0xb0,
    Bb1 = 0xb1,
    Bb2 = 0xb2,
    Bb3 = 0xb3,
    Bb4 = 0xb4,
    Bb5 = 0xb5,
    Bb6 = 0xb6,
    Bb7 = 0xb7,
    Bb8 = 0xb8,
    Bb9 = 0xb9,
    Bba = 0xba,
    Bbb = 0xbb,
    Bbc = 0xbc,
    Bbd = 0xbd,
    Bbe = 0xbe,
    Bbf = 0xbf,
    Bc0 = 0xc0,
    Bc1 = 0xc1,
    Bc2 = 0xc2,
    Bc3 = 0xc3,
    Bc4 = 0xc4,
    Bc5 = 0xc5,
    Bc6 = 0xc6,
    Bc7 = 0xc7,
    Bc8 = 0xc8,
    Bc9 = 0xc9,
    Bca = 0xca,
    Bcb = 0xcb,
    Bcc = 0xcc,
    Bcd = 0xcd,
    Bce = 0xce,
    Bcf = 0xcf,
    Bd0 = 0xd0,
    Bd1 = 0xd1,
    Bd2 = 0xd2,
    Bd3 = 0xd3,
    Bd4 = 0xd4,
    Bd5 = 0xd5,
    Bd6 = 0xd6,
    Bd7 = 0xd7,
    Bd8 = 0xd8,
    Bd9 = 0xd9,
    Bda = 0xda,
    Bdb = 0xdb,
    Bdc = 0xdc,
    Bdd = 0xdd,
    Bde = 0xde,
    Bdf = 0xdf,
    Be0 = 0xe0,
    Be1 = 0xe1,
    Be2 = 0xe2,
    Be3 = 0xe3,
    Be4 = 0xe4,
    Be5 = 0xe5,
    Be6 = 0xe6,
    Be7 = 0xe7,
    Be8 = 0xe8,
    Be9 = 0xe9,
    Bea = 0xea,
    Beb = 0xeb,
    Bec = 0xec,
    Bed = 0xed,
    Bee = 0xee,
    Bef = 0xef,
    Bf0 = 0xf0,
    Bf1 = 0xf1,
    Bf2 = 0xf2,
    Bf3 = 0xf3,
    Bf4 = 0xf4,
    Bf5 = 0xf5,
    Bf6 = 0xf6,
    Bf7 = 0xf7,
    Bf8 = 0xf8,
    Bf9 = 0xf9,
    Bfa = 0xfa,
    Bfb = 0xfb,
    Bfc = 0xfc,
    Bfd = 0xfd,
    Bfe = 0xfe,
    Bff = 0xff,

    /// Minimum possible value (`0x80`).
    pub const MIN_U8: u8 = 0x80;
    /// Maximum possible value (`0xFF`).
    pub const MAX_U8: u8 = 0xff;
    pub static fn min(): NonAscii { return NonAscii.B80; }
    pub static fn max(): NonAscii { return NonAscii.Bff; }

    /// Whether `byte` is in range `0x80..=0xFF`.
    pub static fn is(byte: u8): bool {
        return byte >= NonAscii.MIN_U8 and byte <= NonAscii.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `NonAscii.is(byte)`.
    pub static fn newUnchecked(byte: u8): NonAscii {
        std.debug.assert(NonAscii.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!NonAscii {
        if (NonAscii.is(byte)) {
            return NonAscii.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }
}

/// An unconstrained UTF-8 continuation byte (`0x80..=0xBF`).
pub enum UnconstrainedContinuation: u8 {
    B80 = 0x80,
    B81 = 0x81,
    B82 = 0x82,
    B83 = 0x83,
    B84 = 0x84,
    B85 = 0x85,
    B86 = 0x86,
    B87 = 0x87,
    B88 = 0x88,
    B89 = 0x89,
    B8a = 0x8a,
    B8b = 0x8b,
    B8c = 0x8c,
    B8d = 0x8d,
    B8e = 0x8e,
    B8f = 0x8f,
    B90 = 0x90,
    B91 = 0x91,
    B92 = 0x92,
    B93 = 0x93,
    B94 = 0x94,
    B95 = 0x95,
    B96 = 0x96,
    B97 = 0x97,
    B98 = 0x98,
    B99 = 0x99,
    B9a = 0x9a,
    B9b = 0x9b,
    B9c = 0x9c,
    B9d = 0x9d,
    B9e = 0x9e,
    B9f = 0x9f,
    Ba0 = 0xa0,
    Ba1 = 0xa1,
    Ba2 = 0xa2,
    Ba3 = 0xa3,
    Ba4 = 0xa4,
    Ba5 = 0xa5,
    Ba6 = 0xa6,
    Ba7 = 0xa7,
    Ba8 = 0xa8,
    Ba9 = 0xa9,
    Baa = 0xaa,
    Bab = 0xab,
    Bac = 0xac,
    Bad = 0xad,
    Bae = 0xae,
    Baf = 0xaf,
    Bb0 = 0xb0,
    Bb1 = 0xb1,
    Bb2 = 0xb2,
    Bb3 = 0xb3,
    Bb4 = 0xb4,
    Bb5 = 0xb5,
    Bb6 = 0xb6,
    Bb7 = 0xb7,
    Bb8 = 0xb8,
    Bb9 = 0xb9,
    Bba = 0xba,
    Bbb = 0xbb,
    Bbc = 0xbc,
    Bbd = 0xbd,
    Bbe = 0xbe,
    Bbf = 0xbf,

    /// Minimum possible value (`0x80`).
    pub const MIN_U8: u8 = 0x80;
    /// Maximum possible value (`0xBF`).
    pub const MAX_U8: u8 = 0xbf;
    pub static fn min(): UnconstrainedContinuation { return UnconstrainedContinuation.B80; }
    pub static fn max(): UnconstrainedContinuation { return UnconstrainedContinuation.Bbf; }

    /// Whether `byte` is in range `0x80..=0xBF`.
    pub static fn is(byte: u8): bool {
        return byte >= UnconstrainedContinuation.MIN_U8 and byte <= UnconstrainedContinuation.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `UnconstrainedContinuation.is(byte)`.
    pub static fn newUnchecked(byte: u8): UnconstrainedContinuation {
        std.debug.assert(UnconstrainedContinuation.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!UnconstrainedContinuation {
        if (UnconstrainedContinuation.is(byte)) {
            return UnconstrainedContinuation.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }

    /// Convert to `NonAscii`.
    pub fn toNonAscii(): NonAscii {
        return NonAscii.newUnchecked(_.toU8());
    }

    /// Obtain the least-significant six payload bits.
    pub fn lowSix(): u8 {
        return _.toU8() & 0b0011_1111;
    }

    /// Obtain the least-significant six payload bits as `u32`.
    pub fn lowSixU32(): u32 {
        return @as(u32, _.lowSix());
    }
}

/// A lead byte for a multibyte UTF-8 sequence (`0xC2..=0xF4`).
pub enum LeadForMultiByte: u8 {
    Bc2 = 0xc2,
    Bc3 = 0xc3,
    Bc4 = 0xc4,
    Bc5 = 0xc5,
    Bc6 = 0xc6,
    Bc7 = 0xc7,
    Bc8 = 0xc8,
    Bc9 = 0xc9,
    Bca = 0xca,
    Bcb = 0xcb,
    Bcc = 0xcc,
    Bcd = 0xcd,
    Bce = 0xce,
    Bcf = 0xcf,
    Bd0 = 0xd0,
    Bd1 = 0xd1,
    Bd2 = 0xd2,
    Bd3 = 0xd3,
    Bd4 = 0xd4,
    Bd5 = 0xd5,
    Bd6 = 0xd6,
    Bd7 = 0xd7,
    Bd8 = 0xd8,
    Bd9 = 0xd9,
    Bda = 0xda,
    Bdb = 0xdb,
    Bdc = 0xdc,
    Bdd = 0xdd,
    Bde = 0xde,
    Bdf = 0xdf,
    Be0 = 0xe0,
    Be1 = 0xe1,
    Be2 = 0xe2,
    Be3 = 0xe3,
    Be4 = 0xe4,
    Be5 = 0xe5,
    Be6 = 0xe6,
    Be7 = 0xe7,
    Be8 = 0xe8,
    Be9 = 0xe9,
    Bea = 0xea,
    Beb = 0xeb,
    Bec = 0xec,
    Bed = 0xed,
    Bee = 0xee,
    Bef = 0xef,
    Bf0 = 0xf0,
    Bf1 = 0xf1,
    Bf2 = 0xf2,
    Bf3 = 0xf3,
    Bf4 = 0xf4,

    /// Minimum possible value (`0xC2`).
    pub const MIN_U8: u8 = 0xc2;
    /// Maximum possible value (`0xF4`).
    pub const MAX_U8: u8 = 0xf4;
    pub static fn min(): LeadForMultiByte { return LeadForMultiByte.Bc2; }
    pub static fn max(): LeadForMultiByte { return LeadForMultiByte.Bf4; }

    /// Whether `byte` is in range `0xC2..=0xF4`.
    pub static fn is(byte: u8): bool {
        return byte >= LeadForMultiByte.MIN_U8 and byte <= LeadForMultiByte.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `LeadForMultiByte.is(byte)`.
    pub static fn newUnchecked(byte: u8): LeadForMultiByte {
        std.debug.assert(LeadForMultiByte.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!LeadForMultiByte {
        if (LeadForMultiByte.is(byte)) {
            return LeadForMultiByte.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }

    /// Convert to `NonAscii`.
    pub fn toNonAscii(): NonAscii {
        return NonAscii.newUnchecked(_.toU8());
    }
}

/// A lead byte for a two-byte UTF-8 sequence (`0xC2..=0xDF`).
pub enum LeadForTwoByte: u8 {
    Bc2 = 0xc2,
    Bc3 = 0xc3,
    Bc4 = 0xc4,
    Bc5 = 0xc5,
    Bc6 = 0xc6,
    Bc7 = 0xc7,
    Bc8 = 0xc8,
    Bc9 = 0xc9,
    Bca = 0xca,
    Bcb = 0xcb,
    Bcc = 0xcc,
    Bcd = 0xcd,
    Bce = 0xce,
    Bcf = 0xcf,
    Bd0 = 0xd0,
    Bd1 = 0xd1,
    Bd2 = 0xd2,
    Bd3 = 0xd3,
    Bd4 = 0xd4,
    Bd5 = 0xd5,
    Bd6 = 0xd6,
    Bd7 = 0xd7,
    Bd8 = 0xd8,
    Bd9 = 0xd9,
    Bda = 0xda,
    Bdb = 0xdb,
    Bdc = 0xdc,
    Bdd = 0xdd,
    Bde = 0xde,
    Bdf = 0xdf,

    /// Minimum possible value (`0xC2`).
    pub const MIN_U8: u8 = 0xc2;
    /// Maximum possible value (`0xDF`).
    pub const MAX_U8: u8 = 0xdf;
    pub static fn min(): LeadForTwoByte { return LeadForTwoByte.Bc2; }
    pub static fn max(): LeadForTwoByte { return LeadForTwoByte.Bdf; }

    /// Whether `byte` is in range `0xC2..=0xDF`.
    pub static fn is(byte: u8): bool {
        return byte >= LeadForTwoByte.MIN_U8 and byte <= LeadForTwoByte.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `LeadForTwoByte.is(byte)`.
    pub static fn newUnchecked(byte: u8): LeadForTwoByte {
        std.debug.assert(LeadForTwoByte.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!LeadForTwoByte {
        if (LeadForTwoByte.is(byte)) {
            return LeadForTwoByte.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }

    /// Convert to `NonAscii`.
    pub fn toNonAscii(): NonAscii {
        return NonAscii.newUnchecked(_.toU8());
    }

    /// Convert to `LeadForMultiByte`.
    pub fn toLeadForMultiByte(): LeadForMultiByte {
        return LeadForMultiByte.newUnchecked(_.toU8());
    }

    /// Obtain the least-significant five payload bits.
    pub fn lowFive(): u8 {
        return _.toU8() & 0b0001_1111;
    }

    /// Obtain the least-significant five payload bits as `u32`.
    pub fn lowFiveU32(): u32 {
        return @as(u32, _.lowFive());
    }
}

/// A lead byte for a three-byte UTF-8 sequence (`0xE0..=0xEF`).
pub enum LeadForThreeByte: u8 {
    Be0 = 0xe0,
    Be1 = 0xe1,
    Be2 = 0xe2,
    Be3 = 0xe3,
    Be4 = 0xe4,
    Be5 = 0xe5,
    Be6 = 0xe6,
    Be7 = 0xe7,
    Be8 = 0xe8,
    Be9 = 0xe9,
    Bea = 0xea,
    Beb = 0xeb,
    Bec = 0xec,
    Bed = 0xed,
    Bee = 0xee,
    Bef = 0xef,

    /// Minimum possible value (`0xE0`).
    pub const MIN_U8: u8 = 0xe0;
    /// Maximum possible value (`0xEF`).
    pub const MAX_U8: u8 = 0xef;
    pub static fn min(): LeadForThreeByte { return LeadForThreeByte.Be0; }
    pub static fn max(): LeadForThreeByte { return LeadForThreeByte.Bef; }

    /// Whether `byte` is in range `0xE0..=0xEF`.
    pub static fn is(byte: u8): bool {
        return byte >= LeadForThreeByte.MIN_U8 and byte <= LeadForThreeByte.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `LeadForThreeByte.is(byte)`.
    pub static fn newUnchecked(byte: u8): LeadForThreeByte {
        std.debug.assert(LeadForThreeByte.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!LeadForThreeByte {
        if (LeadForThreeByte.is(byte)) {
            return LeadForThreeByte.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }

    /// Convert to `NonAscii`.
    pub fn toNonAscii(): NonAscii {
        return NonAscii.newUnchecked(_.toU8());
    }

    /// Convert to `LeadForMultiByte`.
    pub fn toLeadForMultiByte(): LeadForMultiByte {
        return LeadForMultiByte.newUnchecked(_.toU8());
    }

    /// Obtain the least-significant four payload bits.
    pub fn lowFour(): u8 {
        return _.toU8() & 0b0000_1111;
    }

    /// Obtain the least-significant four payload bits as `u32`.
    pub fn lowFourU32(): u32 {
        return @as(u32, _.lowFour());
    }
}

/// A lead byte for a four-byte UTF-8 sequence (`0xF0..=0xF4`).
pub enum LeadForFourByte: u8 {
    Bf0 = 0xf0,
    Bf1 = 0xf1,
    Bf2 = 0xf2,
    Bf3 = 0xf3,
    Bf4 = 0xf4,

    /// Minimum possible value (`0xF0`).
    pub const MIN_U8: u8 = 0xf0;
    /// Maximum possible value (`0xF4`).
    pub const MAX_U8: u8 = 0xf4;
    pub static fn min(): LeadForFourByte { return LeadForFourByte.Bf0; }
    pub static fn max(): LeadForFourByte { return LeadForFourByte.Bf4; }

    /// Whether `byte` is in range `0xF0..=0xF4`.
    pub static fn is(byte: u8): bool {
        return byte >= LeadForFourByte.MIN_U8 and byte <= LeadForFourByte.MAX_U8;
    }

    /// Unchecked constructor. Caller must guarantee `LeadForFourByte.is(byte)`.
    pub static fn newUnchecked(byte: u8): LeadForFourByte {
        std.debug.assert(LeadForFourByte.is(byte));
        return @enumFromInt(byte);
    }

    /// Fallible constructor.
    pub static fn tryNew(byte: u8) -> Utf8ByteError!LeadForFourByte {
        if (LeadForFourByte.is(byte)) {
            return LeadForFourByte.newUnchecked(byte);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Convert to plain `u8`.
    pub fn toU8(): u8 {
        return @intFromEnum(_);
    }

    /// Convert to `NonAscii`.
    pub fn toNonAscii(): NonAscii {
        return NonAscii.newUnchecked(_.toU8());
    }

    /// Convert to `LeadForMultiByte`.
    pub fn toLeadForMultiByte(): LeadForMultiByte {
        return LeadForMultiByte.newUnchecked(_.toU8());
    }

    /// Obtain the least-significant three payload bits.
    pub fn lowThree(): u8 {
        return _.toU8() & 0b0000_0111;
    }

    /// Obtain the least-significant three payload bits as `u32`.
    pub fn lowThreeU32(): u32 {
        return @as(u32, _.lowThree());
    }
}

