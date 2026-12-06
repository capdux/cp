// cap/test/testPkgRapidhash.cp — Comprehensive tests for rapidhash package
import { test, expect } from "cap:test";
const std = @import("std");
import {
    RapidSecretsV1,
    rapidhashV1,
    rapidhashV1Seeded,
    RapidSecretsV2,
    rapidhashV2_2,
    rapidhashV2Inline,
    RapidSecrets,
    rapidhashV3,
    rapidhashV3Seeded,
    rapidhashV3MicroInline,
    rapidhashV3NanoInline,
    RapidStreamHasherV3,
    RapidHasher,
    SeedableState,
    RandomState,
    GlobalState,
    SeedingState,
    RapidRng,
    RapidHashMap,
    RapidHashSet,
} from "rapidhash";

test("rapidhash: V1, V2.2, V3, Micro, Nano deterministic hashing across lengths", () => {
    const empty = "";
    const short_msg = "hello";
    const med_msg = "The quick brown fox jumps over the lazy dog 1234567890!";
    const secrets_v3 = RapidSecrets.fromSeed(0x123456);

    expect(rapidhashV1(empty) != rapidhashV1(short_msg)).toBe(true);
    expect(rapidhashV1(short_msg) == rapidhashV1(short_msg)).toBe(true);

    const s1 = RapidSecretsV1.fromSeed(42);
    expect(rapidhashV1Seeded(short_msg, s1) != rapidhashV1(short_msg)).toBe(true);

    expect(rapidhashV2_2(med_msg) == rapidhashV2_2(med_msg)).toBe(true);
    const s2 = RapidSecretsV2.defaultSecrets();
    expect(rapidhashV2Inline(med_msg, s2, 0, true, false, false) != 0).toBe(true);

    expect(rapidhashV3(med_msg) == rapidhashV3(med_msg)).toBe(true);
    expect(rapidhashV3Seeded(med_msg, secrets_v3) != rapidhashV3(med_msg)).toBe(true);
    expect(rapidhashV3MicroInline(med_msg, secrets_v3, true, false) != 0).toBe(true);
    expect(rapidhashV3NanoInline(med_msg, secrets_v3, true, false) != 0).toBe(true);
});

test("rapidhash: RapidStreamHasherV3 matches bulk rapidhashV3Seeded", () => {
    const secrets = RapidSecrets.fromSeed(0);
    const data = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef_tail";
    const expected = rapidhashV3Seeded(data, secrets);

    let hasher = RapidStreamHasherV3.init(secrets);
    hasher.write(data[0..3]);
    hasher.write(data[3..19]);
    hasher.write(data[19..120]);
    hasher.write(data[120..data.len]);
    const actual = hasher.finish();
    expect(actual == expected).toBe(true);

    hasher.reset();
    hasher.write(data);
    expect(hasher.finish() == expected).toBe(true);
});

test("rapidhash: RapidHasher fast/quality, RandomState, GlobalState, SeedableState, RapidRng", () => {
    let h_fast = RapidHasher.defaultFast();
    h_fast.write("hello world");
    h_fast.writeU64(42);
    const d_fast = h_fast.finish();

    let h_qual = RapidHasher.defaultQuality();
    h_qual.write("hello world");
    h_qual.writeU64(42);
    const d_qual = h_qual.finish();
    expect(d_fast != d_qual).toBe(true);

    let seeder = SeedingState.initWithEntropy(0xCAFE_BABE_1234_5678);
    const rs1 = RandomState.newFast(&seeder);
    const rs2 = RandomState.newFast(&seeder);
    expect(rs1.hashBytes("key") != rs2.hashBytes("key")).toBe(true);

    const gs = GlobalState.newQuality(seeder);
    expect(gs.hashBytes("key") == gs.hashBytes("key")).toBe(true);

    const ss = SeedableState.fixedQuality();
    expect(ss.hashBytes("hello") == ss.hashBytes("hello")).toBe(true);

    let rng = RapidRng.init(0);
    const r1 = rng.next();
    const r2 = rng.next();
    expect(r1 != r2).toBe(true);
});

test("rapidhash: RapidHashMap and RapidHashSet basic operations", () => {
    const alloc = std.heap.page_allocator;
    let map = RapidHashMap<i64>.init(alloc);
    defer map.deinit();

    const ins1 = map.insert("alpha", 100);
    const ins2 = map.insert("beta", 200);
    expect(ins1).toBe(true);
    expect(ins2).toBe(true);
    expect(map.len() == 2).toBe(true);
    expect(map.get("alpha").? == 100).toBe(true);
    expect(map.get("beta").? == 200).toBe(true);
    expect(map.remove("alpha").? == 100).toBe(true);
    expect(map.len() == 1).toBe(true);

    let set = RapidHashSet.init(alloc);
    defer set.deinit();
    * = set.insert("one");
    expect(set.contains("one")).toBe(true);
    expect(set.contains("two")).toBe(false);
});
