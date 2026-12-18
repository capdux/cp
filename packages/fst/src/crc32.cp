// Rolling Castagnoli CRC32C checksummer with Snappy masking (mirroring fst/src/raw/crc32.rs).
const std = @import("std");

const CRC32C_POLY: u32 = 0x82F63B78;
const SNAPPY_MASK_DELTA: u32 = 0xA282EAD8;

fn makeCrc32cTable(): [256]u32 {
    @setEvalBranchQuota(20000);
    let table: [256]u32 = undefined;
    for (i of 0..256) {
        let crc: u32 = @intCast(i);
        for (bit of 0..8) {
            * = bit;
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ CRC32C_POLY;
            } else {
                crc = crc >> 1;
            }
        }
        table[i] = crc;
    }
    return table;
}

const CRC32C_TABLE: [256]u32 = makeCrc32cTable();

/// Computes Castagnoli CRC32C continuing from `prev` over `buf`.
pub fn crc32cUpdate(prev: u32, buf: []const u8): u32 {
    let crc: u32 = ~prev;
    for (i of 0..buf.len) {
        const idx: usize = @intCast((@as(u8, @truncate(crc)) ^ buf[i]));
        crc = CRC32C_TABLE[idx] ^ (crc >> 8);
    }
    return ~crc;
}

/// Applies Snappy checksum masking: `((sum >> 15) | (sum << 17)) +% 0xA282EAD8`.
pub fn maskChecksum(sum: u32): u32 {
    return ((sum >> 15) | (sum << 17)) +% SNAPPY_MASK_DELTA;
}

/// Unmasks a Snappy-masked CRC32C checksum back to the raw CRC32C value.
pub fn unmaskChecksum(masked_val: u32): u32 {
    const rot = masked_val -% SNAPPY_MASK_DELTA;
    return (rot >> 17) | (rot << 15);
}

/// Rolling CRC32C checksummer used in FST v3 binary headers and footers.
pub struct CheckSummer {
    pub sum: u32,

    pub static fn init(): CheckSummer {
        return CheckSummer { sum: 0 };
    }

    pub fn reset(*_) {
        _.sum = 0;
    }

    pub fn update(*_, buf: []const u8) {
        _.sum = crc32cUpdate(_.sum, buf);
    }

    pub fn updateByte(*_, b: u8) {
        const arr: [1]u8 = [ b ];
        _.sum = crc32cUpdate(_.sum, &arr);
    }

    /// Returns the Snappy-masked CRC32C checksum stored in FST v3 footers.
    pub fn masked(): u32 {
        return maskChecksum(_.sum);
    }

    /// Returns the raw unmasked CRC32C value.
    pub fn raw(): u32 {
        return _.sum;
    }
}

/// One-shot masked CRC32C checksum over `buf`.
pub fn maskedCrc32c(buf: []const u8): u32 {
    let cs = CheckSummer.init();
    cs.update(buf);
    return cs.masked();
}
