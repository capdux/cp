const std = @import("std");
import { compressDeflate, decompressDeflate } from "cap:deflate";
import { AdmZipError, FLG_DESC } from "./util.cp";

// ============================================================================
// Deflater & Inflater (backed by cap:deflate raw deflate/inflate)
// ============================================================================

pub fn deflateBuffer(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    return compressDeflate(allocator, input) catch return AdmZipError.CompressionFailed;
}

pub fn inflateBuffer(allocator: std.mem.Allocator, compressed: []const u8): ![]u8 {
    return decompressDeflate(allocator, compressed) catch return AdmZipError.DecompressionFailed;
}

// ============================================================================
// Traditional PKWARE ZipCrypto (matching adm-zip/methods/zipcrypto.js)
// ============================================================================

fn buildCrcTable(): [256]u32 {
    @setEvalBranchQuota(10000);
    let table: [256]u32 = undefined;
    for (i of 0..256) {
        let c: u32 = @intCast(i);
        for (k of 0..8) {
            * = k;
            if ((c & 1) != 0) {
                c = 0xedb88320 ^ (c >> 1);
            } else {
                c = c >> 1;
            }
        }
        table[i] = c;
    }
    return table;
}

const CRC32_TABLE: [256]u32 = buildCrcTable();

fn crc32Update(p_crc: u32, byte: u8): u32 {
    return (p_crc >> 8) ^ CRC32_TABLE[(p_crc ^ @as(u32, byte)) & 0xff];
}

pub struct ZipCryptoKeys {
    pub k0: u32 = 0x12345678,
    pub k1: u32 = 0x23456789,
    pub k2: u32 = 0x34567890,

    pub static fn init(password: []const u8): ZipCryptoKeys {
        let keys = ZipCryptoKeys{};
        for (b of password) {
            keys.updateKeys(b);
        }
        return keys;
    }

    pub fn updateKeys(*_, byte: u8) {
        _.k0 = crc32Update(_.k0, byte);
        _.k1 = _.k1 +% (_.k0 & 0xff);
        _.k1 = (_.k1 *% 134775813) +% 1;
        _.k2 = crc32Update(_.k2, @truncate(_.k1 >> 24));
    }

    pub fn decryptByte(): u8 {
        const temp: u32 = (_.k2 | 2) & 0xffff;
        return @truncate(((temp *% (temp ^ 1)) >> 8) & 0xff);
    }

    pub fn decryptSingle(*_, enc_byte: u8): u8 {
        const plain: u8 = enc_byte ^ _.decryptByte();
        _.updateKeys(plain);
        return plain;
    }

    pub fn encryptSingle(*_, plain_byte: u8): u8 {
        const enc: u8 = plain_byte ^ _.decryptByte();
        _.updateKeys(plain_byte);
        return enc;
    }
}

pub struct ZipCryptoHeaderInfo {
    pub crc: u32,
    pub time: u32,
    pub flags: u16,
}

pub fn zipCryptoDecrypt(
    allocator: std.mem.Allocator,
    data: []const u8,
    info: ZipCryptoHeaderInfo,
    password: []const u8,
): ![]u8 {
    if (data.len < 12) return AdmZipError.BufferTooShort;
    let keys = ZipCryptoKeys.init(password);

    let header: [12]u8 = undefined;
    for (i of 0..12) {
        header[i] = keys.decryptSingle(data[i]);
    }

    // Verify password using byte 11 of encryption header
    const expected: u8 = if ((info.flags & FLG_DESC) != 0)
        @truncate((info.time >> 8) & 0xff)
    else
        @truncate((info.crc >> 24) & 0xff);

    if (header[11] != expected) {
        return AdmZipError.WrongPassword;
    }

    const payload_len = data.len - 12;
    let out = try unsafe { allocator.alloc(u8, payload_len) };
    for (i of 0..payload_len) {
        out[i] = keys.decryptSingle(data[12 + i]);
    }
    return out;
}

pub fn zipCryptoEncrypt(
    allocator: std.mem.Allocator,
    plain: []const u8,
    info: ZipCryptoHeaderInfo,
    password: []const u8,
    salt_seed: u64,
): ![]u8 {
    let keys = ZipCryptoKeys.init(password);
    let out = try unsafe { allocator.alloc(u8, plain.len + 12) };

    // Build 12-byte encryption header with deterministic/seeded salt + check byte
    let state: u64 = salt_seed ^ 0x9e3779b97f4a7c15;
    let hdr_plain: [12]u8 = undefined;
    for (i of 0..11) {
        state = state *% 6364136223846793005 +% 1442695040888963407;
        hdr_plain[i] = @truncate((state >> 32) & 0xff);
    }
    hdr_plain[11] = if ((info.flags & FLG_DESC) != 0)
        @truncate((info.time >> 8) & 0xff)
    else
        @truncate((info.crc >> 24) & 0xff);

    for (i of 0..12) {
        out[i] = keys.encryptSingle(hdr_plain[i]);
    }
    for (i of 0..plain.len) {
        out[12 + i] = keys.encryptSingle(plain[i]);
    }
    return out;
}

pub fn verifyZipCryptoPassword(data: []const u8, info: ZipCryptoHeaderInfo, password: []const u8): bool {
    if (data.len < 12) return false;
    let keys = ZipCryptoKeys.init(password);
    let last: u8 = 0;
    for (i of 0..12) {
        last = keys.decryptSingle(data[i]);
    }
    const expected: u8 = if ((info.flags & FLG_DESC) != 0)
        @truncate((info.time >> 8) & 0xff)
    else
        @truncate((info.crc >> 24) & 0xff);
    return last == expected;
}
