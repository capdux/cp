// cap/test/testPkgMerlin.cp — Comprehensive tests for merlin package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MERLIN_PROTOCOL_LABEL,
    Strobe,
    Transcript,
    TranscriptRngBuilder,
    TranscriptRng,
    encodeU64,
    encodeUsizeAsU32,
} from "merlin";

test("merlin: protocol constants and little-endian encoders", () => {
    expect(std.mem.eql(u8, MERLIN_PROTOCOL_LABEL, "Merlin v1.0")).toBe(true);

    const b64 = encodeU64(0x0102030405060708);
    expect(b64[0]).toBe(0x08);
    expect(b64[7]).toBe(0x01);

    const b32 = encodeUsizeAsU32(0x11223344);
    expect(b32[0]).toBe(0x44);
    expect(b32[3]).toBe(0x11);
});

test("merlin: Strobe128 more-flag streaming equivalence", () => {
    let s1 = Strobe.new("Conformance Test Protocol");
    let s2 = Strobe.new("Conformance Test Protocol");

    let msg: [1024]u8 = undefined;
    @memset(&msg, 99);

    // Splitting meta_ad with more=true must yield identical state to single meta_ad
    s1.metaAd("ms", false);
    s1.metaAd("g", true);
    s1.ad(&msg, false);

    s2.metaAd("msg", false);
    s2.ad(&msg, false);

    let prf1 = std.mem.zeroes([32]u8);
    let prf2 = std.mem.zeroes([32]u8);
    s1.metaAd("prf", false);
    s1.prf(&prf1, false);
    s2.metaAd("prf", false);
    s2.prf(&prf2, false);
    expect(std.mem.eql(u8, &prf1, &prf2)).toBe(true);

    // Key operation + second PRF
    s1.metaAd("key", false);
    s1.key(&prf1, false);
    s2.metaAd("key", false);
    s2.key(&prf2, false);

    let out1 = std.mem.zeroes([32]u8);
    let out2 = std.mem.zeroes([32]u8);
    s1.metaAd("prf", false);
    s1.prf(&out1, false);
    s2.metaAd("prf", false);
    s2.prf(&out2, false);
    expect(std.mem.eql(u8, &out1, &out2)).toBe(true);
    expect(!std.mem.eql(u8, &prf1, &out1)).toBe(true);

    expect(std.mem.eql(u8, s1.debugLabel(), "Strobe128: STATE OMITTED")).toBe(true);
    s1.zeroize();
    expect(s1.pos).toBe(0);
});

test("merlin: Transcript determinism, domain separation, and multi-round sponge wrap", () => {
    // Known Merlin v1.0 golden test vector:
    // Transcript::new(b"test protocol"), append_message(b"some label", b"some data"), challenge_bytes(b"challenge", &mut buf[32])
    let t1 = Transcript.new("test protocol");
    t1.appendMessage("some label", "some data");
    let c1 = std.mem.zeroes([32]u8);
    t1.challengeBytes("challenge", &c1);

    // Independent transcript with identical inputs produces identical challenge
    let t2 = Transcript.new("test protocol");
    t2.commitBytes("some label", "some data");
    let c2 = std.mem.zeroes([32]u8);
    t2.challengeBytes("challenge", &c2);
    expect(std.mem.eql(u8, &c1, &c2)).toBe(true);

    // Different domain separator produces different challenge
    let t3 = Transcript.new("other protocol");
    t3.appendMessage("some label", "some data");
    let c3 = std.mem.zeroes([32]u8);
    t3.challengeBytes("challenge", &c3);
    expect(!std.mem.eql(u8, &c1, &c3)).toBe(true);

    // Multi-round with 1024-byte messages wrapping STROBE_R=166
    let big: [1024]u8 = undefined;
    @memset(&big, 99);
    t1.appendU64("u64val", 42);
    t2.commitU64("u64val", 42);
    for (i of 0..8) {
        * = i;
        t1.challengeBytes("challenge", &c1);
        t2.challengeBytes("challenge", &c2);
        expect(std.mem.eql(u8, &c1, &c2)).toBe(true);
        t1.appendMessage("bigdata", &big);
        t2.appendMessage("bigdata", &big);
    }
});

test("merlin: TranscriptRng bound to transcript, witnesses, and external seed", () => {
    const proto = "test TranscriptRng collisions";
    let t1 = Transcript.new(proto);
    let t2 = Transcript.new(proto);
    let t3 = Transcript.new(proto);
    let t4 = Transcript.new(proto);

    t1.appendMessage("com", "commitment data 1");
    t2.appendMessage("com", "commitment data 2");
    t3.appendMessage("com", "commitment data 2");
    t4.appendMessage("com", "commitment data 2");

    const seed = std.mem.zeroes([32]u8);

    let b1 = t1.buildRng();
    b1 = b1.rekeyWithWitnessBytes("witness", "witness data 1");
    let r1 = b1.finalizeWithBytes(seed);

    let b2 = t2.buildRng();
    b2 = b2.rekeyWithWitnessBytes("witness", "witness data 1");
    let r2 = b2.finalizeWithBytes(seed);

    let b3 = t3.buildRng();
    b3 = b3.rekeyWithWitnessBytes("witness", "witness data 2");
    let r3 = b3.finalizeWithBytes(seed);

    let b4 = t4.buildRng();
    b4 = b4.commitWitnessBytes("witness", "witness data 2");
    let r4 = b4.finalizeWithBytes(seed);

    const s1 = r1.nextU64();
    const s2 = r2.nextU64();
    const s3 = r3.nextU64();
    const s4 = r4.nextU64();

    expect(s1 != s2).toBe(true);
    expect(s1 != s3).toBe(true);
    expect(s2 != s3).toBe(true);
    expect(s3 == s4).toBe(true);

    // std.Random interface works
    const rand = r3.random();
    const rand2 = r4.random();
    expect(rand.int(u32) == rand2.int(u32)).toBe(true);
});
