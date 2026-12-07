// Tests for tweetnacl (npm/tweetnacl@1.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    secretbox,
    secretboxOpen,
    box,
    boxOpen,
    boxBefore,
    boxAfter,
    boxOpenAfter,
    boxKeyPair,
    boxKeyPairFromSecretKey,
    scalarMult,
    scalarMultBase,
    sign,
    signOpen,
    signDetached,
    signDetachedVerify,
    signKeyPairFromSeed,
    hash,
    verify,
    randomBytes,
} from "tweetnacl";

test("tweetnacl: secretbox encrypt/open & tamper rejection", () => {
    const alloc = std.testing.allocator;
    const key = try randomBytes(alloc, 32);
    defer alloc.free(key);
    const nonce = try randomBytes(alloc, 24);
    defer alloc.free(nonce);

    const msg = "Hello, TweetNaCl in pure CP!";
    let ct = try secretbox(alloc, msg, nonce, key);
    defer alloc.free(ct);
    expect(ct.len).toBe(msg.len + 16);

    const pt = (try secretboxOpen(alloc, ct, nonce, key)).?;
    defer alloc.free(pt);
    expect(std.mem.eql(u8, pt, msg)).toBe(true);

    // Tampered ciphertext must fail Poly1305 verification
    ct[ct.len - 1] ^= 0x01;
    expect((try secretboxOpen(alloc, ct, nonce, key)) == null).toBe(true);
});

test("tweetnacl: Curve25519 scalarMult & box round-trip", () => {
    const alloc = std.testing.allocator;
    const alice = boxKeyPair();
    const bob = boxKeyPair();

    // Verify fromSecretKey reproduces public key
    const alice2 = try boxKeyPairFromSecretKey(&alice.secret_key);
    expect(verify(&alice.public_key, &alice2.public_key)).toBe(true);

    // Diffie-Hellman symmetry: scalarMult(a_sk, b_pk) == scalarMult(b_sk, a_pk)
    const dh1 = try scalarMult(&alice.secret_key, &bob.public_key);
    const dh2 = try scalarMult(&bob.secret_key, &alice.public_key);
    expect(verify(&dh1, &dh2)).toBe(true);

    // Full box / boxOpen round-trip
    const nonce = try randomBytes(alloc, 24);
    defer alloc.free(nonce);
    const msg = "Secret message from Alice to Bob";
    const ct = try box(alloc, msg, nonce, &bob.public_key, &alice.secret_key);
    defer alloc.free(ct);

    const pt = (try boxOpen(alloc, ct, nonce, &alice.public_key, &bob.secret_key)).?;
    defer alloc.free(pt);
    expect(std.mem.eql(u8, pt, msg)).toBe(true);

    // Precomputed shared key (boxBefore / boxAfter / boxOpenAfter)
    const k_ab = try boxBefore(&bob.public_key, &alice.secret_key);
    const k_ba = try boxBefore(&alice.public_key, &bob.secret_key);
    expect(verify(&k_ab, &k_ba)).toBe(true);
    const ct2 = try boxAfter(alloc, msg, nonce, &k_ab);
    defer alloc.free(ct2);
    const pt2 = (try boxOpenAfter(alloc, ct2, nonce, &k_ba)).?;
    defer alloc.free(pt2);
    expect(std.mem.eql(u8, pt2, msg)).toBe(true);
});

test("tweetnacl: Ed25519 sign/open, detached verify, SHA-512, and verify", () => {
    const alloc = std.testing.allocator;
    // RFC 8032 test vector #1 seed
    const seed: [32]u8 = [
        0x9d, 0x61, 0xb1, 0x9d, 0xef, 0xfd, 0x5a, 0x60,
        0xba, 0x84, 0x4a, 0xf4, 0x92, 0xec, 0x2c, 0xc4,
        0x44, 0x49, 0xc5, 0x69, 0x7b, 0x32, 0x69, 0x19,
        0x70, 0x3b, 0xac, 0x03, 0x1c, 0xae, 0x7f, 0x60,
    ];
    const expected_pk: [32]u8 = [
        0xd7, 0x5a, 0x98, 0x01, 0x82, 0xb1, 0x0a, 0xb7,
        0xd5, 0x4b, 0xfe, 0xd3, 0xc9, 0x64, 0x07, 0x3a,
        0x0e, 0xe1, 0x72, 0xf3, 0xda, 0xa6, 0x23, 0x25,
        0xaf, 0x02, 0x1a, 0x68, 0xf7, 0x07, 0x51, 0x1a,
    ];
    const kp = try signKeyPairFromSeed(&seed);
    expect(verify(&kp.public_key, &expected_pk)).toBe(true);

    const msg = "Ed25519 deterministic test";
    const sm = try sign(alloc, msg, &kp.secret_key);
    defer alloc.free(sm);
    const opened = (try signOpen(alloc, sm, &kp.public_key)).?;
    defer alloc.free(opened);
    expect(std.mem.eql(u8, opened, msg)).toBe(true);

    let sig = try signDetached(alloc, msg, &kp.secret_key);
    expect(try signDetachedVerify(alloc, msg, &sig, &kp.public_key)).toBe(true);
    sig[0] ^= 0x80;
    expect(try signDetachedVerify(alloc, msg, &sig, &kp.public_key)).toBe(false);

    // SHA-512("") == cf83e135...
    const h = hash("");
    expect(h[0]).toBe(0xcf);
    expect(h[1]).toBe(0x83);
    expect(h[2]).toBe(0xe1);
    expect(h[3]).toBe(0x35);

    // Zero-length verify returns false per TweetNaCl spec
    expect(verify("", "")).toBe(false);
    expect(verify("abc", "abc")).toBe(true);
    expect(verify("abc", "abd")).toBe(false);
});
