// Non-portable in-memory Rapidhash core, branch hints, and global secrets management.
// 1:1 port of `rapidhash/src/inner/rapid_const.rs`, `inner/seeding.rs`, and `util/hints.rs`.

import {
    DEFAULT_SEED,
    DEFAULT_SECRETS,
    rapidMixNp,
    rapidMumNp,
    readU32Np,
    readU64Np,
    premixSeed,
    rapidhashSeedV23,
} from "./util.cp";

/// Branch prediction hint mirroring `util::hints::likely`.
pub fn likely(cond: bool): bool {
    return cond;
}

/// Branch prediction hint mirroring `util::hints::unlikely`.
pub fn unlikely(cond: bool): bool {
    return cond;
}

/// Non-portable in-memory rapidhash core finish step (`inner::rapid_const::rapidhash_finish`).
pub fn rapidhashInnerFinish(a: u64, b: u64, remainder: u64, secrets: [7]u64, protected: bool): u64 {
    return rapidMixNp(a ^ 0xaaaaaaaaaaaaaaaa, b ^ secrets[1] ^ remainder, protected);
}

/// Non-portable in-memory rapidhash core cold path (>16 bytes).
/// Mirrors `inner::rapid_const::rapidhash_core_cold`.
fn rapidhashInnerCoreCold(
    seed_in: u64,
    secrets: [7]u64,
    data: []const u8,
    avalanche: bool,
    compact: bool,
    protected: bool,
): u64 {
    let seed = seed_in;
    let a: u64 = 0;
    let b: u64 = 0;
    let slice = data;

    if (unlikely(slice.len > 112)) {
        let see1 = seed;
        let see2 = seed;
        let see3 = seed;
        let see4 = seed;
        let see5 = seed;
        let see6 = seed;

        if (!compact) {
            while (slice.len > 224) {
                seed = rapidMixNp(readU64Np(slice, 0) ^ secrets[0], readU64Np(slice, 8) ^ seed, protected);
                see1 = rapidMixNp(readU64Np(slice, 16) ^ secrets[1], readU64Np(slice, 24) ^ see1, protected);
                see2 = rapidMixNp(readU64Np(slice, 32) ^ secrets[2], readU64Np(slice, 40) ^ see2, protected);
                see3 = rapidMixNp(readU64Np(slice, 48) ^ secrets[3], readU64Np(slice, 56) ^ see3, protected);
                see4 = rapidMixNp(readU64Np(slice, 64) ^ secrets[4], readU64Np(slice, 72) ^ see4, protected);
                see5 = rapidMixNp(readU64Np(slice, 80) ^ secrets[5], readU64Np(slice, 88) ^ see5, protected);
                see6 = rapidMixNp(readU64Np(slice, 96) ^ secrets[6], readU64Np(slice, 104) ^ see6, protected);

                seed = rapidMixNp(readU64Np(slice, 112) ^ secrets[0], readU64Np(slice, 120) ^ seed, protected);
                see1 = rapidMixNp(readU64Np(slice, 128) ^ secrets[1], readU64Np(slice, 136) ^ see1, protected);
                see2 = rapidMixNp(readU64Np(slice, 144) ^ secrets[2], readU64Np(slice, 152) ^ see2, protected);
                see3 = rapidMixNp(readU64Np(slice, 160) ^ secrets[3], readU64Np(slice, 168) ^ see3, protected);
                see4 = rapidMixNp(readU64Np(slice, 176) ^ secrets[4], readU64Np(slice, 184) ^ see4, protected);
                see5 = rapidMixNp(readU64Np(slice, 192) ^ secrets[5], readU64Np(slice, 200) ^ see5, protected);
                see6 = rapidMixNp(readU64Np(slice, 208) ^ secrets[6], readU64Np(slice, 216) ^ see6, protected);

                slice = slice[224..slice.len];
            }

            if (slice.len > 112) {
                seed = rapidMixNp(readU64Np(slice, 0) ^ secrets[0], readU64Np(slice, 8) ^ seed, protected);
                see1 = rapidMixNp(readU64Np(slice, 16) ^ secrets[1], readU64Np(slice, 24) ^ see1, protected);
                see2 = rapidMixNp(readU64Np(slice, 32) ^ secrets[2], readU64Np(slice, 40) ^ see2, protected);
                see3 = rapidMixNp(readU64Np(slice, 48) ^ secrets[3], readU64Np(slice, 56) ^ see3, protected);
                see4 = rapidMixNp(readU64Np(slice, 64) ^ secrets[4], readU64Np(slice, 72) ^ see4, protected);
                see5 = rapidMixNp(readU64Np(slice, 80) ^ secrets[5], readU64Np(slice, 88) ^ see5, protected);
                see6 = rapidMixNp(readU64Np(slice, 96) ^ secrets[6], readU64Np(slice, 104) ^ see6, protected);
                slice = slice[112..slice.len];
            }
        } else {
            while (slice.len > 112) {
                seed = rapidMixNp(readU64Np(slice, 0) ^ secrets[0], readU64Np(slice, 8) ^ seed, protected);
                see1 = rapidMixNp(readU64Np(slice, 16) ^ secrets[1], readU64Np(slice, 24) ^ see1, protected);
                see2 = rapidMixNp(readU64Np(slice, 32) ^ secrets[2], readU64Np(slice, 40) ^ see2, protected);
                see3 = rapidMixNp(readU64Np(slice, 48) ^ secrets[3], readU64Np(slice, 56) ^ see3, protected);
                see4 = rapidMixNp(readU64Np(slice, 64) ^ secrets[4], readU64Np(slice, 72) ^ see4, protected);
                see5 = rapidMixNp(readU64Np(slice, 80) ^ secrets[5], readU64Np(slice, 88) ^ see5, protected);
                see6 = rapidMixNp(readU64Np(slice, 96) ^ secrets[6], readU64Np(slice, 104) ^ see6, protected);
                slice = slice[112..slice.len];
            }
        }

        seed ^= see1;
        see2 ^= see3;
        see4 ^= see5;
        seed ^= see6;
        see2 ^= see4;
        seed ^= see2;
    }

    if (slice.len > 16) {
        seed = rapidMixNp(readU64Np(slice, 0) ^ secrets[2], readU64Np(slice, 8) ^ seed, protected);
        if (slice.len > 32) {
            seed = rapidMixNp(readU64Np(slice, 16) ^ secrets[2], readU64Np(slice, 24) ^ seed, protected);
            if (slice.len > 48) {
                seed = rapidMixNp(readU64Np(slice, 32) ^ secrets[1], readU64Np(slice, 40) ^ seed, protected);
                if (slice.len > 64) {
                    seed = rapidMixNp(readU64Np(slice, 48) ^ secrets[1], readU64Np(slice, 56) ^ seed, protected);
                    if (slice.len > 80) {
                        seed = rapidMixNp(readU64Np(slice, 64) ^ secrets[2], readU64Np(slice, 72) ^ seed, protected);
                        if (slice.len > 96) {
                            seed = rapidMixNp(readU64Np(slice, 80) ^ secrets[1], readU64Np(slice, 88) ^ seed, protected);
                        }
                    }
                }
            }
        }
    }

    a ^= readU64Np(data, data.len - 16) ^ @as(u64, slice.len);
    b ^= readU64Np(data, data.len - 8);

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMumNp(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashInnerFinish(a, b, @as(u64, slice.len), secrets, protected);
    }
    return a ^ b;
}

/// Non-portable in-memory rapidhash core (`inner::rapid_const::rapidhash_core`).
pub fn rapidhashInnerCore(
    seed_in: u64,
    secrets: [7]u64,
    data: []const u8,
    avalanche: bool,
    compact: bool,
    protected: bool,
): u64 {
    let seed = seed_in;
    let a: u64 = 0;
    let b: u64 = 0;

    if (likely(data.len <= 16)) {
        if (data.len >= 4) {
            seed ^= @as(u64, data.len);
            if (data.len >= 8) {
                const plast = data.len - 8;
                a ^= readU64Np(data, 0);
                b ^= readU64Np(data, plast);
            } else {
                const plast = data.len - 4;
                a ^= @as(u64, readU32Np(data, 0));
                b ^= @as(u64, readU32Np(data, plast));
            }
        } else if (data.len > 0) {
            a ^= (@as(u64, data[0]) << 45) | @as(u64, data[data.len - 1]);
            b ^= @as(u64, data[data.len >> 1]);
        }
    } else {
        return rapidhashInnerCoreCold(seed, secrets, data, avalanche, compact, protected);
    }

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMumNp(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashInnerFinish(a, b, @as(u64, data.len), secrets, protected);
    }
    return a ^ b;
}

/// Global secrets container mirroring `inner::seeding::secrets::GlobalSecrets`.
pub struct GlobalSecrets {
    pub global_seed: u64 = 0;
    pub secrets: [7]u64 = DEFAULT_SECRETS;

    /// Construct from fixed C++ defaults.
    pub static fn fixed(): GlobalSecrets {
        return GlobalSecrets {
            global_seed: rapidhashSeedV23(DEFAULT_SEED),
            secrets: DEFAULT_SECRETS,
        };
    }

    /// Construct randomized secrets from an entropy value.
    pub static fn fromEntropy(entropy: u64): GlobalSecrets {
        const s0 = premixSeed(entropy ^ DEFAULT_SECRETS[0], 0);
        let secs: [7]u64 = DEFAULT_SECRETS;
        secs[0] = premixSeed(s0, 0);
        secs[1] = premixSeed(secs[0], 1);
        secs[2] = premixSeed(secs[1], 2);
        secs[3] = premixSeed(secs[2], 3);
        secs[4] = premixSeed(secs[3], 4);
        secs[5] = premixSeed(secs[4], 5);
        secs[6] = premixSeed(secs[5], 6);
        return GlobalSecrets {
            global_seed: rapidhashSeedV23(s0),
            secrets: secs,
        };
    }

    /// Retrieve the 7-element secrets array.
    pub fn get(): [7]u64 {
        return _.secrets;
    }

    /// Retrieve the global seed.
    pub fn getGlobalSeed(): u64 {
        return _.global_seed;
    }
}
