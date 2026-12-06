// Tests for bcrypt-pbkdf (npm bcrypt-pbkdf@1.0.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    BLOCKS,
    HASHSIZE,
    Blowfish,
    stream2word,
    hash,
    pbkdf,
} from "../../packages/bcrypt-pbkdf/src/index.cp";

test("1. bcrypt-pbkdf — constants & Blowfish encipher/decipher roundtrip", () => {
    expect(BLOCKS).toBe(8);
    expect(HASHSIZE).toBe(32);

    let bf = Blowfish.init();
    const key = "secret-key-material";
    bf.expand0state(key);

    let block: [2]u32 = [ 0x01234567, 0x89abcdef ];
    bf.encipher(block[0..]);
    expect(block[0] != 0x01234567 || block[1] != 0x89abcdef).toBe(true);

    bf.decipher(block[0..]);
    expect(block[0]).toBe(0x01234567);
    expect(block[1]).toBe(0x89abcdef);
});

test("2. bcrypt-pbkdf — pbkdf deterministic derivation & validation", () => {
    const alloc = std.testing.allocator;
    let key1: [32]u8 = undefined;
    let key2: [32]u8 = undefined;

    const rc1 = pbkdf(alloc, "password", "salt", key1[0..], 2);
    const rc2 = pbkdf(alloc, "password", "salt", key2[0..], 2);
    expect(rc1).toBe(0);
    expect(rc2).toBe(0);
    expect(std.mem.eql(u8, key1[0..], key2[0..])).toBe(true);

    // Different password produces different key
    let key3: [32]u8 = undefined;
    const rc3 = pbkdf(alloc, "otherpass", "salt", key3[0..], 2);
    expect(rc3).toBe(0);
    expect(std.mem.eql(u8, key1[0..], key3[0..])).toBe(false);

    // Invalid inputs return -1
    expect(pbkdf(alloc, "password", "salt", key1[0..], 0)).toBe(-1);
    expect(pbkdf(alloc, "", "salt", key1[0..], 2)).toBe(-1);
    expect(pbkdf(alloc, "password", "", key1[0..], 2)).toBe(-1);
});

test("3. bcrypt-pbkdf — multi-block pbkdf (> 32 bytes) & stream2word", () => {
    const alloc = std.testing.allocator;
    let key64: [64]u8 = undefined;
    const rc = pbkdf(alloc, "my-passphrase", "0123456789abcdef", key64[0..], 1);
    expect(rc).toBe(0);

    let cursor: usize = 0;
    const w1 = stream2word("AB", &cursor);
    expect(w1).toBe(0x41424142);
});
