// cap/test/testPkgBlowfish.cp — Comprehensive tests for blowfish package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    KEY_SIZE,
    MIN_KEY_SIZE,
    BLOCK_SIZE,
    PAR_BLOCKS_SIZE,
    ByteOrder,
    Blowfish,
    BlowfishLE,
    nextU32Wrap,
} from "blowfish";

fn blocksEq(a: [8]u8, b: [8]u8): bool {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("blowfish: constants and key length validation", () => {
    expect(KEY_SIZE == 56).toBe(true);
    expect(MIN_KEY_SIZE == 4).toBe(true);
    expect(BLOCK_SIZE == 8).toBe(true);
    expect(PAR_BLOCKS_SIZE == 1).toBe(true);
    expect(Blowfish.keySize() == 56).toBe(true);
    expect(Blowfish.blockSize() == 8).toBe(true);
    expect(Blowfish.parBlocksSize() == 1).toBe(true);

    // Too short (< 4 bytes)
    const short_key: [3]u8 = [1, 2, 3];
    const short_res = Blowfish.newFromSlice(&short_key) catch null;
    expect(short_res == null).toBe(true);

    // Too long (> 56 bytes)
    const long_key: [57]u8 = [0; 57];
    const long_res = Blowfish.newFromSlice(&long_key) catch null;
    expect(long_res == null).toBe(true);

    // Valid min (4 bytes) and max (56 bytes)
    const min_key: [4]u8 = [1, 2, 3, 4];
    const min_bf = Blowfish.newFromSlice(&min_key) catch unreachable;
    expect(std.mem.eql(u8, min_bf.algorithmName(), "Blowfish<BE>")).toBe(true);
    expect(std.mem.eql(u8, min_bf.debugString(), "Blowfish<BE> { ... }")).toBe(true);
});

test("blowfish: Bruce Schneier official BE test vectors", () => {
    // Vector 1: key = 0000000000000000, pt = 0000000000000000 -> ct = 4EF997456198DD78
    const key1: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const pt1: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const exp1: [8]u8 = [0x4e, 0xf9, 0x97, 0x45, 0x61, 0x98, 0xdd, 0x78];
    let bf1 = Blowfish.newFromSlice(&key1) catch unreachable;
    defer bf1.deinit();
    const ct1 = bf1.encryptBlock(pt1);
    expect(blocksEq(ct1, exp1)).toBe(true);
    const dec1 = bf1.decryptBlock(ct1);
    expect(blocksEq(dec1, pt1)).toBe(true);

    // Vector 2: key = FFFFFFFFFFFFFFFF, pt = FFFFFFFFFFFFFFFF -> ct = 51866FD5B85ECB8A
    const key2: [8]u8 = [0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff];
    const pt2: [8]u8 = [0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff];
    const exp2: [8]u8 = [0x51, 0x86, 0x6f, 0xd5, 0xb8, 0x5e, 0xcb, 0x8a];
    let bf2 = Blowfish.newFromSlice(&key2) catch unreachable;
    defer bf2.deinit();
    const ct2 = bf2.encryptBlock(pt2);
    expect(blocksEq(ct2, exp2)).toBe(true);
    expect(blocksEq(bf2.decryptBlock(ct2), pt2)).toBe(true);

    // Vector 3: key = 0123456789ABCDEF, pt = 1111111111111111 -> ct = 61F9C3802281B096
    const key3: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef];
    const pt3: [8]u8 = [0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11];
    const exp3: [8]u8 = [0x61, 0xf9, 0xc3, 0x80, 0x22, 0x81, 0xb0, 0x96];
    let bf3 = Blowfish.newFromSlice(&key3) catch unreachable;
    defer bf3.deinit();
    let blk: [8]u8 = pt3;
    bf3.encryptBlockInPlace(&blk);
    expect(blocksEq(blk, exp3)).toBe(true);
    bf3.decryptBlockInPlace(&blk);
    expect(blocksEq(blk, pt3)).toBe(true);
});

test("blowfish: BlowfishLE roundtrip and bcrypt saltedExpandKey", () => {
    const key: [16]u8 = [
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
        0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10,
    ];
    let bfle = BlowfishLE.newFromSlice(&key) catch unreachable;
    defer bfle.deinit();
    expect(std.mem.eql(u8, bfle.algorithmName(), "Blowfish<LE>")).toBe(true);
    expect(std.mem.eql(u8, bfle.debugString(), "Blowfish<LE> { ... }")).toBe(true);

    const pt: [8]u8 = [0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80];
    const ct = bfle.encryptBlock(pt);
    expect(!blocksEq(ct, pt)).toBe(true);
    const rt = bfle.decryptBlock(ct);
    expect(blocksEq(rt, pt)).toBe(true);

    // Bcrypt salted expand key smoke test
    let bc = Blowfish.bcInitState();
    const salt: [16]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];
    bc.saltedExpandKey(&salt, "password");
    const words = bc.bcEncrypt([0x4f727068, 0x65616e42]);
    expect(words[0] != 0x4f727068 || words[1] != 0x65616e42).toBe(true);

    // Zeroize clears P-array
    bc.zeroize();
    expect(bc.p[0] == 0).toBe(true);
    expect(bc.p[17] == 0).toBe(true);
});
