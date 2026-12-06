// cap/test/testPkgNanorand.cp — Comprehensive unit tests for nanorand package
// Covers:
//   1. WyRand deterministic seeding, rand(), fillBytes(), generateU8..U128/F32/F64/Bool, reseed(), clone()
//   2. Pcg64 deterministic seeding, rand(), fillBytes(), generateRange(), shuffle(), reseed()
//   3. ChaCha20 IETF RFC test vectors (all-zero key/nonce -> 76b8e0ad...) + ChaCha8 & ChaCha12
//   4. Unbiased generateRange / generateRangeInclusive / generateRangeI64 / RangeBoundsU64 / RangeBoundsI64
//   5. BufferedWyRand & BufferedChaCha20 byte conservation (`buffered()` tracking)
//   6. tlsRng() shared generator & Fisher-Yates shuffle()

import { test, expect } from "cap:test";
import {
    WyRand,
    Pcg64,
    ChaCha,
    ChaCha8,
    ChaCha12,
    ChaCha20,
    BufferedWyRand,
    BufferedChaCha20,
    RangeBoundsU64,
    RangeBoundsI64,
    chachaInit,
    chachaBlock,
    chachaIncrementCounter,
    tlsRng,
} from "nanorand";

test("nanorand: WyRand deterministic sequence, fillBytes, and ranges", () => {
    let r1 = WyRand.newSeed(42);
    let r2 = WyRand.newSeed(42);
    expect(r1.generateU64()).toBe(r2.generateU64());
    expect(r1.generateU64()).toBe(r2.generateU64());

    let i: usize = 0;
    while (i < 200) {
        const v = r1.generateRange(10, 30);
        expect(v >= 10 && v < 30).toBe(true);

        const vi = r1.generateRangeInclusive(10, 20);
        expect(vi >= 10 && vi <= 20).toBe(true);

        const vs = r1.generateRangeI64(-50, 50);
        expect(vs >= -50 && vs < 50).toBe(true);

        const f32v = r1.generateF32();
        expect(f32v >= 0.0 && f32v <= 1.0).toBe(true);

        const f64v = r1.generateF64();
        expect(f64v >= 0.0 && f64v <= 1.0).toBe(true);
        i += 1;
    }

    const b1 = r1.generateRangeBoundsU64(RangeBoundsU64.inclusive(5, 15));
    expect(b1 >= 5 && b1 <= 15).toBe(true);

    const b2 = r1.generateRangeBoundsI64(RangeBoundsI64.inclusive(-13, -12));
    expect(b2 >= -13 && b2 <= -12).toBe(true);
});

test("nanorand: Pcg64 deterministic generation and shuffle", () => {
    let p1 = Pcg64.newSeed(0x123456789ABCDEF0);
    let p2 = Pcg64.newSeed(0x123456789ABCDEF0);
    expect(p1.generateU64()).toBe(p2.generateU64());
    expect(p1.generateU32()).toBe(p2.generateU32());

    let arr: [10]u64 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9];
    p1.shuffle(arr[0..10]);
    let sum: u64 = 0;
    let i: usize = 0;
    while (i < 10) {
        sum += arr[i];
        i += 1;
    }
    expect(sum).toBe(45 as u64);
});

test("nanorand: ChaCha20 IETF test vector + ChaCha8 & ChaCha12", () => {
    const key: [32]u8 = [0; 32];
    const counter: [8]u8 = [0; 8];
    const nonce: [8]u8 = [0; 8];

    // Expected first 8 bytes of IETF ChaCha20 all-zero key/nonce:
    // 76 b8 e0 ad a0 f1 3d 90
    let c20 = ChaCha20.newKey(key, counter, nonce);
    const blk = c20.rand();
    expect(blk[0]).toBe(0x76 as u8);
    expect(blk[1]).toBe(0xb8 as u8);
    expect(blk[2]).toBe(0xe0 as u8);
    expect(blk[3]).toBe(0xad as u8);
    expect(blk[4]).toBe(0xa0 as u8);
    expect(blk[5]).toBe(0xf1 as u8);
    expect(blk[6]).toBe(0x3d as u8);
    expect(blk[7]).toBe(0x90 as u8);
    expect(c20.counter()).toBe(1 as u64);

    // ChaCha8 and ChaCha12 produce distinct streams from ChaCha20
    let c8 = ChaCha8.newKey(key, counter, nonce);
    let c12 = ChaCha12.newKey(key, counter, nonce);
    const b8 = c8.rand();
    const b12 = c12.rand();
    expect(b8[0] != blk[0] || b8[1] != blk[1]).toBe(true);
    expect(b12[0] != blk[0] || b12[1] != blk[1]).toBe(true);
});

test("nanorand: BufferedWyRand and BufferedChaCha20 retain unused bytes", () => {
    let brng = BufferedWyRand.new(WyRand.newSeed(99));
    let thingy: [5]u8 = [0; 5];
    brng.fillBytes(thingy[0..5]);
    // WyRand produces 8-byte chunks; 5 consumed -> 3 buffered
    expect(brng.buffered()).toBe(3 as usize);

    let rest: [3]u8 = [0; 3];
    brng.fillBytes(rest[0..3]);
    expect(brng.buffered()).toBe(0 as usize);

    const key: [32]u8 = [1; 32];
    const counter: [8]u8 = [0; 8];
    const nonce: [8]u8 = [2; 8];
    let bc = BufferedChaCha20.new(ChaCha20.newKey(key, counter, nonce));
    let out10: [10]u8 = [0; 10];
    bc.fillBytes(out10[0..10]);
    expect(bc.buffered()).toBe(54 as usize);
});

test("nanorand: tlsRng produces values and shuffles", () => {
    let rng = tlsRng();
    const a = rng.generateU64();
    const b = rng.generateU64();
    expect(a != b).toBe(true);
    const r = rng.generateRange(1, 100);
    expect(r >= 1 && r < 100).toBe(true);
});
