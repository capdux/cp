// Portable SIMD vector types, hex lookup tables, and lane helpers.
// Ported 1:1 from `uuid-simd@0.8.0/src/spec.rs` and `vsimd` primitives used by `uuid-simd`.

/// Case specification for ASCII hexadecimal formatting (`vsimd::ascii::AsciiCase`).
pub enum AsciiCase: u8 {
    /// Lowercase ASCII hex digits (`0-9`, `a-f`).
    Lower = 0,
    /// Uppercase ASCII hex digits (`0-9`, `A-F`).
    Upper = 1,
}

/// Lowercase hexadecimal character lookup table (`vsimd::hex::LOWER_CHARSET`).
pub const LOWER_CHARSET: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Uppercase hexadecimal character lookup table (`vsimd::hex::UPPER_CHARSET`).
pub const UPPER_CHARSET: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

/// 256-entry hex decode lookup table (`0xFF` = invalid hex byte).
/// Mirrors `vsimd::hex::unhex`.
pub const UNHEX_TABLE: [256]u8 = [
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
];

/// Decodes a single ASCII hex byte to its nibble value `0..=15`, or `0xFF` on invalid input.
pub fn unhex(b: u8): u8 {
    return UNHEX_TABLE[@as(usize, @intCast(b))];
}

/// 128-bit vector representation (`vsimd::vector::V128`).
pub struct V128 {
    pub lanes: [16]u8,

    /// Creates a zero-initialized `V128`.
    pub static fn zero(): V128 {
        return V128 {
            lanes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        };
    }

    /// Creates a `V128` from 16 bytes.
    pub static fn fromBytes(bytes: [16]u8): V128 {
        return V128 { lanes: bytes };
    }

    /// Loads 16 bytes from a slice starting at `offset`.
    pub static fn loadUnaligned(src: []const u8, offset: usize): V128 {
        let out = V128.zero();
        let i: usize = 0;
        while (i < 16) {
            out.lanes[i] = src[offset + i];
            i += 1;
        }
        return out;
    }

    /// Stores 16 bytes into a mutable slice starting at `offset`.
    pub fn storeUnaligned(dst: []u8, offset: usize) {
        let i: usize = 0;
        while (i < 16) {
            dst[offset + i] = _.lanes[i];
            i += 1;
        }
    }
}

/// 256-bit vector representation (`vsimd::vector::V256`, composed of two 128-bit lanes).
pub struct V256 {
    pub lanes: [32]u8,

    /// Creates a zero-initialized `V256`.
    pub static fn zero(): V256 {
        return V256 {
            lanes: [
                0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            ],
        };
    }

    /// Creates a `V256` from 32 bytes.
    pub static fn fromBytes(bytes: [32]u8): V256 {
        return V256 { lanes: bytes };
    }

    /// Loads 32 bytes from a slice starting at `offset`.
    pub static fn loadUnaligned(src: []const u8, offset: usize): V256 {
        let out = V256.zero();
        let i: usize = 0;
        while (i < 32) {
            out.lanes[i] = src[offset + i];
            i += 1;
        }
        return out;
    }

    /// Stores 32 bytes into a mutable slice starting at `offset`.
    pub fn storeUnaligned(dst: []u8, offset: usize) {
        let i: usize = 0;
        while (i < 32) {
            dst[offset + i] = _.lanes[i];
            i += 1;
        }
    }

    /// Splits a `V256` into its lower 128-bit lane (`lo`).
    pub fn lo128(): V128 {
        let out = V128.zero();
        let i: usize = 0;
        while (i < 16) {
            out.lanes[i] = _.lanes[i];
            i += 1;
        }
        return out;
    }

    /// Returns the upper 128-bit lane of this `V256`.
    pub fn hi128(): V128 {
        let out = V128.zero();
        let i: usize = 0;
        while (i < 16) {
            out.lanes[i] = _.lanes[16 + i];
            i += 1;
        }
        return out;
    }
}

/// Bitwise OR of two `V256` vectors (`s.v256_or(a, b)`).
pub fn v256Or(a: V256, b: V256): V256 {
    let out = V256.zero();
    let i: usize = 0;
    while (i < 32) {
        out.lanes[i] = a.lanes[i] | b.lanes[i];
        i += 1;
    }
    return out;
}

/// Dual-128-bit lane byte swizzle (`s.u8x16x2_swizzle(a, mask)`).
///
/// For each 16-byte half, if `mask[i] & 0x80 != 0`, output byte is `0`;
/// otherwise output byte is `a[half_base + (mask[i] & 0x0f)]`.
pub fn u8x16x2Swizzle(a: V256, mask: [32]u8): V256 {
    let out = V256.zero();
    let i: usize = 0;
    while (i < 16) {
        const m0 = mask[i];
        if ((m0 & 0x80) != 0) {
            out.lanes[i] = 0;
        } else {
            out.lanes[i] = a.lanes[@as(usize, @intCast(m0 & 0x0f))];
        }
        const m1 = mask[16 + i];
        if ((m1 & 0x80) != 0) {
            out.lanes[16 + i] = 0;
        } else {
            out.lanes[16 + i] = a.lanes[16 + @as(usize, @intCast(m1 & 0x0f))];
        }
        i += 1;
    }
    return out;
}

/// Inserts a 16-bit value into lane 7 (bytes 14..16) of a `V256` (`spec::i16x16_set_lane7`).
pub fn i16x16SetLane7(a: V256, b0: u8, b1: u8): V256 {
    let out = V256.zero();
    let i: usize = 0;
    while (i < 32) {
        out.lanes[i] = a.lanes[i];
        i += 1;
    }
    out.lanes[14] = b0;
    out.lanes[15] = b1;
    return out;
}

/// Inserts a 32-bit value into lane 7 (bytes 28..32) of a `V256` (`spec::i32x8_set_lane7`).
pub fn i32x8SetLane7(a: V256, b0: u8, b1: u8, b2: u8, b3: u8): V256 {
    let out = V256.zero();
    let i: usize = 0;
    while (i < 32) {
        out.lanes[i] = a.lanes[i];
        i += 1;
    }
    out.lanes[28] = b0;
    out.lanes[29] = b1;
    out.lanes[30] = b2;
    out.lanes[31] = b3;
    return out;
}

/// Extracts lane 7 (bytes 14..16) as a little-endian `u16` from a `V128` (`spec::i16x8_get_lane7`).
pub fn i16x8GetLane7(a: V128): u16 {
    const lo: u16 = @as(u16, @intCast(a.lanes[14]));
    const hi: u16 = @as(u16, @intCast(a.lanes[15]));
    return lo | (hi << 8);
}

/// Extracts lane 3 (bytes 12..16) as a little-endian `u32` from a `V128` (`spec::i32x4_get_lane3`).
pub fn i32x4GetLane3(a: V128): u32 {
    const b0: u32 = @as(u32, @intCast(a.lanes[12]));
    const b1: u32 = @as(u32, @intCast(a.lanes[13]));
    const b2: u32 = @as(u32, @intCast(a.lanes[14]));
    const b3: u32 = @as(u32, @intCast(a.lanes[15]));
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

/// Encodes 16 raw bytes (`V128`) into 32 ASCII hex bytes (`V256`) using `case` (`vsimd::hex::encode_bytes16`).
pub fn encodeBytes16(x: V128, case: AsciiCase): V256 {
    let out = V256.zero();
    let i: usize = 0;
    while (i < 16) {
        const b = x.lanes[i];
        const hi_idx = @as(usize, @intCast(b >> 4));
        const lo_idx = @as(usize, @intCast(b & 0x0f));
        if (case == AsciiCase.Lower) {
            out.lanes[i * 2] = LOWER_CHARSET[hi_idx];
            out.lanes[i * 2 + 1] = LOWER_CHARSET[lo_idx];
        } else {
            out.lanes[i * 2] = UPPER_CHARSET[hi_idx];
            out.lanes[i * 2 + 1] = UPPER_CHARSET[lo_idx];
        }
        i += 1;
    }
    return out;
}

/// Result of decoding 32 ASCII hex bytes into a 16-byte `V128`.
pub struct DecodeAscii32Result {
    pub ok: bool,
    pub value: V128,
}

/// Decodes 32 ASCII hex bytes (`V256`) into 16 raw bytes (`V128`) (`vsimd::hex::decode_ascii32`).
pub fn decodeAscii32(x: V256): DecodeAscii32Result {
    let out = V128.zero();
    let flag: u8 = 0;
    let i: usize = 0;
    while (i < 16) {
        const h1 = unhex(x.lanes[i * 2]);
        const h2 = unhex(x.lanes[i * 2 + 1]);
        flag = flag | h1 | h2;
        out.lanes[i] = ((h1 & 0x0f) << 4) | (h2 & 0x0f);
        i += 1;
    }
    if (flag == 0xff) {
        return DecodeAscii32Result { ok: false, value: V128.zero() };
    }
    return DecodeAscii32Result { ok: true, value: out };
}
