// cap/test/testPkgRandIsaac.cp — Comprehensive tests for rand-isaac package
import { test, expect } from "cap:test";
import {
    RAND_SIZE,
    SEED_SIZE,
    IsaacCore,
    IsaacRng,
    Isaac64Core,
    Isaac64Rng,
} from "rand-isaac";

test("rand-isaac: ISAAC-32 construction and fromRng official vectors", () => {
    const seed: [32]u8 = [
        1, 0, 0, 0, 23, 0, 0, 0, 200, 1, 0, 0, 210, 30, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let rng1 = IsaacRng.fromSeed(seed);
    expect(rng1.nextU32() == 2869442790).toBe(true);

    let rng2 = IsaacRng.fromRng(&rng1);
    expect(rng2.nextU32() == 3094074039).toBe(true);
});

test("rand-isaac: ISAAC-32 true values and 10000-step skip", () => {
    const seed1: [32]u8 = [
        1, 0, 0, 0, 23, 0, 0, 0, 200, 1, 0, 0, 210, 30, 0, 0,
        57, 48, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let rng1 = IsaacRng.fromSeed(seed1);
    const expected1: [10]u32 = [
        2558573138, 873787463, 263499565, 2103644246, 3595684709,
        4203127393, 264982119, 2765226902, 2737944514, 3900253796,
    ];
    let i: usize = 0;
    while (i < 10) {
        expect(rng1.nextU32() == expected1[i]).toBe(true);
        i += 1;
    }

    const seed2: [32]u8 = [
        57, 48, 0, 0, 50, 9, 1, 0, 49, 212, 0, 0, 148, 38, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let rng2 = IsaacRng.fromSeed(seed2);
    let skip: usize = 0;
    while (skip < 10000) {
        * = rng2.nextU32();
        skip += 1;
    }
    const expected2: [10]u32 = [
        3676831399, 3183332890, 2834741178, 3854698763, 2717568474,
        1576568959, 3507990155, 179069555, 141456972, 2478885421,
    ];
    i = 0;
    while (i < 10) {
        expect(rng2.nextU32() == expected2[i]).toBe(true);
        i += 1;
    }
});

test("rand-isaac: ISAAC-64 construction, true values, 32-bit and mixed draws", () => {
    const seedC: [32]u8 = [
        1, 0, 0, 0, 23, 0, 0, 0, 200, 1, 0, 0, 210, 30, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let rngC1 = Isaac64Rng.fromSeed(seedC);
    expect(rngC1.nextU64() == 14964555543728284049).toBe(true);
    let rngC2 = Isaac64Rng.fromRng(&rngC1);
    expect(rngC2.nextU64() == 919595328260451758).toBe(true);

    const seed64: [32]u8 = [
        1, 0, 0, 0, 0, 0, 0, 0, 23, 0, 0, 0, 0, 0, 0, 0,
        200, 1, 0, 0, 0, 0, 0, 0, 210, 30, 0, 0, 0, 0, 0, 0,
    ];
    let rng64 = Isaac64Rng.fromSeed(seed64);
    expect(rng64.nextU64() == 15071495833797886820).toBe(true);
    expect(rng64.nextU32() == 687845478).toBe(true);
    expect(rng64.nextU32() == 227048253).toBe(true);
});

test("rand-isaac: clone, state snapshot, and core serialization roundtrip", () => {
    let rng = IsaacRng.seedFromU64(42);
    * = rng.nextU32();
    * = rng.nextU32();
    let cloned = rng.clone();
    expect(rng.eql(cloned)).toBe(true);
    expect(rng.nextU32() == cloned.nextU32()).toBe(true);

    const st = rng.toState();
    let restored = IsaacRng.fromState(st) catch unreachable;
    expect(rng.nextU64() == restored.nextU64()).toBe(true);

    const raw = rng.inner.core.toBytes();
    const coreBack = IsaacCore.fromBytes(&raw) catch unreachable;
    expect(rng.inner.core.eql(coreBack)).toBe(true);

    let rng64 = Isaac64Rng.seedFromU64(0);
    const raw64 = rng64.inner.core.toBytes();
    const core64Back = Isaac64Core.fromBytes(&raw64) catch unreachable;
    expect(rng64.inner.core.eql(core64Back)).toBe(true);
    expect(RAND_SIZE == 256).toBe(true);
    expect(SEED_SIZE == 32).toBe(true);
});
