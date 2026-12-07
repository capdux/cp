// Source: crates.io/rdrand@0.9.0 (https://github.com/nagisa/rust_rdrand/, ISC) | Upstream LOC: 751 -> CP LOC: 770 (102.5%)
// Hardware RdRand / RdSeed RNG wrappers with portable cap:crypto fillRandom fallback.

const std = @import("std");
import { fillRandom } from "cap:crypto";
import {
    RdrandError,
    ErrorCode,
    errorCodeMessage,
    toErrorCode,
    fromErrorCode,
    Backend,
    backendName,
} from "./errors.cp";
import {
    RDRAND_MAX_RETRIES,
    RDSEED_MAX_RETRIES,
    FIRST_GOOD_AMD_FAMILY,
    CpuidResult,
    CpuFeatures,
    isAuthenticAmd,
    decodeAmdFamily,
    hasRdrandBit,
    hasRdseedBit,
    queryCpuid,
    isRdrandAvailable,
    isRdseedAvailable,
    cryptoStep16,
    cryptoStep32,
    cryptoStep64,
    loopRdrand32,
    loopRdrand64,
    loopRdseed32,
    loopRdseed64,
} from "./arch.cp";

export {
    RdrandError,
    ErrorCode,
    errorCodeMessage,
    toErrorCode,
    fromErrorCode,
    Backend,
    backendName,
    RDRAND_MAX_RETRIES,
    RDSEED_MAX_RETRIES,
    FIRST_GOOD_AMD_FAMILY,
    CpuidResult,
    CpuFeatures,
    isAuthenticAmd,
    decodeAmdFamily,
    hasRdrandBit,
    hasRdseedBit,
    queryCpuid,
    isRdrandAvailable,
    isRdseedAvailable,
};

/// Operational telemetry counters for an `RdRand` or `RdSeed` instance.
pub struct EntropyStats {
    pub words_generated: u64 = 0,
    pub bytes_generated: u64 = 0,
    pub hardware_retries: u64 = 0,
    pub fallback_calls: u64 = 0,
}

/// Cryptographically secure statistically uniform, non-periodic random bit generator
/// backed by CPU `rdrand` (or `aarch64` `rndr`) with automatic fallback to `cap:crypto` `fillRandom`.
pub struct RdRand {
    active_backend: Backend,
    allow_fallback: bool,
    stats: EntropyStats,

    /// Creates a new `RdRand` instance. Uses hardware RDRAND if supported on this CPU,
    /// otherwise transparently falls back to `cap:crypto` `fillRandom` for portable CP execution.
    pub static fn new(): RdrandError!RdRand {
        if (isRdrandAvailable()) {
            return RdRand {
                active_backend: Backend.Hardware,
                allow_fallback: true,
                stats: EntropyStats {},
            };
        }
        return RdRand {
            active_backend: Backend.CryptoFallback,
            allow_fallback: true,
            stats: EntropyStats {},
        };
    }

    /// Creates a strict hardware-only `RdRand` instance, returning `UnsupportedInstruction`
    /// if the host CPU does not safely support RDRAND.
    pub static fn newHardwareOnly(): RdrandError!RdRand {
        if (!isRdrandAvailable()) {
            return RdrandError.UnsupportedInstruction;
        }
        return RdRand {
            active_backend: Backend.Hardware,
            allow_fallback: false,
            stats: EntropyStats {},
        };
    }

    /// Creates a portable `RdRand` instance explicitly backed by `cap:crypto` `fillRandom`.
    pub static fn newPortable(): RdRand {
        return RdRand {
            active_backend: Backend.CryptoFallback,
            allow_fallback: true,
            stats: EntropyStats {},
        };
    }

    /// Creates an `RdRand` instance without checking CPUID feature flags.
    pub static fn newUnchecked(): RdRand {
        return RdRand {
            active_backend: Backend.Hardware,
            allow_fallback: false,
            stats: EntropyStats {},
        };
    }

    /// Returns the active entropy backend (`Hardware` or `CryptoFallback`).
    pub fn backend(): Backend {
        return _.active_backend;
    }

    /// Returns true if this generator is using native hardware RDRAND instructions.
    pub fn isHardwareBacked(): bool {
        return _.active_backend == Backend.Hardware;
    }

    /// Returns cumulative telemetry counters for this generator.
    pub fn getStats(): EntropyStats {
        return _.stats;
    }

    /// Generates a single random `u16`.
    pub fn tryNextU16(*_): RdrandError!u16 {
        const v32 = try _.tryNextU32();
        return @as(u16, @truncate(v32));
    }

    /// Generates a single random `u32` (equivalent to `TryRng::try_next_u32`).
    pub fn tryNextU32(*_): RdrandError!u32 {
        if (_.active_backend == Backend.Hardware) {
            const val = loopRdrand32(&_.stats.hardware_retries) catch |e| {
                if (_.allow_fallback) {
                    _.stats.fallback_calls += 1;
                    _.stats.words_generated += 1;
                    _.stats.bytes_generated += 4;
                    return cryptoStep32();
                }
                return e;
            };
            _.stats.words_generated += 1;
            _.stats.bytes_generated += 4;
            return val;
        }
        _.stats.fallback_calls += 1;
        _.stats.words_generated += 1;
        _.stats.bytes_generated += 4;
        return cryptoStep32();
    }

    /// Generates a single random `u64` (equivalent to `TryRng::try_next_u64`).
    pub fn tryNextU64(*_): RdrandError!u64 {
        if (_.active_backend == Backend.Hardware) {
            const val = loopRdrand64(&_.stats.hardware_retries) catch |e| {
                if (_.allow_fallback) {
                    _.stats.fallback_calls += 1;
                    _.stats.words_generated += 1;
                    _.stats.bytes_generated += 8;
                    return cryptoStep64();
                }
                return e;
            };
            _.stats.words_generated += 1;
            _.stats.bytes_generated += 8;
            return val;
        }
        _.stats.fallback_calls += 1;
        _.stats.words_generated += 1;
        _.stats.bytes_generated += 8;
        return cryptoStep64();
    }

    /// Fills `dest` with random bytes using 64-bit word chunks and unaligned tail handling.
    pub fn tryFillBytes(*_, dest: []u8): RdrandError!void {
        if (dest.len == 0) return;

        if (_.active_backend == Backend.CryptoFallback) {
            fillRandom(dest);
            _.stats.fallback_calls += 1;
            _.stats.bytes_generated += dest.len;
            return;
        }

        let offset: usize = 0;
        while (offset + 8 <= dest.len) {
            const word = try _.tryNextU64();
            std.mem.writeInt(u64, dest[offset..][0..8], word, .little);
            offset += 8;
        }
        if (offset < dest.len) {
            const word = try _.tryNextU64();
            let tail_buf: [8]u8 = undefined;
            std.mem.writeInt(u64, &tail_buf, word, .little);
            const rem = dest.len - offset;
            @memcpy(dest[offset..], tail_buf[0..rem]);
        }
    }

    /// Infallible convenience wrapper around `tryNextU32` (falls back to `cap:crypto` on failure).
    pub fn nextU32(*_): u32 {
        return _.tryNextU32() catch {
            _.stats.fallback_calls += 1;
            return cryptoStep32();
        };
    }

    /// Infallible convenience wrapper around `tryNextU64` (falls back to `cap:crypto` on failure).
    pub fn nextU64(*_): u64 {
        return _.tryNextU64() catch {
            _.stats.fallback_calls += 1;
            return cryptoStep64();
        };
    }

    /// Infallible convenience wrapper around `tryFillBytes`.
    pub fn fillBytes(*_, dest: []u8) {
        _.tryFillBytes(dest) catch {
            fillRandom(dest);
            _.stats.fallback_calls += 1;
            _.stats.bytes_generated += dest.len;
        };
    }
}

/// Cryptographically secure non-deterministic random seed generator
/// backed by CPU `rdseed` (or `aarch64` `rndrrs`) with automatic fallback to `cap:crypto` `fillRandom`.
pub struct RdSeed {
    active_backend: Backend,
    allow_fallback: bool,
    stats: EntropyStats,

    /// Creates a new `RdSeed` instance. Uses hardware RDSEED if supported on this CPU,
    /// otherwise transparently falls back to `cap:crypto` `fillRandom` for portable CP execution.
    pub static fn new(): RdrandError!RdSeed {
        if (isRdseedAvailable()) {
            return RdSeed {
                active_backend: Backend.Hardware,
                allow_fallback: true,
                stats: EntropyStats {},
            };
        }
        return RdSeed {
            active_backend: Backend.CryptoFallback,
            allow_fallback: true,
            stats: EntropyStats {},
        };
    }

    /// Creates a strict hardware-only `RdSeed` instance, returning `UnsupportedInstruction`
    /// if the host CPU does not safely support RDSEED.
    pub static fn newHardwareOnly(): RdrandError!RdSeed {
        if (!isRdseedAvailable()) {
            return RdrandError.UnsupportedInstruction;
        }
        return RdSeed {
            active_backend: Backend.Hardware,
            allow_fallback: false,
            stats: EntropyStats {},
        };
    }

    /// Creates a portable `RdSeed` instance explicitly backed by `cap:crypto` `fillRandom`.
    pub static fn newPortable(): RdSeed {
        return RdSeed {
            active_backend: Backend.CryptoFallback,
            allow_fallback: true,
            stats: EntropyStats {},
        };
    }

    /// Creates an `RdSeed` instance without checking CPUID feature flags.
    pub static fn newUnchecked(): RdSeed {
        return RdSeed {
            active_backend: Backend.Hardware,
            allow_fallback: false,
            stats: EntropyStats {},
        };
    }

    /// Returns the active entropy backend (`Hardware` or `CryptoFallback`).
    pub fn backend(): Backend {
        return _.active_backend;
    }

    /// Returns true if this generator is using native hardware RDSEED instructions.
    pub fn isHardwareBacked(): bool {
        return _.active_backend == Backend.Hardware;
    }

    /// Returns cumulative telemetry counters for this generator.
    pub fn getStats(): EntropyStats {
        return _.stats;
    }

    /// Generates a single random `u16` seed word.
    pub fn tryNextU16(*_): RdrandError!u16 {
        const v32 = try _.tryNextU32();
        return @as(u16, @truncate(v32));
    }

    /// Generates a single random `u32` seed word (equivalent to `TryRng::try_next_u32`).
    pub fn tryNextU32(*_): RdrandError!u32 {
        if (_.active_backend == Backend.Hardware) {
            const val = loopRdseed32(&_.stats.hardware_retries) catch |e| {
                if (_.allow_fallback) {
                    _.stats.fallback_calls += 1;
                    _.stats.words_generated += 1;
                    _.stats.bytes_generated += 4;
                    return cryptoStep32();
                }
                return e;
            };
            _.stats.words_generated += 1;
            _.stats.bytes_generated += 4;
            return val;
        }
        _.stats.fallback_calls += 1;
        _.stats.words_generated += 1;
        _.stats.bytes_generated += 4;
        return cryptoStep32();
    }

    /// Generates a single random `u64` seed word (equivalent to `TryRng::try_next_u64`).
    pub fn tryNextU64(*_): RdrandError!u64 {
        if (_.active_backend == Backend.Hardware) {
            const val = loopRdseed64(&_.stats.hardware_retries) catch |e| {
                if (_.allow_fallback) {
                    _.stats.fallback_calls += 1;
                    _.stats.words_generated += 1;
                    _.stats.bytes_generated += 8;
                    return cryptoStep64();
                }
                return e;
            };
            _.stats.words_generated += 1;
            _.stats.bytes_generated += 8;
            return val;
        }
        _.stats.fallback_calls += 1;
        _.stats.words_generated += 1;
        _.stats.bytes_generated += 8;
        return cryptoStep64();
    }

    /// Fills `dest` with high-entropy seed bytes.
    pub fn tryFillBytes(*_, dest: []u8): RdrandError!void {
        if (dest.len == 0) return;

        if (_.active_backend == Backend.CryptoFallback) {
            fillRandom(dest);
            _.stats.fallback_calls += 1;
            _.stats.bytes_generated += dest.len;
            return;
        }

        let offset: usize = 0;
        while (offset + 8 <= dest.len) {
            const word = try _.tryNextU64();
            std.mem.writeInt(u64, dest[offset..][0..8], word, .little);
            offset += 8;
        }
        if (offset < dest.len) {
            const word = try _.tryNextU64();
            let tail_buf: [8]u8 = undefined;
            std.mem.writeInt(u64, &tail_buf, word, .little);
            const rem = dest.len - offset;
            @memcpy(dest[offset..], tail_buf[0..rem]);
        }
    }

    /// Infallible convenience wrapper around `tryNextU32`.
    pub fn nextU32(*_): u32 {
        return _.tryNextU32() catch {
            _.stats.fallback_calls += 1;
            return cryptoStep32();
        };
    }

    /// Infallible convenience wrapper around `tryNextU64`.
    pub fn nextU64(*_): u64 {
        return _.tryNextU64() catch {
            _.stats.fallback_calls += 1;
            return cryptoStep64();
        };
    }

    /// Infallible convenience wrapper around `tryFillBytes`.
    pub fn fillBytes(*_, dest: []u8) {
        _.tryFillBytes(dest) catch {
            fillRandom(dest);
            _.stats.fallback_calls += 1;
            _.stats.bytes_generated += dest.len;
        };
    }
}
