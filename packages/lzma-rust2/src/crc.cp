// lzma-rust2/src/crc.cp
// Table-driven CRC-32 (IEEE 802.3), CRC-64 (ECMA-182), and SHA-256 integrity checks
// matching crates.io/lzma-rust2@0.26.0 (src/crc.rs & src/xz.rs).

const std = @import("std");
import { writeU32LE, writeU64LE } from "cap:bin";

/// XZ integrity check type ID (`CheckType`).
pub enum CheckType: u8 {
    None = 0x00,
    Crc32 = 0x01,
    Crc64 = 0x04,
    Sha256 = 0x0A,

    pub fn size(): usize {
        return switch (_) {
            CheckType.None => 0,
            CheckType.Crc32 => 4,
            CheckType.Crc64 => 8,
            CheckType.Sha256 => 32,
        };
    }

    pub static fn fromId(id: u8): CheckType? {
        return switch (id) {
            0x00 => CheckType.None,
            0x01 => CheckType.Crc32,
            0x04 => CheckType.Crc64,
            0x0A => CheckType.Sha256,
            else => null,
        };
    }
}

fn makeCrc32Table(): [256]u32 {
    @setEvalBranchQuota(10000);
    let tbl: [256]u32 = [0; 256];
    let i: usize = 0;
    while (i < 256) {
        let c: u32 = @intCast(i);
        let k: usize = 0;
        while (k < 8) {
            if ((c & 1) != 0) {
                c = 0xEDB88320 ^ (c >> 1);
            } else {
                c >>= 1;
            }
            k += 1;
        }
        tbl[i] = c;
        i += 1;
    }
    return tbl;
}

fn makeCrc64Table(): [256]u64 {
    @setEvalBranchQuota(10000);
    let tbl: [256]u64 = [0; 256];
    let i: usize = 0;
    while (i < 256) {
        let c: u64 = @intCast(i);
        let k: usize = 0;
        while (k < 8) {
            if ((c & 1) != 0) {
                c = 0xC96C5795D7870F42 ^ (c >> 1);
            } else {
                c >>= 1;
            }
            k += 1;
        }
        tbl[i] = c;
        i += 1;
    }
    return tbl;
}

pub const CRC32_TABLE: [256]u32 = makeCrc32Table();
pub const CRC64_TABLE: [256]u64 = makeCrc64Table();

/// Streaming IEEE 802.3 CRC-32 hasher.
pub struct Crc32Hasher {
    pub state: u32,

    pub static fn init(): Crc32Hasher {
        return Crc32Hasher { state: 0xFFFFFFFF };
    }

    pub fn update(*_, data: []const u8) {
        let c = _.state;
        for (b of data) {
            const idx: usize = ((c ^ (b as u32)) & 0xFF) as usize;
            c = CRC32_TABLE[idx] ^ (c >> 8);
        }
        _.state = c;
    }

    pub fn finalize(): u32 {
        return ~_.state;
    }

    pub fn reset(*_) {
        _.state = 0xFFFFFFFF;
    }
}

/// One-shot IEEE 802.3 CRC-32.
pub fn crc32(data: []const u8): u32 {
    let h = Crc32Hasher.init();
    h.update(data);
    return h.finalize();
}

/// Streaming ECMA-182 CRC-64 hasher (XZ default check).
pub struct Crc64Hasher {
    pub state: u64,

    pub static fn init(): Crc64Hasher {
        return Crc64Hasher { state: 0xFFFFFFFFFFFFFFFF };
    }

    pub fn update(*_, data: []const u8) {
        let c = _.state;
        for (b of data) {
            const idx: usize = ((c ^ (b as u64)) & 0xFF) as usize;
            c = CRC64_TABLE[idx] ^ (c >> 8);
        }
        _.state = c;
    }

    pub fn finalize(): u64 {
        return ~_.state;
    }

    pub fn reset(*_) {
        _.state = 0xFFFFFFFFFFFFFFFF;
    }
}

/// One-shot ECMA-182 CRC-64.
pub fn crc64(data: []const u8): u64 {
    let h = Crc64Hasher.init();
    h.update(data);
    return h.finalize();
}

/// Unified XZ integrity check accumulator supporting None, CRC32, CRC64, and SHA256.
pub struct ChecksumState {
    pub check_type: CheckType,
    pub crc32_state: Crc32Hasher,
    pub crc64_state: Crc64Hasher,
    pub sha256_state: std.crypto.hash.sha2.Sha256,

    pub static fn init(check_type: CheckType): ChecksumState {
        return ChecksumState {
            check_type: check_type,
            crc32_state: Crc32Hasher.init(),
            crc64_state: Crc64Hasher.init(),
            sha256_state: std.crypto.hash.sha2.Sha256.init(.{}),
        };
    }

    pub fn update(*_, data: []const u8) {
        switch (_.check_type) {
            CheckType.None => {},
            CheckType.Crc32 => _.crc32_state.update(data),
            CheckType.Crc64 => _.crc64_state.update(data),
            CheckType.Sha256 => _.sha256_state.update(data),
        }
    }

    /// Writes the finalized check bytes into `out` (up to 32 bytes) and returns the written length.
    pub fn finalize(*_, out: *[32]u8): usize {
        switch (_.check_type) {
            CheckType.None => return 0,
            CheckType.Crc32 => {
                * = writeU32LE(out[0..], 0, _.crc32_state.finalize());
                return 4;
            },
            CheckType.Crc64 => {
                * = writeU64LE(out[0..], 0, _.crc64_state.finalize());
                return 8;
            },
            CheckType.Sha256 => {
                _.sha256_state.final(out);
                return 32;
            },
        }
    }
}

export {
    CheckType,
    CRC32_TABLE,
    CRC64_TABLE,
    Crc32Hasher,
    crc32,
    Crc64Hasher,
    crc64,
    ChecksumState,
};
