// Type definitions for CP

import { fillRandom } from "cap:crypto";
import { RdrandError, ErrorCode, errorCodeMessage, toErrorCode, fromErrorCode, Backend, backendName } from "./errors.cp";
import { RDRAND_MAX_RETRIES, RDSEED_MAX_RETRIES, FIRST_GOOD_AMD_FAMILY, CpuidResult, CpuFeatures, isAuthenticAmd, decodeAmdFamily, hasRdrandBit, hasRdseedBit, queryCpuid, isRdrandAvailable, isRdseedAvailable, cryptoStep16, cryptoStep32, cryptoStep64, loopRdrand32, loopRdrand64, loopRdseed32, loopRdseed64 } from "./arch.cp";
export class EntropyStats {
    words_generated: u64,
    bytes_generated: u64,
    hardware_retries: u64,
    fallback_calls: u64,
}

export class RdRand {
    active_backend: Backend,
    allow_fallback: bool,
    stats: EntropyStats,
    fn new(): RdRand ! RdrandError;
    fn newHardwareOnly(): RdRand ! RdrandError;
    fn newPortable(): RdRand;
    fn newUnchecked(): RdRand;
    fn backend(): Backend;
    fn isHardwareBacked(): bool;
    fn getStats(): EntropyStats;
    fn tryNextU16(_: auto): u16 ! RdrandError;
    fn tryNextU32(_: auto): u32 ! RdrandError;
    fn tryNextU64(_: auto): u64 ! RdrandError;
    fn tryFillBytes(_: auto, dest: []u8): void ! RdrandError;
    fn nextU32(_: auto): u32;
    fn nextU64(_: auto): u64;
    fn fillBytes(_: auto, dest: []u8);
}

export class RdSeed {
    active_backend: Backend,
    allow_fallback: bool,
    stats: EntropyStats,
    fn new(): RdSeed ! RdrandError;
    fn newHardwareOnly(): RdSeed ! RdrandError;
    fn newPortable(): RdSeed;
    fn newUnchecked(): RdSeed;
    fn backend(): Backend;
    fn isHardwareBacked(): bool;
    fn getStats(): EntropyStats;
    fn tryNextU16(_: auto): u16 ! RdrandError;
    fn tryNextU32(_: auto): u32 ! RdrandError;
    fn tryNextU64(_: auto): u64 ! RdrandError;
    fn tryFillBytes(_: auto, dest: []u8): void ! RdrandError;
    fn nextU32(_: auto): u32;
    fn nextU64(_: auto): u64;
    fn fillBytes(_: auto, dest: []u8);
}

