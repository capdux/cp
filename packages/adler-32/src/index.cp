// Source: npm/adler-32@1.3.1 (https://github.com/SheetJS/js-adler32, Apache-2.0) | Upstream LOC: 92 -> CP LOC: 89 (96.7%)
// Pure CP 1:1 port of SheetJS `adler-32`, powered by `adler2` SIMD/k=4 accumulator.

import { Adler32 } from "adler2";

/// Package version matching upstream `ADLER32.version`.
pub const VERSION: []const u8 = "1.3.1";

/// Converts a 32-bit unsigned Adler-32 checksum into a signed 32-bit integer,
/// matching JavaScript's `((b % 65521) << 16) | (a % 65521)` bitwise semantics.
fn toSignedI32(u: u32): i32 {
    return @bitCast(u);
}

/// Initializes an `Adler32` state from an optional signed 32-bit seed.
/// Mirrors SheetJS: `if (typeof seed === 'number') { a = seed & 0xFFFF; b = seed >>> 16; }`.
fn initWithSeed(seed: i32?): Adler32 {
    if (s := seed) {
        const raw: u32 = @bitCast(s);
        return Adler32.fromChecksum(raw);
    }
    return Adler32.init();
}

/// Computes the Adler-32 checksum of a binary byte string (`ADLER32.bstr`).
///
/// Each byte in `data` is treated as an unsigned 8-bit value (`& 0xFF`).
/// Pass `seed` to continue a running checksum across chunks, or `null` to start fresh.
pub fn bstr(data: []const u8, seed: i32?): i32 {
    let hasher = initWithSeed(seed);
    hasher.writeSlice(data);
    return toSignedI32(hasher.checksum());
}

/// Computes the Adler-32 checksum of a byte buffer (`ADLER32.buf`).
///
/// Pass `seed` to continue a running checksum across chunks, or `null` to start fresh.
pub fn buf(data: []const u8, seed: i32?): i32 {
    let hasher = initWithSeed(seed);
    hasher.writeSlice(data);
    return toSignedI32(hasher.checksum());
}

/// Computes the Adler-32 checksum of a UTF-8 string (`ADLER32.str`).
///
/// In CP, `[]const u8` strings are already UTF-8 encoded, so this hashes the
/// UTF-8 byte sequence directly, matching JS `ADLER32.str` UTF-8 encoding output.
pub fn str(data: []const u8, seed: i32?): i32 {
    let hasher = initWithSeed(seed);
    hasher.writeSlice(data);
    return toSignedI32(hasher.checksum());
}

/// Computes the Adler-32 checksum of a UTF-16 code unit slice by encoding to UTF-8
/// on the fly, matching JavaScript's `ADLER32.str` surrogate-pair handling 1:1.
pub fn strUtf16(units: []const u16, seed: i32?): i32 {
    let hasher = initWithSeed(seed);
    let i: usize = 0;
    while (i < units.len) {
        const c: u32 = units[i] as u32;
        i += 1;
        if (c < 0x80) {
            hasher.writeByte((c & 0x7F) as u8);
        } else if (c < 0x800) {
            hasher.writeByte((0xC0 | ((c >> 6) & 0x1F)) as u8);
            hasher.writeByte((0x80 | (c & 0x3F)) as u8);
        } else if (c >= 0xD800 && c < 0xE000 && i < units.len) {
            const hi: u32 = (c & 0x3FF) + 0x40;
            const lo: u32 = (units[i] as u32) & 0x3FF;
            i += 1;
            hasher.writeByte((0xF0 | ((hi >> 8) & 0x07)) as u8);
            hasher.writeByte((0x80 | ((hi >> 2) & 0x3F)) as u8);
            hasher.writeByte((0x80 | ((lo >> 6) & 0x0F) | ((hi & 0x03) << 4)) as u8);
            hasher.writeByte((0x80 | (lo & 0x3F)) as u8);
        } else {
            hasher.writeByte((0xE0 | ((c >> 12) & 0x0F)) as u8);
            hasher.writeByte((0x80 | ((c >> 6) & 0x3F)) as u8);
            hasher.writeByte((0x80 | (c & 0x3F)) as u8);
        }
    }
    return toSignedI32(hasher.checksum());
}

/// Unsigned 32-bit convenience helper for callers that prefer `u32` over signed `i32`.
pub fn bufUnsigned(data: []const u8, seed: u32?): u32 {
    let hasher = if (s := seed) Adler32.fromChecksum(s) else Adler32.init();
    hasher.writeSlice(data);
    return hasher.checksum();
}
