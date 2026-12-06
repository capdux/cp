// Rapidhash V2 (v2.0, v2.1, v2.2): portable hashing, secrets, and file hashing.
// 1:1 port of `rapidhash/src/v2/{mod.rs,seed.rs,rapid_const.rs,rapid_file.rs}`.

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

/// Hold the seed and 7 secrets used by rapidhash V2.
/// Mirrors `rapidhash::v2::RapidSecrets`.
pub struct RapidSecretsV2 {
    /// The core rapidhash seed.
    pub seed: u64 = 0;
    /// The 7 secrets used in the V2 hashing process.
    pub secrets: [7]u64 = DEFAULT_SECRETS;

    /// Generate secrets from a given randomized seed (`RapidSecrets::seed`).
    pub static fn fromSeed(seed_in: u64): RapidSecretsV2 {
        const s = premixSeed(seed_in, 0);
        let secs: [7]u64 = [0, 0, 0, 0, 0, 0, 0];
        secs[0] = premixSeed(s, 0);
        secs[1] = premixSeed(secs[0], 1);
        secs[2] = premixSeed(secs[1], 2);
        secs[3] = premixSeed(secs[2], 3);
        secs[4] = premixSeed(secs[3], 4);
        secs[5] = premixSeed(secs[4], 5);
        secs[6] = premixSeed(secs[5], 6);
        return RapidSecretsV2 {
            seed: s,
            secrets: secs,
        };
    }

    /// Creates a new `RapidSecretsV2` with a different seed and the same secrets.
    pub fn reseed(): RapidSecretsV2 {
        return RapidSecretsV2 {
            seed: premixSeed(_.seed, 6),
            secrets: _.secrets,
        };
    }

    /// Creates a new `RapidSecretsV2` compatible with the C++ V2 implementation (`seed_cpp`).
    pub static fn seedCpp(seed_in: u64): RapidSecretsV2 {
        return RapidSecretsV2 {
            seed: rapidhashSeedV23(seed_in),
            secrets: DEFAULT_SECRETS,
        };
    }

    /// Default C++ V2 secrets (`DEFAULT_RAPID_SECRETS`).
    pub static fn defaultSecrets(): RapidSecretsV2 {
        return RapidSecretsV2.seedCpp(DEFAULT_SEED);
    }

    /// Equality comparison.
    pub fn eql(other: RapidSecretsV2): bool {
        if (_.seed != other.seed) return false;
        let i: usize = 0;
        while (i < 7) {
            if (_.secrets[i] != other.secrets[i]) return false;
            i += 1;
        }
        return true;
    }
}

/// Rapidhash V2 final avalanche mix step.
pub fn rapidhashV2Finish(a: u64, b: u64, len: u64, secrets: [7]u64, protected: bool): u64 {
    return rapidMix(a ^ 0xaaaaaaaaaaaaaaaa ^ len, b ^ secrets[1], protected);
}

/// Medium path (17..=64 bytes) for Rapidhash V2.
/// Mirrors `v2::rapid_const::rapidhash_core_17_64`.
fn rapidhashV2Core17_64(
    seed_in: u64,
    secrets: [7]u64,
    data: []const u8,
    minor: u8,
    avalanche: bool,
    protected: bool,
): u64 {
    let seed = seed_in;
    let a: u64 = 0;
    let b: u64 = 0;

    seed = rapidMix(readU64(data, 0) ^ secrets[0], readU64(data, 8) ^ seed, protected);
    if (data.len > 32) {
        seed = rapidMix(readU64(data, 16) ^ secrets[1], readU64(data, 24) ^ seed, protected);
        if (data.len > 48) {
            const idx: usize = if (minor < 2) 0 else 1;
            seed = rapidMix(readU64(data, 32) ^ secrets[idx], readU64(data, 40) ^ seed, protected);
        }
    }

    a ^= readU64(data, data.len - 16);
    b ^= readU64(data, data.len - 8);

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV2Finish(a, b, @as(u64, data.len), secrets, protected);
    }
    return a ^ b;
}

/// Long path (>56 or >64 bytes) for Rapidhash V2.
/// Mirrors `v2::rapid_const::rapidhash_core_cold`.
fn rapidhashV2CoreCold(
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

    let see1 = seed;
    let see2 = seed;
    let see3 = seed;
    let see4 = seed;
    let see5 = seed;
    let see6 = seed;

    if (!compact) {
        while (slice.len >= 224) {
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

        if (slice.len >= 112) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
            see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
            see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
            see3 = rapidMix(readU64(slice, 48) ^ secrets[3], readU64(slice, 56) ^ see3, protected);
            see4 = rapidMix(readU64(slice, 64) ^ secrets[4], readU64(slice, 72) ^ see4, protected);
            see5 = rapidMix(readU64(slice, 80) ^ secrets[5], readU64(slice, 88) ^ see5, protected);
            see6 = rapidMix(readU64(slice, 96) ^ secrets[6], readU64(slice, 104) ^ see6, protected);
            slice = slice[112..slice.len];
        }

        if (slice.len >= 48) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
            see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
            see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
            slice = slice[48..slice.len];

            if (slice.len >= 48) {
                seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                slice = slice[48..slice.len];
            }
        }
    } else {
        while (slice.len >= 112) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
            see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
            see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
            see3 = rapidMix(readU64(slice, 48) ^ secrets[3], readU64(slice, 56) ^ see3, protected);
            see4 = rapidMix(readU64(slice, 64) ^ secrets[4], readU64(slice, 72) ^ see4, protected);
            see5 = rapidMix(readU64(slice, 80) ^ secrets[5], readU64(slice, 88) ^ see5, protected);
            see6 = rapidMix(readU64(slice, 96) ^ secrets[6], readU64(slice, 104) ^ see6, protected);
            slice = slice[112..slice.len];
        }

        while (slice.len >= 48) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
            see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
            see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
            slice = slice[48..slice.len];
        }
    }

    see3 ^= see4;
    see5 ^= see6;
    seed ^= see1;
    see3 ^= see2;
    seed ^= see5;
    seed ^= see3;

    if (slice.len > 16) {
        seed = rapidMix(readU64(slice, 0) ^ secrets[2], readU64(slice, 8) ^ seed, protected);
        if (slice.len > 32) {
            seed = rapidMix(readU64(slice, 16) ^ secrets[2], readU64(slice, 24) ^ seed, protected);
        }
    }

    a ^= readU64(data, data.len - 16);
    b ^= readU64(data, data.len - 8);

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV2Finish(a, b, @as(u64, data.len), secrets, protected);
    }
    return a ^ b;
}

/// Core Rapidhash V2 algorithm supporting minor versions 0, 1, 2.
/// Mirrors `v2::rapid_const::rapidhash_core`.
pub fn rapidhashV2Core(
    seed_in: u64,
    secrets: [7]u64,
    data: []const u8,
    minor: u8,
    avalanche: bool,
    compact: bool,
    protected: bool,
): u64 {
    let seed = seed_in ^ @as(u64, data.len);
    let a: u64 = 0;
    let b: u64 = 0;

    if (data.len <= 16) {
        if (data.len >= 4) {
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
            if (minor < 2) {
                a ^= (@as(u64, data[0]) << 56) | (@as(u64, data[data.len >> 1]) << 32) | @as(u64, data[data.len - 1]);
            } else {
                a ^= (@as(u64, data[0]) << 56) | @as(u64, data[data.len - 1]);
                b ^= @as(u64, data[data.len >> 1]);
            }
        }
    } else if ((minor == 0 && data.len <= 56) || (minor > 0 && data.len <= 64)) {
        return rapidhashV2Core17_64(seed, secrets, data, minor, avalanche, protected);
    } else {
        return rapidhashV2CoreCold(seed, secrets, data, avalanche, compact, protected);
    }

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV2Finish(a, b, @as(u64, data.len), secrets, protected);
    }
    return a ^ b;
}

/// Rapidhash V2.2 a single byte stream with the default seed.
pub fn rapidhashV2_2(data: []const u8): u64 {
    const defaults = RapidSecretsV2.defaultSecrets();
    return rapidhashV2Core(defaults.seed, defaults.secrets, data, 2, true, false, false);
}

/// Rapidhash V2.2 a single byte stream with custom secrets.
pub fn rapidhashV2_2Seeded(data: []const u8, secrets: RapidSecretsV2): u64 {
    return rapidhashV2Core(secrets.seed, secrets.secrets, data, 2, true, false, false);
}

/// Rapidhash V2 with explicit minor version (0, 1, or 2) and flags.
pub fn rapidhashV2Inline(
    data: []const u8,
    secrets: RapidSecretsV2,
    minor: u8,
    avalanche: bool,
    compact: bool,
    protected: bool,
): u64 {
    return rapidhashV2Core(secrets.seed, secrets.secrets, data, minor, avalanche, compact, protected);
}

/// File-style V2.2 hashing over a byte buffer (`rapidhash_v2_2_file`).
pub fn rapidhashV2_2File(data: []const u8): u64 {
    return rapidhashV2_2(data);
}

/// File-style V2.2 hashing with custom secrets (`rapidhash_v2_2_file_seeded`).
pub fn rapidhashV2_2FileSeeded(data: []const u8, secrets: RapidSecretsV2): u64 {
    return rapidhashV2_2Seeded(data, secrets);
}

/// File-style V2 hashing with minor version and `protected` flag (`rapidhash_v2_file_inline`).
pub fn rapidhashV2FileInline(data: []const u8, secrets: RapidSecretsV2, minor: u8, protected: bool): u64 {
    return rapidhashV2Inline(data, secrets, minor, true, false, protected);
}
