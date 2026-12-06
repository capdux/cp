// In-memory RapidHasher and BuildHasher states (fast & quality presets: RandomState, SeedableState, GlobalState).
// 1:1 port of `rapidhash/src/inner/{rapid_hasher.rs,state/*}`, `rapidhash/src/fast.rs`, and `rapidhash/src/quality.rs`.

const std = @import("std");
import {
    DEFAULT_SEED,
    DEFAULT_SECRETS,
    rapidMixNp,
    rapidhashSeedV23,
    SeedingState,
} from "./util.cp";
import { rapidhashV3Core } from "./v3.cp";

/// Configuration flags for `RapidHasher` matching `<AVALANCHE, SPONGE, COMPACT, PROTECTED>`.
pub struct RapidHasherConfig {
    pub avalanche: bool = false;
    pub sponge: bool = true;
    pub compact: bool = false;
    pub protected: bool = false;

    /// Fast preset (`rapidhash::fast`: avalanche=false, sponge=true, compact=false, protected=false).
    pub static fn fastPreset(): RapidHasherConfig {
        return RapidHasherConfig {
            avalanche: false,
            sponge: true,
            compact: false,
            protected: false,
        };
    }

    /// Quality preset (`rapidhash::quality`: avalanche=true, sponge=true, compact=false, protected=false).
    pub static fn qualityPreset(): RapidHasherConfig {
        return RapidHasherConfig {
            avalanche: true,
            sponge: true,
            compact: false,
            protected: false,
        };
    }

    /// Protected quality preset (avalanche=true, sponge=true, compact=false, protected=true).
    pub static fn protectedPreset(): RapidHasherConfig {
        return RapidHasherConfig {
            avalanche: true,
            sponge: true,
            compact: false,
            protected: true,
        };
    }
}

/// A `Hasher`-compatible in-memory hasher using the rapidhash V3 core with a 128-bit integer sponge.
/// Mirrors `rapidhash::inner::RapidHasher`, `fast::RapidHasher`, and `quality::RapidHasher`.
pub struct RapidHasher {
    pub seed: u64 = 0;
    pub secrets: [7]u64 = DEFAULT_SECRETS;
    pub sponge: u128 = 0;
    pub sponge_len: u8 = 0;
    pub config: RapidHasherConfig = RapidHasherConfig.fastPreset();

    /// Create a new `RapidHasher` with a custom seed and config (`RapidHasher::new`).
    pub static fn init(seed_in: u64, config: RapidHasherConfig): RapidHasher {
        const pre_seed = rapidhashSeedV23(seed_in);
        return RapidHasher.initPrecomputed(pre_seed, DEFAULT_SECRETS, config);
    }

    /// Create a new `RapidHasher` from precomputed seed and secrets.
    pub static fn initPrecomputed(
        seed_in: u64,
        secrets_in: [7]u64,
        config: RapidHasherConfig,
    ): RapidHasher {
        return RapidHasher {
            seed: seed_in,
            secrets: secrets_in,
            sponge: 0,
            sponge_len: 0,
            config: config,
        };
    }

    /// Create a new fast-preset `RapidHasher` (`rapidhash::fast::RapidHasher::default()`).
    pub static fn newFast(seed_in: u64): RapidHasher {
        return RapidHasher.init(seed_in, RapidHasherConfig.fastPreset());
    }

    /// Create a new quality-preset `RapidHasher` (`rapidhash::quality::RapidHasher::default()`).
    pub static fn newQuality(seed_in: u64): RapidHasher {
        return RapidHasher.init(seed_in, RapidHasherConfig.qualityPreset());
    }

    /// Default fast `RapidHasher` with `DEFAULT_SEED`.
    pub static fn defaultFast(): RapidHasher {
        return RapidHasher.newFast(DEFAULT_SEED);
    }

    /// Default quality `RapidHasher` with `DEFAULT_SEED`.
    pub static fn defaultQuality(): RapidHasher {
        return RapidHasher.newQuality(DEFAULT_SEED);
    }

    /// Internal integer sponge push helper (`write_num!` macro).
    fn writeNumBits(*_, val_u128: u128, bit_width: u8) {
        if (_.config.sponge) {
            if (@as(u16, _.sponge_len) + @as(u16, bit_width) <= 128) {
                _.sponge |= std.math.shl(u128, val_u128, @as(usize, _.sponge_len));
                _.sponge_len += bit_width;
            } else {
                const a: u64 = @as(u64, @truncate(_.sponge));
                const b: u64 = @as(u64, @truncate(_.sponge >> 64));
                _.seed = rapidMixNp(a ^ _.seed, b ^ _.secrets[0], _.config.protected);
                _.sponge = val_u128;
                _.sponge_len = bit_width;
            }
        } else {
            const bytes_u64: u64 = @as(u64, @truncate(val_u128));
            _.seed = rapidMixNp(bytes_u64 ^ _.secrets[0], bytes_u64 ^ _.seed, _.config.protected);
        }
    }

    /// Write a byte slice to the hasher (`Hasher::write`).
    pub fn write(*_, bytes: []const u8) {
        _.seed = rapidhashV3Core(
            _.seed,
            _.secrets,
            bytes,
            _.config.avalanche,
            _.config.compact,
            _.config.protected,
        );
    }

    /// Write a string to the hasher without length prefix (`Hasher::write_str`).
    pub fn writeStr(*_, s: string) {
        _.write(s);
    }

    /// Write a length prefix (`Hasher::write_length_prefix`).
    pub fn writeLengthPrefix(*_, len_val: usize) {
        _.writeUsizeVal(len_val);
    }

    pub fn writeU8(*_, v: u8) {
        _.writeNumBits(@as(u128, v), 8);
    }

    pub fn writeU16(*_, v: u16) {
        _.writeNumBits(@as(u128, v), 16);
    }

    pub fn writeU32(*_, v: u32) {
        _.writeNumBits(@as(u128, v), 32);
    }

    pub fn writeU64(*_, v: u64) {
        _.writeNumBits(@as(u128, v), 64);
    }

    pub fn writeUsizeVal(*_, v: usize) {
        _.writeNumBits(@as(u128, v), @as(u8, @sizeOf(usize) * 8));
    }

    pub fn writeI8(*_, v: i8) {
        const u: u8 = @bitCast(v);
        _.writeNumBits(@as(u128, u), 8);
    }

    pub fn writeI16(*_, v: i16) {
        const u: u16 = @bitCast(v);
        _.writeNumBits(@as(u128, u), 16);
    }

    pub fn writeI32(*_, v: i32) {
        const u: u32 = @bitCast(v);
        _.writeNumBits(@as(u128, u), 32);
    }

    pub fn writeI64(*_, v: i64) {
        const u: u64 = @bitCast(v);
        _.writeNumBits(@as(u128, u), 64);
    }

    pub fn writeIsizeVal(*_, v: isize) {
        const u: usize = @bitCast(v);
        _.writeNumBits(@as(u128, u), @as(u8, @sizeOf(usize) * 8));
    }

    pub fn writeU128(*_, v: u128) {
        const a: u64 = @as(u64, @truncate(v));
        const b: u64 = @as(u64, @truncate(v >> 64));
        _.seed = rapidMixNp(a ^ _.seed, b ^ _.secrets[0], _.config.protected);
    }

    pub fn writeI128(*_, v: i128) {
        const u: u128 = @bitCast(v);
        _.writeU128(u);
    }

    /// Produce the final 64-bit hash value (`Hasher::finish`).
    pub fn finish(): u64 {
        if (_.config.sponge) {
            if (!_.config.avalanche) {
                if (_.sponge_len > 0) {
                    const a: u64 = @as(u64, @truncate(_.sponge));
                    const b: u64 = @as(u64, @truncate(_.sponge >> 64));
                    return rapidMixNp(a ^ _.seed, b ^ _.secrets[0], _.config.protected);
                }
                return _.seed;
            }
            let s = _.seed;
            if (_.sponge_len > 0) {
                const a: u64 = @as(u64, @truncate(_.sponge));
                const b: u64 = @as(u64, @truncate(_.sponge >> 64));
                s = rapidMixNp(a ^ _.seed, b ^ _.secrets[0], _.config.protected);
            }
            return rapidMixNp(s, DEFAULT_SECRETS[1], _.config.protected);
        }
        if (!_.config.avalanche) {
            return _.seed;
        }
        return rapidMixNp(_.seed, DEFAULT_SECRETS[1], _.config.protected);
    }
}

/// A `BuildHasher` that uses a fresh per-instance random seed and randomized secrets.
/// Mirrors `rapidhash::inner::RandomState` (and `fast::RandomState` / `quality::RandomState`).
pub struct RandomState {
    pub seed: u64 = 0;
    pub secrets: [7]u64 = DEFAULT_SECRETS;
    pub config: RapidHasherConfig = RapidHasherConfig.fastPreset();

    /// Create a new fast `RandomState` seeded from an entropy source.
    pub static fn newFast(seeder: *SeedingState): RandomState {
        return RandomState {
            seed: seeder.nextSeed(),
            secrets: seeder.global_secrets,
            config: RapidHasherConfig.fastPreset(),
        };
    }

    /// Create a new quality `RandomState` seeded from an entropy source.
    pub static fn newQuality(seeder: *SeedingState): RandomState {
        return RandomState {
            seed: seeder.nextSeed(),
            secrets: seeder.global_secrets,
            config: RapidHasherConfig.qualityPreset(),
        };
    }

    /// Build a `RapidHasher` instance (`BuildHasher::build_hasher`).
    pub fn buildHasher(): RapidHasher {
        return RapidHasher.initPrecomputed(_.seed, _.secrets, _.config);
    }

    /// Convenience one-shot hash of a byte slice (`BuildHasher::hash_one`).
    pub fn hashBytes(data: []const u8): u64 {
        let h = _.buildHasher();
        h.write(data);
        return h.finish();
    }

    /// Convenience one-shot hash of a `u64` key.
    pub fn hashU64(val: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(val);
        return h.finish();
    }
}

/// A `BuildHasher` that uses user-provided seed and secrets.
/// Mirrors `rapidhash::inner::SeedableState` (and `fast::SeedableState` / `quality::SeedableState`).
pub struct SeedableState {
    pub seed: u64 = 0;
    pub secrets: [7]u64 = DEFAULT_SECRETS;
    pub config: RapidHasherConfig = RapidHasherConfig.fastPreset();

    /// Create a new `SeedableState` with a custom seed and default secrets.
    pub static fn init(seed_in: u64, config: RapidHasherConfig): SeedableState {
        return SeedableState {
            seed: rapidhashSeedV23(seed_in),
            secrets: DEFAULT_SECRETS,
            config: config,
        };
    }

    /// Create a fixed `SeedableState` with the default seed and secrets (`SeedableState::fixed`).
    pub static fn fixedFast(): SeedableState {
        return SeedableState.init(DEFAULT_SEED, RapidHasherConfig.fastPreset());
    }

    /// Create a fixed quality `SeedableState` (`quality::SeedableState::fixed`).
    pub static fn fixedQuality(): SeedableState {
        return SeedableState.init(DEFAULT_SEED, RapidHasherConfig.qualityPreset());
    }

    /// Create a `SeedableState` with raw unmixed seed and secrets (`SeedableState::custom`).
    pub static fn custom(
        seed_in: u64,
        secrets_in: [7]u64,
        config: RapidHasherConfig,
    ): SeedableState {
        return SeedableState {
            seed: seed_in,
            secrets: secrets_in,
            config: config,
        };
    }

    /// Build a `RapidHasher` instance (`BuildHasher::build_hasher`).
    pub fn buildHasher(): RapidHasher {
        return RapidHasher.initPrecomputed(_.seed, _.secrets, _.config);
    }

    /// Convenience one-shot hash of a byte slice.
    pub fn hashBytes(data: []const u8): u64 {
        let h = _.buildHasher();
        h.write(data);
        return h.finish();
    }

    /// Convenience one-shot hash of a `u64` key.
    pub fn hashU64(val: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(val);
        return h.finish();
    }
}

/// A `BuildHasher` sharing a process-global seed and secrets initialized once.
/// Mirrors `rapidhash::inner::GlobalState` (and `fast::GlobalState` / `quality::GlobalState`).
pub struct GlobalState {
    pub seed: u64 = 0;
    pub secrets: [7]u64 = DEFAULT_SECRETS;
    pub config: RapidHasherConfig = RapidHasherConfig.fastPreset();

    pub static fn newFast(seeder: SeedingState): GlobalState {
        return GlobalState {
            seed: seeder.global_seed,
            secrets: seeder.global_secrets,
            config: RapidHasherConfig.fastPreset(),
        };
    }

    pub static fn newQuality(seeder: SeedingState): GlobalState {
        return GlobalState {
            seed: seeder.global_seed,
            secrets: seeder.global_secrets,
            config: RapidHasherConfig.qualityPreset(),
        };
    }

    pub fn buildHasher(): RapidHasher {
        return RapidHasher.initPrecomputed(_.seed, _.secrets, _.config);
    }

    pub fn hashBytes(data: []const u8): u64 {
        let h = _.buildHasher();
        h.write(data);
        return h.finish();
    }
}
