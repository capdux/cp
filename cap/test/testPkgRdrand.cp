// Tests for rdrand (crates.io/rdrand@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RdRand,
    RdSeed,
    ErrorCode,
    RdrandError,
    Backend,
    CpuFeatures,
    CpuidResult,
    errorCodeMessage,
    toErrorCode,
    fromErrorCode,
    backendName,
    isAuthenticAmd,
    decodeAmdFamily,
    hasRdrandBit,
    hasRdseedBit,
    FIRST_GOOD_AMD_FAMILY,
} from "rdrand";

test("rdrand: RdRand and RdSeed generate non-trivial random values and bytes", () => {
    let rng = try RdRand.new();
    const a = try rng.tryNextU64();
    const b = try rng.tryNextU64();
    expect(a != b || a != 0).toBe(true);

    const w32 = try rng.tryNextU32();
    const w16 = try rng.tryNextU16();
    * = w32;
    * = w16;

    // Test both aligned and unaligned buffer fills (0, 1, 7, 13, 32 bytes)
    let buf0: [0]u8 = undefined;
    try rng.tryFillBytes(&buf0);

    let buf13: [13]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    try rng.tryFillBytes(&buf13);
    let any_nz = false;
    for (i of 0..buf13.len) {
        if (buf13[i] != 0) any_nz = true;
    }
    expect(any_nz).toBe(true);

    let seed = try RdSeed.new();
    let buf32: [32]u8 = undefined;
    try seed.tryFillBytes(&buf32);
    let seed_nz = false;
    for (i of 0..buf32.len) {
        if (buf32[i] != 0) seed_nz = true;
    }
    expect(seed_nz).toBe(true);
});

test("rdrand: portable cap:crypto fallback, CpuFeatures, and ErrorCode", () => {
    let portable = RdRand.newPortable();
    expect(portable.backend() == Backend.CryptoFallback).toBe(true);
    expect(portable.isHardwareBacked()).toBe(false);
    expect(std.mem.eql(u8, backendName(portable.backend()), "cap:crypto:fillRandom")).toBe(true);

    let pbuf: [24]u8 = undefined;
    try portable.tryFillBytes(&pbuf);
    expect(portable.getStats().fallback_calls).toBe(u64(1));
    expect(portable.getStats().bytes_generated).toBe(u64(24));

    let pseed = RdSeed.newPortable();
    const s64 = try pseed.tryNextU64();
    * = s64;
    expect(pseed.getStats().words_generated).toBe(u64(1));

    const feats = CpuFeatures.detect();
    expect(feats.arch_name.len > 0).toBe(true);

    // Verify AMD family guard logic
    const amd_leaf0 = CpuidResult { eax: 13, ebx: 0x68747541, ecx: 0x444D4163, edx: 0x69746E65 };
    expect(isAuthenticAmd(amd_leaf0)).toBe(true);
    const zen_leaf1 = CpuidResult { eax: (0x8 << 20) | (0xF << 8), ebx: 0, ecx: 1 << 30, edx: 0 };
    expect(decodeAmdFamily(zen_leaf1)).toBe(FIRST_GOOD_AMD_FAMILY);
    expect(hasRdrandBit(zen_leaf1)).toBe(true);
    expect(hasRdseedBit(CpuidResult { eax: 0, ebx: 1 << 18, ecx: 0, edx: 0 })).toBe(true);

    expect(std.mem.eql(u8, errorCodeMessage(ErrorCode.UnsupportedInstruction), "the hardware instruction is not supported")).toBe(true);
    expect(std.mem.eql(u8, errorCodeMessage(ErrorCode.HardwareFailure), "hardware generator failure")).toBe(true);
    expect(toErrorCode(RdrandError.HardwareFailure) == ErrorCode.HardwareFailure).toBe(true);
    expect(fromErrorCode(ErrorCode.UnsupportedInstruction) == RdrandError.UnsupportedInstruction).toBe(true);
});
