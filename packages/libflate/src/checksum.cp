// Adler-32 (RFC 1950) and IEEE 802.3 CRC-32 (RFC 1952) checksums.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/checksum.rs`).

const std = @import("std");

const MOD_ADLER: u32 = 65521;
const ADLER_NMAX: usize = 5552;

/// Streaming RFC 1950 Adler-32 checksum calculator.
pub struct Adler32 {
    s1: u32;
    s2: u32;

    /// Initializes a new Adler-32 state (`s1 = 1, s2 = 0`).
    pub static fn new(): Adler32 {
        return Adler32 { s1: 1, s2: 0 };
    }

    /// Resets the checksum to its initial value (`1`).
    pub fn reset(*_) {
        _.s1 = 1;
        _.s2 = 0;
    }

    /// Returns the current 32-bit Adler-32 checksum value.
    pub fn value(): u32 {
        return (_.s2 << 16) | _.s1;
    }

    /// Feeds a slice of bytes into the Adler-32 checksum.
    pub fn update(*_, buf: []const u8) {
        let offset: usize = 0;
        let s1: u32 = _.s1;
        let s2: u32 = _.s2;
        while (offset < buf.len) {
            const rem = buf.len - offset;
            const chunk: usize = if (rem < ADLER_NMAX) rem else ADLER_NMAX;
            let i: usize = 0;
            while (i < chunk) {
                s1 += @as(u32, buf[offset + i]);
                s2 += s1;
                i += 1;
            }
            s1 %= MOD_ADLER;
            s2 %= MOD_ADLER;
            offset += chunk;
        }
        _.s1 = s1;
        _.s2 = s2;
    }
}

/// Computes the reflected IEEE 802.3 CRC-32 table entry for byte `b`.
fn crc32TableEntry(b: u8): u32 {
    let c: u32 = @as(u32, b);
    let k: u32 = 0;
    while (k < 8) {
        if ((c & 1) != 0) {
            c = 0xEDB88320 ^ (c >> 1);
        } else {
            c >>= 1;
        }
        k += 1;
    }
    return c;
}

/// Streaming IEEE 802.3 CRC-32 checksum calculator (used by GZIP header CRC-16 and trailer CRC-32).
pub struct Crc32 {
    crc: u32;

    /// Initializes a new CRC-32 hasher.
    pub static fn new(): Crc32 {
        return Crc32 { crc: 0xFFFF_FFFF };
    }

    /// Resets the CRC-32 hasher to its initial state.
    pub fn reset(*_) {
        _.crc = 0xFFFF_FFFF;
    }

    /// Returns the finalized 32-bit CRC-32 value without mutating internal state.
    pub fn value(): u32 {
        return ~_.crc;
    }

    /// Returns the lower 16 bits of the finalized CRC-32 (used for GZIP `FHCRC`).
    pub fn value16(): u16 {
        return @as(u16, @truncate(_.value()));
    }

    /// Feeds a slice of bytes into the CRC-32 hasher.
    pub fn update(*_, buf: []const u8) {
        let c: u32 = _.crc;
        let i: usize = 0;
        while (i < buf.len) {
            const idx: u8 = @as(u8, @truncate((c ^ @as(u32, buf[i])) & 0xFF));
            c = crc32TableEntry(idx) ^ (c >> 8);
            i += 1;
        }
        _.crc = c;
    }
}

/// One-shot Adler-32 helper.
pub fn calcAdler32(data: []const u8): u32 {
    let h = Adler32.new();
    h.update(data);
    return h.value();
}

/// One-shot CRC-32 helper.
pub fn calcCrc32(data: []const u8): u32 {
    let h = Crc32.new();
    h.update(data);
    return h.value();
}
