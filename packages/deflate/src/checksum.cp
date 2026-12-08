// Rolling Adler-32 / CRC-32 checksums and RFC 1950 Zlib / RFC 1952 Gzip header helpers.
// Ported 1:1 from crates.io/deflate@1.0.0 src/checksum.rs and src/zlib.rs.
// Reuses `cap:deflate` builtin `adler32` and `crc32` for one-shot verification.

import { adler32 as builtinAdler32, crc32 as builtinCrc32 } from "cap:deflate";

const std = @import("std");

/// No-op checksum used for raw DEFLATE streams (`deflate::checksum::NoChecksum`).
pub struct NoChecksum {
    pub dummy: u8,

    pub static fn init(): NoChecksum { return NoChecksum { dummy: 0 }; }
    pub fn update(*_, bytes: []const u8) { * = bytes; }
    pub fn currentHash(): u32 { return 0; }
    pub fn reset(*_) {}
}

/// Rolling RFC 1950 Adler-32 checksum (`deflate::checksum::Adler32Checksum`).
pub struct Adler32Checksum {
    pub a: u32,
    pub b: u32,

    pub static fn init(): Adler32Checksum {
        return Adler32Checksum { a: 1, b: 0 };
    }

    pub fn reset(*_) {
        _.a = 1;
        _.b = 0;
    }

    pub fn update(*_, bytes: []const u8) {
        const MOD_ADLER: u32 = 65521;
        let a = _.a;
        let b = _.b;
        let i: usize = 0;
        while (i < bytes.len) {
            // Process chunks of up to 5552 bytes before modulo reduction to avoid u32 overflow
            const chunk_end = @min(i + 5552, bytes.len);
            while (i < chunk_end) {
                a += @as(u32, bytes[i]);
                b += a;
                i += 1;
            }
            a %= MOD_ADLER;
            b %= MOD_ADLER;
        }
        _.a = a;
        _.b = b;
    }

    pub fn currentHash(): u32 {
        return (_.b << 16) | _.a;
    }

    pub static fn oneShot(bytes: []const u8): u32 {
        return builtinAdler32(bytes);
    }
}

/// Rolling IEEE 802.3 CRC-32 checksum for Gzip streams (RFC 1952).
pub struct Crc32Checksum {
    pub crc: u32,
    pub total_bytes: u32,

    pub static fn init(): Crc32Checksum {
        return Crc32Checksum { crc: 0xffffffff, total_bytes: 0 };
    }

    pub fn reset(*_) {
        _.crc = 0xffffffff;
        _.total_bytes = 0;
    }

    pub fn update(*_, bytes: []const u8) {
        let c = _.crc;
        for (byte of bytes) {
            c ^= @as(u32, byte);
            let k: u8 = 0;
            while (k < 8) {
                if ((c & 1) != 0) {
                    c = (c >> 1) ^ 0xedb88320;
                } else {
                    c >>= 1;
                }
                k += 1;
            }
        }
        _.crc = c;
        _.total_bytes +%= @as(u32, @truncate(bytes.len));
    }

    pub fn currentHash(): u32 {
        return ~_.crc;
    }

    pub fn isizeMod32(): u32 {
        return _.total_bytes;
    }

    pub static fn oneShot(bytes: []const u8): u32 {
        return builtinCrc32(bytes);
    }
}

/// Zlib header FLEVEL indicator (`deflate::zlib::CompressionLevel`).
pub enum CompressionLevel {
    Fastest,
    Fast,
    Default,
    Maximum,

    pub fn toBits(): u8 {
        switch (_) {
            CompressionLevel.Fastest => return 0,
            CompressionLevel.Fast => return 1,
            CompressionLevel.Default => return 2,
            CompressionLevel.Maximum => return 3,
        }
    }
}

/// RFC 1950 2-byte Zlib header (`CMF`, `FLG`) with 32KB window (`CINFO = 7`, `CM = 8`).
pub fn getZlibHeader(level: CompressionLevel): [2]u8 {
    const cmf: u8 = 0x78; // CM=8 (DEFLATE), CINFO=7 (32K window)
    const flevel: u8 = level.toBits() << 6;
    const base_u16: u16 = (@as(u16, cmf) << 8) | @as(u16, flevel);
    const fcheck: u8 = @truncate((31 - (base_u16 % 31)) % 31);
    const flg: u8 = flevel | fcheck;
    let out: [2]u8 = [cmf, flg];
    return out;
}

/// Validate that a 2-byte Zlib header satisfies `(CMF*256 + FLG) % 31 == 0` and `CM == 8`.
pub fn isValidZlibHeader(cmf: u8, flg: u8): bool {
    if ((cmf & 0x0f) != 8) return false;
    if ((cmf >> 4) > 7) return false;
    const val: u16 = (@as(u16, cmf) << 8) | @as(u16, flg);
    return (val % 31) == 0;
}

/// Standard 10-byte RFC 1952 Gzip header (magic `0x1f 0x8b`, CM=8, FLG=0, MTIME=0, XFL, OS=255).
pub fn getGzipHeader(level: CompressionLevel): [10]u8 {
    const xfl: u8 = switch (level) {
        CompressionLevel.Maximum => 2,
        CompressionLevel.Fastest => 4,
        else => 0,
    };
    let out: [10]u8 = [0x1f, 0x8b, 8, 0, 0, 0, 0, 0, xfl, 255];
    return out;
}
