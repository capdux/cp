// Fast deterministic and time-seeded PRNG using rapidhash mixing.
// 1:1 port of `rapidhash/src/rng.rs`.

import {
    DEFAULT_V1_SEED,
    DEFAULT_V1_SECRETS,
    rapidMix,
    rapidMixNpLowQuality,
} from "./util.cp";

/// Uses the V1 rapid seed.
pub const RAPID_SEED: u64 = DEFAULT_V1_SEED;

/// Uses the V1 rapid secrets.
pub const RAPID_SECRET: [3]u64 = DEFAULT_V1_SECRETS;

/// Generate a random `u64` using rapidhash mixing (`rapidrng_fast`).
/// Deterministic, fast, non-cryptographic PRNG.
pub fn rapidrngFast(seed: *u64): u64 {
    seed.* = seed.* +% RAPID_SECRET[0];
    return rapidMix(seed.*, seed.* ^ RAPID_SECRET[1], false);
}

/// Lower-quality faster non-portable PRNG (`rapidrng_fast_not_portable`).
pub fn rapidrngFastNotPortable(seed: *u64): u64 {
    seed.* = seed.* +% RAPID_SECRET[0];
    return rapidMixNpLowQuality(seed.*, RAPID_SECRET[1]);
}

/// Mix a timestamp `(secs, subsec_nanos)` into `seed` and generate a non-deterministic `u64`.
/// Mirrors `rapidhash::rng::rapidrng_time`.
pub fn rapidrngTimeWithClock(seed: *u64, secs: u64, subsec_nanos: u32): u64 {
    let teed: u64 = (secs << 32) | @as(u64, subsec_nanos);
    teed = rapidMix(teed ^ RAPID_SECRET[0], seed.* ^ RAPID_SECRET[1], false);
    seed.* = rapidMix(teed ^ RAPID_SECRET[0], RAPID_SECRET[2], false);
    return rapidMix(seed.*, seed.* ^ RAPID_SECRET[1], false);
}

/// A deterministic PRNG struct backed by rapidhash mixing.
/// Mirrors `rapidhash::rng::RapidRng` (including `RngCore` and `SeedableRng` methods).
pub struct RapidRng {
    pub seed: u64 = RAPID_SEED;

    /// Create a new `RapidRng` from a `u64` seed (`RapidRng::new` / `seed_from_u64`).
    pub static fn init(seed_in: u64): RapidRng {
        return RapidRng { seed: seed_in };
    }

    /// Create a `RapidRng` with the default V1 seed (`RapidRng::default`).
    pub static fn defaultRng(): RapidRng {
        return RapidRng { seed: RAPID_SEED };
    }

    /// Create a `RapidRng` from an 8-byte little-endian seed (`SeedableRng::from_seed`).
    pub static fn fromSeed(bytes: [8]u8): RapidRng {
        const s: u64 = @as(u64, bytes[0])
            | (@as(u64, bytes[1]) << 8)
            | (@as(u64, bytes[2]) << 16)
            | (@as(u64, bytes[3]) << 24)
            | (@as(u64, bytes[4]) << 32)
            | (@as(u64, bytes[5]) << 40)
            | (@as(u64, bytes[6]) << 48)
            | (@as(u64, bytes[7]) << 56);
        return RapidRng { seed: s };
    }

    /// Alias for `init` (`SeedableRng::seed_from_u64`).
    pub static fn seedFromU64(state_in: u64): RapidRng {
        return RapidRng.init(state_in);
    }

    /// Export the current internal 8-byte little-endian state (`RapidRng::state`).
    pub fn state(): [8]u8 {
        const s = _.seed;
        return [
            @as(u8, @truncate(s)),
            @as(u8, @truncate(s >> 8)),
            @as(u8, @truncate(s >> 16)),
            @as(u8, @truncate(s >> 24)),
            @as(u8, @truncate(s >> 32)),
            @as(u8, @truncate(s >> 40)),
            @as(u8, @truncate(s >> 48)),
            @as(u8, @truncate(s >> 56)),
        ];
    }

    /// Return the next random `u64` (`RapidRng::next`).
    pub fn next(*_): u64 {
        return rapidrngFast(&_.seed);
    }

    /// Return the next random `u64` (`RngCore::next_u64`).
    pub fn nextU64(*_): u64 {
        return _.next();
    }

    /// Return the next random `u32` (`RngCore::next_u32`).
    pub fn nextU32(*_): u32 {
        return @as(u32, @truncate(_.next()));
    }

    /// Fill `dest` with random bytes (`RngCore::fill_bytes`).
    pub fn fillBytes(*_, dest: []u8) {
        let pos: usize = 0;
        while (pos < dest.len) {
            const val = _.next();
            let k: usize = 0;
            while (k < 8 && pos < dest.len) {
                dest[pos] = @as(u8, @truncate(val >> @as(u6, @intCast(k * 8))));
                pos += 1;
                k += 1;
            }
        }
    }

    /// Equality comparison.
    pub fn eql(other: RapidRng): bool {
        return _.seed == other.seed;
    }
}
