// cap/test/testPkgSignatory.cp — Comprehensive unit tests for signatory package
import { test, expect } from "cap:test";
import {
    Algorithm,
    KeyName,
    KeyInfo,
    KeyHandle,
    FsKeyStore,
    Ed25519SigningKey,
    Ed25519VerifyingKey,
    Ed25519Signature,
    NistP256SigningKey,
    NistP256VerifyingKey,
    NistP256Signature,
    NistP384SigningKey,
    Secp256k1SigningKey,
    KeyRing,
} from "signatory";

const std = @import("std");

test("signatory: Algorithm parsing, OIDs, and KeyName validation", () => {
    expect(try Algorithm.fromStr("ed25519")).toBe(Algorithm.Ed25519);
    expect(try Algorithm.fromStr("ecdsa-nistp256")).toBe(Algorithm.EcdsaNistP256);
    expect(try Algorithm.fromStr("ecdsa-nistp384")).toBe(Algorithm.EcdsaNistP384);
    expect(try Algorithm.fromStr("ecdsa-secp256k1")).toBe(Algorithm.EcdsaSecp256k1);
    expect(Algorithm.fromStr("rsa-1024") == error.AlgorithmInvalid).toBe(true);

    expect(Algorithm.Ed25519.isEd25519()).toBe(true);
    expect(Algorithm.EcdsaNistP256.isEcdsa()).toBe(true);
    expect(Algorithm.EcdsaNistP384.signatureLen()).toBe(@as(usize, 96));

    const validName = try KeyName.parse("validator_key-01.prod");
    expect(std.mem.eql(u8, validName.asStr(), "validator_key-01.prod")).toBe(true);
    expect(KeyName.parse("") == error.KeyNameInvalid).toBe(true);
    expect(KeyName.parse("../escape") == error.KeyNameInvalid).toBe(true);
    expect(KeyName.parse("bad name!") == error.KeyNameInvalid).toBe(true);
});

test("signatory: Ed25519 signing, verification, PKCS#8 DER/PEM roundtrip, and FsKeyStore", () => {
    const alloc = std.testing.allocator;
    const seed: [32]u8 = [
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01,
        0x12, 0x23, 0x34, 0x45, 0x56, 0x67, 0x78, 0x89,
        0x9a, 0xab, 0xbc, 0xcd, 0xde, 0xef, 0xf0, 0x02,
    ];
    const sk = try Ed25519SigningKey.fromSeed(&seed);
    const vk = sk.verifyingKey();
    const sig = sk.sign("hello signatory");
    expect(vk.verify("hello signatory", sig)).toBe(true);
    expect(vk.verifyStrict("hello signatory", sig)).toBe(true);
    expect(vk.verify("tampered", sig)).toBe(false);

    // PKCS#8 DER & PEM roundtrip via packages/pkcs8
    let derBuf: [256]u8 = undefined;
    const der = try sk.toPkcs8Der(&derBuf);
    const skFromDer = try Ed25519SigningKey.fromPkcs8Der(der);
    expect(skFromDer.verifyingKey().eql(vk)).toBe(true);

    let pemBuf: [512]u8 = undefined;
    const pem = try sk.toPkcs8Pem(&pemBuf);
    const skFromPem = try Ed25519SigningKey.fromPkcs8Pem(pem);
    expect(skFromPem.verifyingKey().eql(vk)).toBe(true);

    // FsKeyStore import, load, and delete
    let store = try FsKeyStore.createOrOpen(alloc, "/tmp/signatory_test_keys");
    defer store.deinit();
    const kname = try KeyName.parse("ed25519-main");
    const info = try store.importPkcs8(kname, .Ed25519, der);
    expect(info.algorithm).toBe(Algorithm.Ed25519);
    expect(store.exists(kname)).toBe(true);
    expect(store.count()).toBe(@as(usize, 1));
    const loadedDer = try store.load(kname);
    expect(std.mem.eql(u8, loadedDer, der)).toBe(true);
    try store.delete(kname);
    expect(store.exists(kname)).toBe(false);
});

test("signatory: ECDSA P-256, P-384, secp256k1 signing, DER codec, and unified KeyRing", () => {
    const alloc = std.testing.allocator;
    let ring = KeyRing.init(alloc);
    defer ring.deinit();

    // Ed25519 key in ring
    const edSeed: [32]u8 = [7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7];
    const edSk = try Ed25519SigningKey.fromSeed(&edSeed);
    const edHandle = try ring.addEd25519(edSk);
    expect(ring.hasHandle(edHandle)).toBe(true);
    expect(ring.addEd25519(edSk) == error.DuplicateKey).toBe(true);

    // NIST P-256 key + DER signature roundtrip via packages/ecdsa
    const p256Seed: [32]u8 = [3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5, 8, 9, 7, 9, 3, 2, 3, 8, 4, 6, 2, 6, 4, 3, 3, 8, 3, 2, 7, 9, 5];
    const p256Sk = try NistP256SigningKey.fromSeed(&p256Seed);
    const p256Vk = p256Sk.verifyingKey();
    const p256Handle = try ring.addNistP256(p256Sk);
    expect(ring.hasHandle(p256Handle)).toBe(true);
    const p256Sig = try ring.signNistP256(p256Vk, "p256 message");
    expect(p256Vk.verify("p256 message", p256Sig)).toBe(true);
    let derSigBuf: [80]u8 = undefined;
    const derSig = try p256Sig.toDer(&derSigBuf);
    const parsedSig = try NistP256Signature.fromDer(derSig);
    expect(p256Vk.verify("p256 message", parsedSig)).toBe(true);

    // NIST P-384 key
    const p384Seed: [48]u8 = [
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
        33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48,
    ];
    const p384Sk = try NistP384SigningKey.fromSeed(&p384Seed);
    const p384Vk = p384Sk.verifyingKey();
    const p384Handle = try ring.addNistP384(p384Sk);
    expect(ring.hasHandle(p384Handle)).toBe(true);
    const p384Sig = try ring.signNistP384(p384Vk, "p384 message");
    expect(p384Vk.verify("p384 message", p384Sig)).toBe(true);

    // secp256k1 key
    const k256Seed: [32]u8 = [9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22];
    const k256Sk = try Secp256k1SigningKey.fromSeed(&k256Seed);
    const k256Vk = k256Sk.verifyingKey();
    const k256Handle = try ring.addSecp256k1(k256Sk);
    expect(ring.hasHandle(k256Handle)).toBe(true);
    const k256Sig = try ring.signSecp256k1(k256Vk, "secp256k1 message");
    expect(k256Vk.verify("secp256k1 message", k256Sig)).toBe(true);

    expect(ring.totalKeys()).toBe(@as(usize, 4));
    expect(ring.countByAlgorithm(.Ed25519)).toBe(@as(usize, 1));
    expect(ring.countByAlgorithm(.EcdsaNistP256)).toBe(@as(usize, 1));
    expect(ring.countByAlgorithm(.EcdsaNistP384)).toBe(@as(usize, 1));
    expect(ring.countByAlgorithm(.EcdsaSecp256k1)).toBe(@as(usize, 1));
});
