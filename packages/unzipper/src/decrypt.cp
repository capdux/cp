const std = @import("std");

const CRC32_POLY: u32 = 0xEDB88320;

fn buildCrc32Table(): [256]u32 {
    @setEvalBranchQuota(10000);
    let tbl: [256]u32 = undefined;
    let n: usize = 0;
    while (n < 256) : (n += 1) {
        let c: u32 = @intCast(n);
        let k: usize = 0;
        while (k < 8) : (k += 1) {
            if ((c & 1) != 0) {
                c = CRC32_POLY ^ (c >> 1);
            } else {
                c = c >> 1;
            }
        }
        tbl[n] = c;
    }
    return tbl;
}

const CRC32_TABLE: [256]u32 = buildCrc32Table();

pub fn crc32Update(crc: u32, ch: u8): u32 {
    const l: u32 = (crc >> 8) & 0x00FFFFFF;
    const r: u32 = CRC32_TABLE[(crc ^ @as(u32, ch)) & 0xFF];
    return l ^ r;
}

pub fn crc32Bytes(data: []const u8): u32 {
    let c: u32 = 0xFFFFFFFF;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        c = crc32Update(c, data[i]);
    }
    return c ^ 0xFFFFFFFF;
}

pub struct Decrypt {
    pub key0: u32 = 0x12345678,
    pub key1: u32 = 0x23456789,
    pub key2: u32 = 0x34567890,

    pub static fn init(): Decrypt {
        return Decrypt{
            key0: 0x12345678,
            key1: 0x23456789,
            key2: 0x34567890,
        };
    }

    pub static fn withPassword(password: []const u8): Decrypt {
        let d = Decrypt.init();
        let i: usize = 0;
        while (i < password.len) : (i += 1) {
            d.update(password[i]);
        }
        return d;
    }

    pub fn update(*_, h: u8) {
        _.key0 = crc32Update(_.key0, h);
        _.key1 = _.key1 +% (_.key0 & 0xFF);
        _.key1 = (_.key1 *% 134775813) +% 1;
        _.key2 = crc32Update(_.key2, @intCast((_.key1 >> 24) & 0xFF));
    }

    pub fn streamByte(): u8 {
        const k: u32 = (_.key2 | 2) & 0xFFFF;
        return @intCast(((k *% (k ^ 1)) >> 8) & 0xFF);
    }

    pub fn decryptByte(*_, c: u8): u8 {
        const plain: u8 = c ^ _.streamByte();
        _.update(plain);
        return plain;
    }

    pub fn encryptByte(*_, plain: u8): u8 {
        const cipher: u8 = plain ^ _.streamByte();
        _.update(plain);
        return cipher;
    }

    pub fn decryptInPlace(*_, data: []u8) {
        let i: usize = 0;
        while (i < data.len) : (i += 1) {
            data[i] = _.decryptByte(data[i]);
        }
    }

    pub fn encryptInPlace(*_, data: []u8) {
        let i: usize = 0;
        while (i < data.len) : (i += 1) {
            data[i] = _.encryptByte(data[i]);
        }
    }

    pub fn decryptAlloc(*_, allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        let out = try unsafe { allocator.alloc(u8, data.len) };
        let i: usize = 0;
        while (i < data.len) : (i += 1) {
            out[i] = _.decryptByte(data[i]);
        }
        return out;
    }

    pub fn verifyAndConsumeHeader(*_, header12: []const u8, check_byte: u8): bool {
        if (header12.len < 12) return false;
        let last_plain: u8 = 0;
        let i: usize = 0;
        while (i < 12) : (i += 1) {
            last_plain = _.decryptByte(header12[i]);
        }
        return last_plain == check_byte;
    }
}

pub fn encryptZipPayload(
    allocator: std.mem.Allocator,
    password: []const u8,
    plain: []const u8,
    check_byte: u8,
): ![]u8 {
    let enc = Decrypt.withPassword(password);
    let out = try unsafe { allocator.alloc(u8, 12 + plain.len) };
    let i: usize = 0;
    while (i < 11) : (i += 1) {
        const salt: u8 = @intCast((i * 37 + 19) & 0xFF);
        out[i] = enc.encryptByte(salt);
    }
    out[11] = enc.encryptByte(check_byte);
    i = 0;
    while (i < plain.len) : (i += 1) {
        out[12 + i] = enc.encryptByte(plain[i]);
    }
    return out;
}
