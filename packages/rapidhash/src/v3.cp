// Rapidhash V3 (standard, Micro, Nano): portable hashing, secrets, and file hashing.
// 1:1 port of `rapidhash/src/v3/{mod.rs,seed.rs,rapid_const.rs,rapid_file.rs}`.

import {
    DEFAULT_SEED,
    DEFAULT_SECRETS,
    rapidMix,
    rapidMum,
    readU32,
    readU64,
    premixSeed,
    rapidhashSeedV23,
} from "./util.cp";

/// Hold the seed and 7 secrets used by rapidhash V3.
/// Mirrors `rapidhash::v3::RapidSecrets`.
pub struct RapidSecrets {
    /// The core rapidhash seed.
    pub seed: u64 = 0;
    /// The 7 secrets used in the V3 hashing process.
    pub secrets: [7]u64 = DEFAULT_SECRETS;

    /// Generate secrets from a given randomized seed (`RapidSecrets::seed`).
    pub static fn fromSeed(seed_in: u64): RapidSecrets {
        const s = premixSeed(seed_in, 0);
        let secs: [7]u64 = [0, 0, 0, 0, 0, 0, 0];
        secs[0] = premixSeed(s, 0);
        secs[1] = premixSeed(secs[0], 1);
        secs[2] = premixSeed(secs[1], 2);
        secs[3] = premixSeed(secs[2], 3);
        secs[4] = premixSeed(secs[3], 4);
        secs[5] = premixSeed(secs[4], 5);
        secs[6] = premixSeed(secs[5], 6);
        return RapidSecrets {
            seed: s,
            secrets: secs,
        };
    }

    /// Creates a new `RapidSecrets` with a different seed and the same secrets.
    pub fn reseed(): RapidSecrets {
        return RapidSecrets {
            seed: premixSeed(_.seed, 6),
            secrets: _.secrets,
        };
    }

    /// Creates a new `RapidSecrets` compatible with the C++ V3 implementation (`seed_cpp`).
    pub static fn seedCpp(seed_in: u64): RapidSecrets {
        return RapidSecrets {
            seed: rapidhashSeedV23(seed_in),
            secrets: DEFAULT_SECRETS,
        };
    }

    /// Default C++ V3 secrets (`DEFAULT_RAPID_SECRETS`).
    pub static fn defaultSecrets(): RapidSecrets {
        return RapidSecrets.seedCpp(DEFAULT_SEED);
    }

    /// Equality comparison.
    pub fn eql(other: RapidSecrets): bool {
        if (_.seed != other.seed) return false;
        let i: usize = 0;
        while (i < 7) {
            if (_.secrets[i] != other.secrets[i]) return false;
            i += 1;
        }
        return true;
    }
}

/// Rapidhash V3 final avalanche mix step.
pub fn rapidhashV3Finish(a: u64, b: u64, remainder: u64, secrets: [7]u64, protected: bool): u64 {
    return rapidMix(a ^ 0xaaaaaaaaaaaaaaaa, b ^ secrets[1] ^ remainder, protected);
}

/// Cold path (>16 bytes) for Rapidhash V3.
/// Mirrors `v3::rapid_const::rapidhash_core_cold`.
fn rapidhashV3CoreCold(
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

    if (slice.len > 112) {
        let see1 = seed;
        let see2 = seed;
        let see3 = seed;
        let see4 = seed;
        let see5 = seed;
        let see6 = seed;

        if (!compact) {
            while (slice.len > 224) {
                seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                see3 = rapidMix(readU64(slice, 48) ^ secrets[3], readU64(slice, 56) ^ see3, protected);
                see4 = rapidMix(readU64(slice, 64) ^ secrets[4], readU64(slice, 72) ^ see4, protected);
                see5 = rapidMix(readU64(slice, 80) ^ secrets[5], readU64(slice, 88) ^ see5, protected);
                see6 = rapidMix(readU64(slice, 96) ^ secrets[6], readU64(slice, 104) ^ see6, protected);

                seed = rapidMix(readU64(slice, 112) ^ secrets[0], readU64(slice, 120) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 128) ^ secrets[1], readU64(slice, 136) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 144) ^ secrets[2], readU64(slice, 152) ^ see2, protected);
                see3 = rapidMix(readU64(slice, 160) ^ secrets[3], readU64(slice, 168) ^ see3, protected);
                see4 = rapidMix(readU64(slice, 176) ^ secrets[4], readU64(slice, 184) ^ see4, protected);
                see5 = rapidMix(readU64(slice, 192) ^ secrets[5], readU64(slice, 200) ^ see5, protected);
                see6 = rapidMix(readU64(slice, 208) ^ secrets[6], readU64(slice, 216) ^ see6, protected);

                slice = slice[224..slice.len];
            }

            if (slice.len > 112) {
                seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                see3 = rapidMix(readU64(slice, 48) ^ secrets[3], readU64(slice, 56) ^ see3, protected);
                see4 = rapidMix(readU64(slice, 64) ^ secrets[4], readU64(slice, 72) ^ see4, protected);
                see5 = rapidMix(readU64(slice, 80) ^ secrets[5], readU64(slice, 88) ^ see5, protected);
                see6 = rapidMix(readU64(slice, 96) ^ secrets[6], readU64(slice, 104) ^ see6, protected);
                slice = slice[112..slice.len];
            }
        } else {
            while (slice.len > 112) {
                seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                see3 = rapidMix(readU64(slice, 48) ^ secrets[3], readU64(slice, 56) ^ see3, protected);
                see4 = rapidMix(readU64(slice, 64) ^ secrets[4], readU64(slice, 72) ^ see4, protected);
                see5 = rapidMix(readU64(slice, 80) ^ secrets[5], readU64(slice, 88) ^ see5, protected);
                see6 = rapidMix(readU64(slice, 96) ^ secrets[6], readU64(slice, 104) ^ see6, protected);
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
        seed = rapidMix(readU64(slice, 0) ^ secrets[2], readU64(slice, 8) ^ seed, protected);
        if (slice.len > 32) {
            seed = rapidMix(readU64(slice, 16) ^ secrets[2], readU64(slice, 24) ^ seed, protected);
            if (slice.len > 48) {
                seed = rapidMix(readU64(slice, 32) ^ secrets[1], readU64(slice, 40) ^ seed, protected);
                if (slice.len > 64) {
                    seed = rapidMix(readU64(slice, 48) ^ secrets[1], readU64(slice, 56) ^ seed, protected);
                    if (slice.len > 80) {
                        seed = rapidMix(readU64(slice, 64) ^ secrets[2], readU64(slice, 72) ^ seed, protected);
                        if (slice.len > 96) {
                            seed = rapidMix(readU64(slice, 80) ^ secrets[1], readU64(slice, 88) ^ seed, protected);
                        }
                    }
                }
            }
        }
    }

    a ^= readU64(data, data.len - 16) ^ @as(u64, slice.len);
    b ^= readU64(data, data.len - 8);

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV3Finish(a, b, @as(u64, slice.len), secrets, protected);
    }
    return a ^ b;
}

/// Core Rapidhash V3 algorithm.
/// Mirrors `v3::rapid_const::rapidhash_core`.
pub fn rapidhashV3Core(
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

    if (data.len <= 16) {
        if (data.len >= 4) {
            seed ^= @as(u64, data.len);
            if (data.len >= 8) {
                const plast = data.len - 8;
                a ^= readU64(data, 0);
                b ^= readU64(data, plast);
            } else {
                const plast = data.len - 4;
                a ^= @as(u64, readU32(data, 0));
                b ^= @as(u64, readU32(data, plast));
            }
        } else if (data.len > 0) {
            a ^= (@as(u64, data[0]) << 45) | @as(u64, data[data.len - 1]);
            b ^= @as(u64, data[data.len >> 1]);
        }
    } else {
        return rapidhashV3CoreCold(seed, secrets, data, avalanche, compact, protected);
    }

    const remainder: u64 = @as(u64, data.len);
    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV3Finish(a, b, remainder, secrets, protected);
    }
    return a ^ b;
}

/// Core Rapidhash V3 Micro algorithm (80-byte loop, compact code size).
/// Mirrors `v3::rapid_const::rapidhash_micro_core`.
pub fn rapidhashV3MicroCore(
    seed_in: u64,
    secrets: [7]u64,
    data: []const u8,
    avalanche: bool,
    protected: bool,
): u64 {
    let seed = seed_in;
    let a: u64 = 0;
    let b: u64 = 0;
    let remainder: u64 = 0;

    if (data.len <= 16) {
        if (data.len >= 4) {
            seed ^= @as(u64, data.len);
            if (data.len >= 8) {
                const plast = data.len - 8;
                a ^= readU64(data, 0);
                b ^= readU64(data, plast);
            } else {
                const plast = data.len - 4;
                a ^= @as(u64, readU32(data, 0));
                b ^= @as(u64, readU32(data, plast));
            }
        } else if (data.len > 0) {
            a ^= (@as(u64, data[0]) << 45) | @as(u64, data[data.len - 1]);
            b ^= @as(u64, data[data.len >> 1]);
        }
        remainder = @as(u64, data.len);
    } else {
        let slice = data;
        if (slice.len > 80) {
            let see1 = seed;
            let see2 = seed;
            let see3 = seed;
            let see4 = seed;

            while (slice.len > 80) {
                seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                see3 = rapidMix(readU64(slice, 48) ^ secrets[3], readU64(slice, 56) ^ see3, protected);
                see4 = rapidMix(readU64(slice, 64) ^ secrets[4], readU64(slice, 72) ^ see4, protected);
                slice = slice[80..slice.len];
            }

            seed ^= see1;
            see2 ^= see3;
            seed ^= see4;
            seed ^= see2;
        }

        if (slice.len > 16) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[2], readU64(slice, 8) ^ seed, protected);
            if (slice.len > 32) {
                seed = rapidMix(readU64(slice, 16) ^ secrets[2], readU64(slice, 24) ^ seed, protected);
                if (slice.len > 48) {
                    seed = rapidMix(readU64(slice, 32) ^ secrets[1], readU64(slice, 40) ^ seed, protected);
                    if (slice.len > 64) {
                        seed = rapidMix(readU64(slice, 48) ^ secrets[1], readU64(slice, 56) ^ seed, protected);
                    }
                }
            }
        }

        remainder = @as(u64, slice.len);
        a ^= readU64(data, data.len - 16) ^ remainder;
        b ^= readU64(data, data.len - 8);
    }

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV3Finish(a, b, remainder, secrets, protected);
    }
    return a ^ b;
}

/// Core Rapidhash V3 Nano algorithm (48-byte loop, minimal code size).
/// Mirrors `v3::rapid_const::rapidhash_nano_core`.
pub fn rapidhashV3NanoCore(
    seed_in: u64,
    secrets: [7]u64,
    data: []const u8,
    avalanche: bool,
    protected: bool,
): u64 {
    let seed = seed_in;
    let a: u64 = 0;
    let b: u64 = 0;
    let remainder: u64 = 0;

    if (data.len <= 16) {
        if (data.len >= 4) {
            seed ^= @as(u64, data.len);
            if (data.len >= 8) {
                const plast = data.len - 8;
                a ^= readU64(data, 0);
                b ^= readU64(data, plast);
            } else {
                const plast = data.len - 4;
                a ^= @as(u64, readU32(data, 0));
                b ^= @as(u64, readU32(data, plast));
            }
        } else if (data.len > 0) {
            a ^= (@as(u64, data[0]) << 45) | @as(u64, data[data.len - 1]);
            b ^= @as(u64, data[data.len >> 1]);
        }
        remainder = @as(u64, data.len);
    } else {
        let slice = data;
        if (slice.len > 48) {
            let see1 = seed;
            let see2 = seed;

            while (slice.len > 48) {
                seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                slice = slice[48..slice.len];
            }

            seed ^= see1;
            seed ^= see2;
        }

        if (slice.len > 16) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[2], readU64(slice, 8) ^ seed, protected);
            if (slice.len > 32) {
                seed = rapidMix(readU64(slice, 16) ^ secrets[2], readU64(slice, 24) ^ seed, protected);
            }
        }

        remainder = @as(u64, slice.len);
        a ^= readU64(data, data.len - 16) ^ remainder;
        b ^= readU64(data, data.len - 8);
    }

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV3Finish(a, b, remainder, secrets, protected);
    }
    return a ^ b;
}

/// Rapidhash V3 a single byte stream with the default seed (`rapidhash_v3`).
pub fn rapidhashV3(data: []const u8): u64 {
    const defaults = RapidSecrets.defaultSecrets();
    return rapidhashV3Core(defaults.seed, defaults.secrets, data, true, false, false);
}

/// Rapidhash V3 a single byte stream with custom secrets (`rapidhash_v3_seeded`).
pub fn rapidhashV3Seeded(data: []const u8, secrets: RapidSecrets): u64 {
    return rapidhashV3Core(secrets.seed, secrets.secrets, data, true, false, false);
}

/// Rapidhash V3 with explicit `avalanche`, `compact`, `protected` options (`rapidhash_v3_inline`).
pub fn rapidhashV3Inline(
    data: []const u8,
    secrets: RapidSecrets,
    avalanche: bool,
    compact: bool,
    protected: bool,
): u64 {
    return rapidhashV3Core(secrets.seed, secrets.secrets, data, avalanche, compact, protected);
}

/// Rapidhash V3 Micro with explicit `avalanche` and `protected` options (`rapidhash_v3_micro_inline`).
pub fn rapidhashV3MicroInline(
    data: []const u8,
    secrets: RapidSecrets,
    avalanche: bool,
    protected: bool,
): u64 {
    return rapidhashV3MicroCore(secrets.seed, secrets.secrets, data, avalanche, protected);
}

/// Rapidhash V3 Nano with explicit `avalanche` and `protected` options (`rapidhash_v3_nano_inline`).
pub fn rapidhashV3NanoInline(
    data: []const u8,
    secrets: RapidSecrets,
    avalanche: bool,
    protected: bool,
): u64 {
    return rapidhashV3NanoCore(secrets.seed, secrets.secrets, data, avalanche, protected);
}

/// File-style V3 hashing over a byte buffer (`rapidhash_v3_file`).
pub fn rapidhashV3File(data: []const u8): u64 {
    return rapidhashV3(data);
}

/// File-style V3 hashing with custom secrets (`rapidhash_v3_file_seeded`).
pub fn rapidhashV3FileSeeded(data: []const u8, secrets: RapidSecrets): u64 {
    return rapidhashV3Seeded(data, secrets);
}

/// File-style V3 hashing with `protected` flag (`rapidhash_v3_file_inline`).
pub fn rapidhashV3FileInline(data: []const u8, secrets: RapidSecrets, protected: bool): u64 {
    return rapidhashV3Inline(data, secrets, true, false, protected);
}
