// Typed fast & quality preset wrappers mirroring `rapidhash::fast` and `rapidhash::quality`.
// 1:1 port of `rapidhash/src/fast.rs` and `rapidhash/src/quality.rs`.

import { DEFAULT_SEED, DEFAULT_SECRETS, SeedingState } from "./util.cp";
import { RapidHasher, RapidHasherConfig, RandomState, SeedableState, GlobalState } from "./hasher.cp";

// ============================================================================
// `rapidhash::fast` preset (AVALANCHE=false, SPONGE=true, COMPACT=false, PROTECTED=false)
// ============================================================================

/// Fast-preset `RapidHasher` focusing on hashmap fetch/insert throughput (`fast::RapidHasher`).
pub struct FastRapidHasher {
    pub inner: RapidHasher = RapidHasher.defaultFast();

    pub static fn init(seed_in: u64): FastRapidHasher {
        return FastRapidHasher { inner: RapidHasher.newFast(seed_in) };
    }

    pub static fn defaultConst(): FastRapidHasher {
        return FastRapidHasher { inner: RapidHasher.defaultFast() };
    }

    pub static fn fromPrecomputed(seed_in: u64, secrets_in: [7]u64): FastRapidHasher {
        return FastRapidHasher {
            inner: RapidHasher.initPrecomputed(seed_in, secrets_in, RapidHasherConfig.fastPreset()),
        };
    }

    pub fn write(*_, bytes: []const u8) { _.inner.write(bytes); }
    pub fn writeStr(*_, s: string) { _.inner.writeStr(s); }
    pub fn writeU8(*_, v: u8) { _.inner.writeU8(v); }
    pub fn writeU16(*_, v: u16) { _.inner.writeU16(v); }
    pub fn writeU32(*_, v: u32) { _.inner.writeU32(v); }
    pub fn writeU64(*_, v: u64) { _.inner.writeU64(v); }
    pub fn writeU128(*_, v: u128) { _.inner.writeU128(v); }
    pub fn writeI8(*_, v: i8) { _.inner.writeI8(v); }
    pub fn writeI16(*_, v: i16) { _.inner.writeI16(v); }
    pub fn writeI32(*_, v: i32) { _.inner.writeI32(v); }
    pub fn writeI64(*_, v: i64) { _.inner.writeI64(v); }
    pub fn writeI128(*_, v: i128) { _.inner.writeI128(v); }
    pub fn finish(): u64 { return _.inner.finish(); }
}

/// Fast-preset `RandomState` (`fast::RandomState`).
pub struct FastRandomState {
    pub inner: RandomState = RandomState {};

    pub static fn init(seeder: *SeedingState): FastRandomState {
        return FastRandomState { inner: RandomState.newFast(seeder) };
    }

    pub fn buildHasher(): FastRapidHasher {
        return FastRapidHasher { inner: _.inner.buildHasher() };
    }

    pub fn hashBytes(data: []const u8): u64 {
        return _.inner.hashBytes(data);
    }

    pub fn hashU64(val: u64): u64 {
        return _.inner.hashU64(val);
    }
}

/// Fast-preset `SeedableState` (`fast::SeedableState`).
pub struct FastSeedableState {
    pub inner: SeedableState = SeedableState.fixedFast();

    pub static fn init(seed_in: u64): FastSeedableState {
        return FastSeedableState { inner: SeedableState.init(seed_in, RapidHasherConfig.fastPreset()) };
    }

    pub static fn fixed(): FastSeedableState {
        return FastSeedableState { inner: SeedableState.fixedFast() };
    }

    pub static fn custom(seed_in: u64, secrets_in: [7]u64): FastSeedableState {
        return FastSeedableState { inner: SeedableState.custom(seed_in, secrets_in, RapidHasherConfig.fastPreset()) };
    }

    pub fn buildHasher(): FastRapidHasher {
        return FastRapidHasher { inner: _.inner.buildHasher() };
    }

    pub fn hashBytes(data: []const u8): u64 {
        return _.inner.hashBytes(data);
    }

    pub fn hashU64(val: u64): u64 {
        return _.inner.hashU64(val);
    }
}

/// Fast-preset `GlobalState` (`fast::GlobalState`).
pub struct FastGlobalState {
    pub inner: GlobalState = GlobalState {};

    pub static fn init(seeder: SeedingState): FastGlobalState {
        return FastGlobalState { inner: GlobalState.newFast(seeder) };
    }

    pub fn buildHasher(): FastRapidHasher {
        return FastRapidHasher { inner: _.inner.buildHasher() };
    }

    pub fn hashBytes(data: []const u8): u64 {
        return _.inner.hashBytes(data);
    }
}

// ============================================================================
// `rapidhash::quality` preset (AVALANCHE=true, SPONGE=true, COMPACT=false, PROTECTED=false)
// ============================================================================

/// Quality-preset `RapidHasher` designed for minimal hash collisions (`quality::RapidHasher`).
pub struct QualityRapidHasher {
    pub inner: RapidHasher = RapidHasher.defaultQuality();

    pub static fn init(seed_in: u64): QualityRapidHasher {
        return QualityRapidHasher { inner: RapidHasher.newQuality(seed_in) };
    }

    pub static fn defaultConst(): QualityRapidHasher {
        return QualityRapidHasher { inner: RapidHasher.defaultQuality() };
    }

    pub static fn fromPrecomputed(seed_in: u64, secrets_in: [7]u64): QualityRapidHasher {
        return QualityRapidHasher {
            inner: RapidHasher.initPrecomputed(seed_in, secrets_in, RapidHasherConfig.qualityPreset()),
        };
    }

    pub fn write(*_, bytes: []const u8) { _.inner.write(bytes); }
    pub fn writeStr(*_, s: string) { _.inner.writeStr(s); }
    pub fn writeU8(*_, v: u8) { _.inner.writeU8(v); }
    pub fn writeU16(*_, v: u16) { _.inner.writeU16(v); }
    pub fn writeU32(*_, v: u32) { _.inner.writeU32(v); }
    pub fn writeU64(*_, v: u64) { _.inner.writeU64(v); }
    pub fn writeU128(*_, v: u128) { _.inner.writeU128(v); }
    pub fn writeI8(*_, v: i8) { _.inner.writeI8(v); }
    pub fn writeI16(*_, v: i16) { _.inner.writeI16(v); }
    pub fn writeI32(*_, v: i32) { _.inner.writeI32(v); }
    pub fn writeI64(*_, v: i64) { _.inner.writeI64(v); }
    pub fn writeI128(*_, v: i128) { _.inner.writeI128(v); }
    pub fn finish(): u64 { return _.inner.finish(); }
}

/// Quality-preset `RandomState` (`quality::RandomState`).
pub struct QualityRandomState {
    pub inner: RandomState = RandomState {};

    pub static fn init(seeder: *SeedingState): QualityRandomState {
        return QualityRandomState { inner: RandomState.newQuality(seeder) };
    }

    pub fn buildHasher(): QualityRapidHasher {
        return QualityRapidHasher { inner: _.inner.buildHasher() };
    }

    pub fn hashBytes(data: []const u8): u64 {
        return _.inner.hashBytes(data);
    }

    pub fn hashU64(val: u64): u64 {
        return _.inner.hashU64(val);
    }
}

/// Quality-preset `SeedableState` (`quality::SeedableState`).
pub struct QualitySeedableState {
    pub inner: SeedableState = SeedableState.fixedQuality();

    pub static fn init(seed_in: u64): QualitySeedableState {
        return QualitySeedableState { inner: SeedableState.init(seed_in, RapidHasherConfig.qualityPreset()) };
    }

    pub static fn fixed(): QualitySeedableState {
        return QualitySeedableState { inner: SeedableState.fixedQuality() };
    }

    pub static fn custom(seed_in: u64, secrets_in: [7]u64): QualitySeedableState {
        return QualitySeedableState { inner: SeedableState.custom(seed_in, secrets_in, RapidHasherConfig.qualityPreset()) };
    }

    pub fn buildHasher(): QualityRapidHasher {
        return QualityRapidHasher { inner: _.inner.buildHasher() };
    }

    pub fn hashBytes(data: []const u8): u64 {
        return _.inner.hashBytes(data);
    }

    pub fn hashU64(val: u64): u64 {
        return _.inner.hashU64(val);
    }
}

/// Quality-preset `GlobalState` (`quality::GlobalState`).
pub struct QualityGlobalState {
    pub inner: GlobalState = GlobalState {};

    pub static fn init(seeder: SeedingState): QualityGlobalState {
        return QualityGlobalState { inner: GlobalState.newQuality(seeder) };
    }

    pub fn buildHasher(): QualityRapidHasher {
        return QualityRapidHasher { inner: _.inner.buildHasher() };
    }

    pub fn hashBytes(data: []const u8): u64 {
        return _.inner.hashBytes(data);
    }
}
