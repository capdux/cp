// CRC32 hashing utilities mirroring `crates.io/gix-features@0.50.0/src/hash.rs`.
// Uses IEEE 802.3 polynomial (0xEDB88320) matching `crc32fast` / Git packfile checksums.

const std = @import("std");

/// IEEE 802.3 reflected CRC-32 polynomial.
pub const CRC32_POLY: u32 = 0xEDB8_8320;

fn crc32TableEntry(index: u8): u32 {
    let c: u32 = @as(u32, index);
    let k: usize = 0;
    while (k < 8) {
        if ((c & 1) != 0) {
            c = CRC32_POLY ^ (c >> 1);
        } else {
            c = c >> 1;
        }
        k += 1;
    }
    return c;
}

/// Incremental IEEE CRC-32 hasher matching `crc32fast::Hasher`.
pub struct Crc32Hasher {
    state: u32,
    amount: u64,

    pub static fn new(): Crc32Hasher {
        return Crc32Hasher { state: 0, amount: 0 };
    }

    pub static fn newWithInitial(init_crc: u32): Crc32Hasher {
        return Crc32Hasher { state: init_crc, amount: 0 };
    }

    pub static fn newWithInitialLen(init_crc: u32, amount: u64): Crc32Hasher {
        return Crc32Hasher { state: init_crc, amount: amount };
    }

    pub fn update(*_, bytes: []const u8) {
        let crc: u32 = ~_.state;
        for (b of bytes) {
            const idx: u8 = @as(u8, @intCast((crc ^ @as(u32, b)) & 0xFF));
            crc = crc32TableEntry(idx) ^ (crc >> 8);
        }
        _.state = ~crc;
        _.amount += @as(u64, @intCast(bytes.len));
    }

    pub fn finalize(): u32 {
        return _.state;
    }

    pub fn reset(*_) {
        _.state = 0;
        _.amount = 0;
    }

    pub fn bytesHashed(): u64 {
        return _.amount;
    }
}

/// Compute a CRC32 hash from `bytes`, continuing from `previous_value` (0 on first chunk).
pub fn crc32Update(previous_value: u32, bytes: []const u8): u32 {
    let h = Crc32Hasher.newWithInitial(previous_value);
    h.update(bytes);
    return h.finalize();
}

/// Compute the IEEE CRC32 checksum of `bytes`.
pub fn crc32(bytes: []const u8): u32 {
    let h = Crc32Hasher.new();
    h.update(bytes);
    return h.finalize();
}

/// Compute Adler-32 checksum (used alongside zlib streams in git objects).
pub fn adler32Update(previous: u32, bytes: []const u8): u32 {
    const MOD_ADLER: u32 = 65521;
    let a: u32 = previous & 0xFFFF;
    let b: u32 = (previous >> 16) & 0xFFFF;
    for (byte of bytes) {
        a = (a + @as(u32, byte)) % MOD_ADLER;
        b = (b + a) % MOD_ADLER;
    }
    return (b << 16) | a;
}

pub fn adler32(bytes: []const u8): u32 {
    return adler32Update(1, bytes);
}

fn gf2MatrixTimes(mat: *const [32]u32, vec_in: u32): u32 {
    let sum: u32 = 0;
    let vec = vec_in;
    let idx: usize = 0;
    while (vec != 0) {
        if ((vec & 1) != 0) {
            sum ^= mat[idx];
        }
        vec >>= 1;
        idx += 1;
    }
    return sum;
}

fn gf2MatrixSquare(square: *[32]u32, mat: *const [32]u32) {
    let n: usize = 0;
    while (n < 32) {
        square[n] = gf2MatrixTimes(mat, mat[n]);
        n += 1;
    }
}

/// Combine two IEEE CRC-32 checksums (`crc1` over block 1, `crc2` over block 2 of length `len2`)
/// into the CRC-32 of their concatenation without re-hashing the data (O(log len2)).
pub fn crc32Combine(crc1_in: u32, crc2: u32, len2_in: u64): u32 {
    if (len2_in == 0) return crc1_in;
    let odd: [32]u32 = undefined;
    let even: [32]u32 = undefined;

    odd[0] = CRC32_POLY;
    let row: u32 = 1;
    let n: usize = 1;
    while (n < 32) {
        odd[n] = row;
        row <<= 1;
        n += 1;
    }

    gf2MatrixSquare(&even, &odd);
    gf2MatrixSquare(&odd, &even);

    let crc1 = crc1_in;
    let len2 = len2_in;
    while (len2 != 0) {
        gf2MatrixSquare(&even, &odd);
        if ((len2 & 1) != 0) {
            crc1 = gf2MatrixTimes(&even, crc1);
        }
        len2 >>= 1;
        if (len2 == 0) break;

        gf2MatrixSquare(&odd, &even);
        if ((len2 & 1) != 0) {
            crc1 = gf2MatrixTimes(&odd, crc1);
        }
        len2 >>= 1;
    }
    return crc1 ^ crc2;
}
