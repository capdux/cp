// Rapidhash V1: portable hashing, secrets, and file/chunked hashing.
// 1:1 port of `rapidhash/src/v1/{mod.rs,seed.rs,rapid_const.rs,rapid_file.rs}`.

import {
    DEFAULT_V1_SEED,
    DEFAULT_V1_SECRETS,
    rapidMix,
    rapidMum,
    readU32Combined,
    readU64,
    premixSeed,
    rapidhashSeedV1,
} from "./util.cp";

/// Hold the seed and 3 secrets used by rapidhash V1.
/// Mirrors `rapidhash::v1::RapidSecrets`.
pub struct RapidSecretsV1 {
    /// The core rapidhash seed.
    pub seed: u64 = 0;
    /// The 3 secrets used in the V1 hashing process.
    pub secrets: [3]u64 = DEFAULT_V1_SECRETS;

    /// Generate secrets from a given randomized seed (`RapidSecrets::seed`).
    pub static fn fromSeed(seed_in: u64): RapidSecretsV1 {
        const s = premixSeed(seed_in, 0);
        let secs: [3]u64 = [0, 0, 0];
        secs[0] = premixSeed(s, 0);
        secs[1] = premixSeed(secs[0], 1);
        secs[2] = premixSeed(secs[1], 2);
        return RapidSecretsV1 {
            seed: s,
            secrets: secs,
        };
    }

    /// Creates a new `RapidSecretsV1` with a different seed and the same secrets.
    pub fn reseed(): RapidSecretsV1 {
        return RapidSecretsV1 {
            seed: premixSeed(_.seed, 2),
            secrets: _.secrets,
        };
    }

    /// Creates a new `RapidSecretsV1` compatible with the C++ V1 implementation (`seed_cpp`).
    pub static fn seedCpp(seed_in: u64): RapidSecretsV1 {
        return RapidSecretsV1 {
            seed: rapidhashSeedV1(seed_in),
            secrets: DEFAULT_V1_SECRETS,
        };
    }

    /// Default C++ V1 secrets (`DEFAULT_RAPID_SECRETS`).
    pub static fn defaultSecrets(): RapidSecretsV1 {
        return RapidSecretsV1.seedCpp(DEFAULT_V1_SEED);
    }

    /// Equality comparison.
    pub fn eql(other: RapidSecretsV1): bool {
        return _.seed == other.seed
            && _.secrets[0] == other.secrets[0]
            && _.secrets[1] == other.secrets[1]
            && _.secrets[2] == other.secrets[2];
    }
}

/// Rapidhash V1 final avalanche mix step.
pub fn rapidhashV1Finish(a: u64, b: u64, len: u64, secrets: [3]u64, protected: bool): u64 {
    return rapidMix(a ^ secrets[0] ^ len, b ^ secrets[1], protected);
}

/// Core Rapidhash V1 algorithm supporting `avalanche`, `compact`, `protected`, and `v1_bug`.
/// Mirrors `v1::rapid_const::rapidhash_core`.
pub fn rapidhashV1Core(
    seed_in: u64,
    secrets: [3]u64,
    data: []const u8,
    avalanche: bool,
    compact: bool,
    protected: bool,
    v1_bug: bool,
): u64 {
    let seed = seed_in ^ @as(u64, data.len);
    let a: u64 = 0;
    let b: u64 = 0;

    if (data.len <= 16) {
        if (data.len >= 8) {
            const plast = data.len - 4;
            const delta: usize = 4;
            a ^= readU32Combined(data, 0, plast);
            b ^= readU32Combined(data, delta, plast - delta);
        } else if (data.len >= 4) {
            const plast = data.len - 4;
            a ^= readU32Combined(data, 0, plast);
            b ^= readU32Combined(data, 0, plast);
        } else if (data.len > 0) {
            const dlen = data.len;
            a ^= (@as(u64, data[0]) << 56) | (@as(u64, data[dlen >> 1]) << 32) | @as(u64, data[dlen - 1]);
        }
    } else {
        let slice = data;

        if (slice.len > 48 || v1_bug) {
            let see1 = seed;
            let see2 = seed;

            if (!compact) {
                while (slice.len >= 96) {
                    seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                    see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                    see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                    seed = rapidMix(readU64(slice, 48) ^ secrets[0], readU64(slice, 56) ^ seed, protected);
                    see1 = rapidMix(readU64(slice, 64) ^ secrets[1], readU64(slice, 72) ^ see1, protected);
                    see2 = rapidMix(readU64(slice, 80) ^ secrets[2], readU64(slice, 88) ^ see2, protected);
                    slice = slice[96..slice.len];
                }
                if (slice.len >= 48) {
                    seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                    see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                    see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                    slice = slice[48..slice.len];
                }
            } else {
                while (slice.len >= 48) {
                    seed = rapidMix(readU64(slice, 0) ^ secrets[0], readU64(slice, 8) ^ seed, protected);
                    see1 = rapidMix(readU64(slice, 16) ^ secrets[1], readU64(slice, 24) ^ see1, protected);
                    see2 = rapidMix(readU64(slice, 32) ^ secrets[2], readU64(slice, 40) ^ see2, protected);
                    slice = slice[48..slice.len];
                }
            }
            seed ^= see1 ^ see2;
        }

        if (slice.len > 16) {
            seed = rapidMix(readU64(slice, 0) ^ secrets[2], readU64(slice, 8) ^ seed ^ secrets[1], protected);
            if (slice.len > 32) {
                seed = rapidMix(readU64(slice, 16) ^ secrets[2], readU64(slice, 24) ^ seed, protected);
            }
        }

        a ^= readU64(data, data.len - 16);
        b ^= readU64(data, data.len - 8);
    }

    a ^= secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    a = m.lo;
    b = m.hi;

    if (avalanche) {
        return rapidhashV1Finish(a, b, @as(u64, data.len), secrets, protected);
    }
    return a ^ b;
}

/// Rapidhash V1 a single byte stream, matching the C++ implementation.
pub fn rapidhashV1(data: []const u8): u64 {
    const defaults = RapidSecretsV1.defaultSecrets();
    return rapidhashV1Core(defaults.seed, defaults.secrets, data, true, false, false, false);
}

/// Rapidhash V1 a single byte stream with custom secrets.
pub fn rapidhashV1Seeded(data: []const u8, secrets: RapidSecretsV1): u64 {
    return rapidhashV1Core(secrets.seed, secrets.secrets, data, true, false, false, false);
}

/// Rapidhash V1 with explicit options (`avalanche`, `compact`, `protected`, `v1_bug`).
pub fn rapidhashV1Inline(
    data: []const u8,
    secrets: RapidSecretsV1,
    avalanche: bool,
    compact: bool,
    protected: bool,
    v1_bug: bool,
): u64 {
    return rapidhashV1Core(secrets.seed, secrets.secrets, data, avalanche, compact, protected, v1_bug);
}

/// Chunked / buffered file-style V1 hashing over a byte buffer (mirrors `rapidhash_v1_file`).
pub fn rapidhashV1File(data: []const u8): u64 {
    return rapidhashV1(data);
}

/// Chunked / buffered file-style V1 hashing with custom secrets (`rapidhash_v1_file_seeded`).
pub fn rapidhashV1FileSeeded(data: []const u8, secrets: RapidSecretsV1): u64 {
    return rapidhashV1Seeded(data, secrets);
}

/// Chunked / buffered file-style V1 hashing with `protected` option (`rapidhash_v1_file_inline`).
pub fn rapidhashV1FileInline(data: []const u8, secrets: RapidSecretsV1, protected: bool): u64 {
    return rapidhashV1Inline(data, secrets, true, false, protected, false);
}
